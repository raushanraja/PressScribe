#include "ws_transcribe.h"

#include "audio_i2s.h"
#include "device_log.h"
#include "ws_url.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

static const char *TAG = "ws_tx";

#define WS_CHUNK_BYTES 1280 /* 40 ms @ 16 kHz s16 mono */
#define WS_OUT_Q_LEN 8
/* Largest frame is the log_report (DEVICE_LOG_REPORT_MAX). Text payloads
 * are heap-allocated per frame, so this is only a per-frame sanity cap —
 * the queue slots themselves stay small. */
#define WS_OUT_TEXT_MAX DEVICE_LOG_REPORT_MAX

enum {
    WS_OUT_MARKER = 0,
    WS_OUT_TEXT,
    WS_OUT_KEY,
    WS_OUT_RECONFIGURE,
};

typedef struct {
    int kind;
    ws_control_t control;
    unsigned connection;
    char *text; /* heap-owned for TEXT/KEY/RECONFIGURE, NULL for markers */
} ws_out_item_t;

static esp_websocket_client_handle_t s_client;
static QueueHandle_t s_out_q;
static atomic_uint s_connection;
static SemaphoreHandle_t s_lock;
static ws_event_cb_t s_cb;
static void *s_cb_ctx;
static char s_url[WS_URL_MAX_LEN];

static void emit(ws_event_t event, const char *text) {
    ws_event_cb_t cb = s_cb;
    if (cb != NULL) {
        cb(event, text, s_cb_ctx);
    }
}

static void on_ws_data(const uint8_t *data, size_t len) {
    /* Text frames only; parse {"type": "...", ...}. The WS client dispatches
     * DATA events synchronously, so data stays valid for this callback — no
     * copy needed. */
    cJSON *root = cJSON_ParseWithLength((const char *)data, len);
    if (root == NULL) {
        return;
    }
    const cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "type");
    const char *type_s = cJSON_IsString(type) ? type->valuestring : "";

    /* Key replies are independent of audio. Never route a failed tap
     * through the upload error path or retry a potentially delivered key. */
    if (!strcmp(type_s, "key_ack") || !strcmp(type_s, "key_error")) {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(root, "id");
        const cJSON *key = cJSON_GetObjectItemCaseSensitive(root, "key");
        device_log_event("KEY", "%s id=%d key=%.20s", type_s,
                         cJSON_IsNumber(id) ? id->valueint : -1,
                         cJSON_IsString(key) ? key->valuestring : "?");
        cJSON_Delete(root);
        return;
    }
    ws_event_t event = ws_event_from_name(type_s);
    switch (event) {
    case WS_EVT_VOICE_START:
        device_log_event("WS RECV", "voice_start");
        emit(WS_EVT_VOICE_START, NULL);
        break;
    case WS_EVT_UTTERANCE_END:
        device_log_event("WS RECV", "utterance_end");
        emit(WS_EVT_UTTERANCE_END, NULL);
        break;
    case WS_EVT_FINAL: {
        const cJSON *text = cJSON_GetObjectItemCaseSensitive(root, "text");
        const char *text_s = cJSON_IsString(text) ? text->valuestring : "";
        device_log_event("WS RECV", "final");
        emit(WS_EVT_FINAL, text_s);
        break;
    }
    case WS_EVT_DROPPED:
        device_log_event("WS RECV", "dropped");
        emit(WS_EVT_DROPPED, NULL);
        break;
    case WS_EVT_ERROR: {
        /* Server sends {"type":"error","detail":"..."} (ws_stream.py). */
        const cJSON *detail = cJSON_GetObjectItemCaseSensitive(root, "detail");
        const char *detail_s = cJSON_IsString(detail) ? detail->valuestring
                                                      : NULL;
        device_log_event("WS RECV", "error %s",
                         detail_s != NULL ? detail_s : "(no detail)");
        emit(WS_EVT_ERROR, detail_s);
        break;
    }
    case WS_EVT_CONFIG_SET: {
        /* Heap copy: the payload outlives this callback, and the event
         * callback owns it (must free; see ws_transcribe.h). */
        char *payload = malloc(len + 1);
        if (payload == NULL) {
            break;
        }
        memcpy(payload, data, len);
        payload[len] = '\0';
        ws_event_cb_t cb = s_cb;
        if (cb != NULL) {
            cb(WS_EVT_CONFIG_SET, payload, s_cb_ctx);
        } else {
            free(payload);
        }
        break;
    }
    case WS_EVT_CONFIG_GET:
        /* No payload: the device replies from its current config. */
        device_log_event("WS RECV", "config_get");
        emit(WS_EVT_CONFIG_GET, NULL);
        break;
    case WS_EVT_LOG_GET:
        /* No payload: the device replies with its stored log. */
        device_log_event("WS RECV", "log_get");
        emit(WS_EVT_LOG_GET, NULL);
        break;
    case WS_EVT_VERSION_GET:
        /* No payload: the device replies with its firmware version. */
        device_log_event("WS RECV", "version_get");
        emit(WS_EVT_VERSION_GET, NULL);
        break;
    default:
        break;
    }
    cJSON_Delete(root);
}

static void on_ws_event(void *arg, esp_event_base_t base, int32_t event_id,
                        void *event_data) {
    (void)arg;
    (void)base;
    if (event_id == WEBSOCKET_EVENT_CONNECTED) {
        ++s_connection;
        ESP_LOGI(TAG, "connected");
        emit(WS_EVT_CONNECTED, NULL);
    } else if (event_id == WEBSOCKET_EVENT_DISCONNECTED) {
        ++s_connection;
        ESP_LOGW(TAG, "disconnected");
        emit(WS_EVT_DISCONNECTED, NULL);
    } else if (event_id == WEBSOCKET_EVENT_DATA) {
        esp_websocket_event_data_t *d = event_data;
        if (d->op_code == 1 && d->data_len > 0 && d->fin) { /* full text frame */
            on_ws_data((const uint8_t *)d->data_ptr, (size_t)d->data_len);
        } else if (d->op_code == 1 && !d->fin) {
            /* Fragmented text frame: LAN messages fit one segment; skipping a
             * non-fin chunk beats misparsing half a JSON. Warn once. */
            static bool frag_warned;
            if (!frag_warned) {
                frag_warned = true;
                ESP_LOGW(TAG, "fragmented WS text frame dropped");
            }
        }
    } else if (event_id == WEBSOCKET_EVENT_ERROR) {
        ESP_LOGW(TAG, "ws error");
    }
}

static void send_marker_json(ws_control_t control) {
    const char *type = ws_control_name(control);
    if (type == NULL) {
        ESP_LOGW(TAG, "unknown marker %d", (int)control);
        return;
    }
    char buf[48];
    int n = snprintf(buf, sizeof buf, "{\"type\":\"%s\"}", type);
    if (n <= 0) {
        return;
    }
    if (!esp_websocket_client_is_connected(s_client)) {
        ESP_LOGD(TAG, "marker %s dropped (not connected)", type);
        return;
    }
    if (esp_websocket_client_send_text(s_client, buf, n, pdMS_TO_TICKS(2000)) <
        0) {
        ESP_LOGW(TAG, "marker send failed: %s", type);
        return;
    }
    device_log_event("WS SENT", "%s", type);
}

static void send_text_json(const char *json) {
    size_t n = strlen(json);
    if (!esp_websocket_client_is_connected(s_client)) {
        ESP_LOGD(TAG, "text dropped (not connected)");
        return;
    }
    if (esp_websocket_client_send_text(s_client, json, n, pdMS_TO_TICKS(2000)) <
        0) {
        ESP_LOGW(TAG, "text send failed");
    }
}

static void flush_audio(StreamBufferHandle_t sb, uint8_t *frame) {
    while (xStreamBufferBytesAvailable(sb) >= WS_CHUNK_BYTES) {
        if (xStreamBufferReceive(sb, frame, WS_CHUNK_BYTES, 0) !=
            WS_CHUNK_BYTES) {
            break;
        }
        if (esp_websocket_client_is_connected(s_client)) {
            esp_websocket_client_send_bin(s_client, (const char *)frame,
                                          WS_CHUNK_BYTES, pdMS_TO_TICKS(2000));
        }
    }
}

static esp_websocket_client_handle_t client_create(const char *url) {
    esp_websocket_client_config_t cfg = {
        .uri = url,
        .reconnect_timeout_ms = 2000,
        .network_timeout_ms = 5000,
        .ping_interval_sec = 5,
        .buffer_size = 4096,
    };
    esp_websocket_client_handle_t c = esp_websocket_client_init(&cfg);
    if (c == NULL) {
        return NULL;
    }
    esp_websocket_register_events(c, WEBSOCKET_EVENT_ANY, on_ws_event, NULL);
    if (esp_websocket_client_start(c) != ESP_OK) {
        esp_websocket_client_destroy(c);
        return NULL;
    }
    return c;
}

/* Runs on the sender task, which is the only writer of s_client. The lock
 * only serializes the pointer swap against ws_transcribe_is_connected(). */
static void reconfigure_client(const char *url) {
    if (s_client == NULL) {
        ESP_LOGE(TAG, "reconfigure: no client to swap");
        return;
    }
    if (s_lock != NULL) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
    }
    esp_websocket_client_stop(s_client);
    esp_websocket_client_destroy(s_client);
    s_client = client_create(url);
    if (s_lock != NULL) {
        xSemaphoreGive(s_lock);
    }
    if (s_client == NULL) {
        ESP_LOGE(TAG, "reconfigure failed — WS client lost until reboot");
    } else {
        ESP_LOGI(TAG, "reconfigured uri=%s", url);
    }
}

/* Stream-buffer message contract: the capture task (audio_i2s.c) MUST send
 * WS_CHUNK_BYTES-sized messages. FreeRTOS stream buffers are
 * message-preserving — xStreamBufferReceive returns ONE message regardless
 * of the requested size, so smaller capture messages would be read, fail
 * the == WS_CHUNK_BYTES check, and be silently dropped. */
static void sender_task(void *arg) {
    (void)arg;
    static uint8_t frame[WS_CHUNK_BYTES];
    StreamBufferHandle_t sb = NULL;
    ws_out_item_t item;
    for (;;) {
        if (sb == NULL) {
            sb = audio_i2s_stream();
            if (sb == NULL) {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
        }
        while (xQueueReceive(s_out_q, &item, 0) == pdTRUE) {
            if (item.kind == WS_OUT_RECONFIGURE) {
                reconfigure_client(item.text);
                free(item.text);
                continue;
            }
            if (item.kind == WS_OUT_KEY) {
                if (s_client && item.connection == s_connection)
                    send_text_json(item.text);
                free(item.text);
                continue;
            }
            flush_audio(sb, frame);
            if (item.kind == WS_OUT_TEXT) {
                send_text_json(item.text);
                free(item.text);
                continue;
            }
            switch (item.control) {
            case WS_CONTROL_SESSION_START:
                /* Stale-audio protection is the sender's continuous drain plus
                 * server-side out-of-session gating (a reset here is best-effort). */
                send_marker_json(WS_CONTROL_SESSION_START);
                break;
            case WS_CONTROL_SESSION_STOP:
                send_marker_json(WS_CONTROL_SESSION_STOP);
                break;
            case WS_CONTROL_UTTERANCE_START:
                send_marker_json(WS_CONTROL_UTTERANCE_START);
                break;
            case WS_CONTROL_UTTERANCE_END:
                send_marker_json(WS_CONTROL_UTTERANCE_END);
                break;
            }
        }
        if (xStreamBufferReceive(sb, frame, WS_CHUNK_BYTES,
                                 pdMS_TO_TICKS(20)) == WS_CHUNK_BYTES) {
            if (esp_websocket_client_is_connected(s_client)) {
                esp_websocket_client_send_bin(s_client, (const char *)frame,
                                              WS_CHUNK_BYTES,
                                              pdMS_TO_TICKS(2000));
            }
        }
    }
}

static int post_out(const ws_out_item_t *item) {
    if (s_out_q == NULL ||
        xQueueSend(s_out_q, item, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGE(TAG, "out queue full");
        return -1;
    }
    return 0;
}

int ws_transcribe_session_start(void) {
    ws_out_item_t item = {.kind = WS_OUT_MARKER,
                          .control = WS_CONTROL_SESSION_START};
    return post_out(&item);
}
int ws_transcribe_session_stop(void) {
    ws_out_item_t item = {.kind = WS_OUT_MARKER,
                          .control = WS_CONTROL_SESSION_STOP};
    return post_out(&item);
}
int ws_transcribe_utterance_start(void) {
    ws_out_item_t item = {.kind = WS_OUT_MARKER,
                          .control = WS_CONTROL_UTTERANCE_START};
    return post_out(&item);
}
int ws_transcribe_utterance_end(void) {
    ws_out_item_t item = {.kind = WS_OUT_MARKER,
                          .control = WS_CONTROL_UTTERANCE_END};
    return post_out(&item);
}

int ws_transcribe_send_key(const char *json) {
    /* Reserve room for microphone session and utterance markers. */
    unsigned connection = s_connection;
    if (!json || !s_out_q || uxQueueSpacesAvailable(s_out_q) <= 2 ||
        !ws_transcribe_is_connected()) return -1;
    ws_out_item_t item = {.kind = WS_OUT_KEY, .connection = connection,
                          .text = strdup(json)};
    if (!item.text) return -1;
    if (xQueueSend(s_out_q, &item, 0) != pdTRUE) {
        free(item.text);
        return -1;
    }
    return 0;
}

int ws_transcribe_send_text(const char *json) {
    if (json == NULL) {
        return -1;
    }
    size_t n = strlen(json);
    if (n >= WS_OUT_TEXT_MAX) {
        ESP_LOGW(TAG, "text frame too long (%d bytes)", (int)n);
        return -1;
    }
    char *text = malloc(n + 1);
    if (text == NULL) {
        ESP_LOGW(TAG, "text frame alloc failed (%d bytes)", (int)n + 1);
        return -1;
    }
    memcpy(text, json, n + 1);
    ws_out_item_t item = {.kind = WS_OUT_TEXT, .text = text};
    if (post_out(&item) != 0) {
        free(text);
        return -1;
    }
    return 0;
}

int ws_transcribe_reconfigure(const char *parakeet_base_url) {
    char *url = malloc(WS_URL_MAX_LEN);
    if (url == NULL) {
        ESP_LOGE(TAG, "reconfigure alloc failed");
        return -1;
    }
    if (ws_url_from_base(parakeet_base_url, url, WS_URL_MAX_LEN) != 0) {
        ESP_LOGE(TAG, "bad base URL: %s",
                 parakeet_base_url ? parakeet_base_url : "(null)");
        free(url);
        return -1;
    }
    ws_out_item_t item = {.kind = WS_OUT_RECONFIGURE, .text = url};
    if (post_out(&item) != 0) {
        free(url);
        return -1;
    }
    return 0;
}

bool ws_transcribe_is_connected(void) {
    bool connected = false;
    if (s_lock != NULL) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
    }
    if (s_client != NULL) {
        connected = esp_websocket_client_is_connected(s_client);
    }
    if (s_lock != NULL) {
        xSemaphoreGive(s_lock);
    }
    return connected;
}

int ws_transcribe_init(const char *parakeet_base_url, ws_event_cb_t cb,
                       void *ctx) {
    if (ws_url_from_base(parakeet_base_url, s_url, sizeof s_url) != 0) {
        ESP_LOGE(TAG, "bad base URL: %s",
                 parakeet_base_url ? parakeet_base_url : "(null)");
        return -1;
    }
    s_cb = cb;
    s_cb_ctx = ctx;
    s_out_q = xQueueCreate(WS_OUT_Q_LEN, sizeof(ws_out_item_t));
    if (s_out_q == NULL) {
        return -1;
    }
    s_lock = xSemaphoreCreateMutex();

    s_client = client_create(s_url);
    if (s_client == NULL) {
        vQueueDelete(s_out_q);
        s_out_q = NULL;
        return -1;
    }
    if (xTaskCreatePinnedToCore(sender_task, "ws_send", 6144, NULL, 5, NULL,
                                1) != pdPASS) {
        esp_websocket_client_stop(s_client);
        esp_websocket_client_destroy(s_client);
        s_client = NULL;
        vQueueDelete(s_out_q);
        s_out_q = NULL;
        return -1;
    }
    ESP_LOGI(TAG, "init ok uri=%s", s_url);
    return 0;
}
