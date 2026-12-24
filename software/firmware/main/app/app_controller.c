#include "app_controller.h"

#include "audio_i2s.h"
#ifndef DICTATION_WIFI_ONLY
#include "ble_hid_kbd.h"
#endif
#include "config_cmd.h"
#include "device_log.h"
#include "led_hw.h"
#include "sleep_mode.h"
#include "triple_press.h"
#ifndef DICTATION_WIFI_ONLY
#include "voice_commands.h"
#endif
#include "ws_transcribe.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "controller";

typedef enum {
    CTRL_BUTTON_EDGE = 0,
    CTRL_CONTEXT,
#ifdef DICTATION_WIFI_ONLY
    CTRL_DELETE_WORD,
#endif
    CTRL_UPLOAD_OK,
    CTRL_UPLOAD_FAIL,
    CTRL_TYPE_DONE,
    CTRL_TYPE_FAIL,
    CTRL_OS_CHANGE,
    CTRL_WS_EVENT,
} controller_event_type_t;

typedef struct {
    controller_event_type_t type;
    int value;
    ws_event_t ws_event;
    char text[128];
} controller_event_t;

static int post_controller(app_controller_t *ctl, controller_event_type_t type,
                           int value, TickType_t wait) {
    controller_event_t event = {.type = type, .value = value};
    if (ctl->controller_q == NULL ||
        xQueueSend(ctl->controller_q, &event, wait) != pdTRUE) {
        ESP_LOGE(TAG, "controller queue full (event=%d)", (int)type);
        return -1;
    }
    return 0;
}

static int post_ws_event(app_controller_t *ctl, ws_event_t ws_event,
                         const char *text) {
    controller_event_t event = {
        .type = CTRL_WS_EVENT,
        .ws_event = ws_event,
    };
    if (text != NULL) {
        strncpy(event.text, text, sizeof event.text - 1);
        event.text[sizeof event.text - 1] = '\0';
    }
    if (ctl->controller_q == NULL ||
        xQueueSend(ctl->controller_q, &event, 0) != pdTRUE) {
        return -1;
    }
    return 0;
}

/* ------------------------- worker: transcript -> keys -------------------- */

/* Only this worker writes keyboard reports. A zero keycode denotes text. */
typedef struct {
    uint8_t keycode;
    char text[512];
} output_job_t;

static void worker_task(void *arg) {
    app_controller_t *ctl = (app_controller_t *)arg;
    static output_job_t job;
    const char *text_buf = job.text;
    for (;;) {
        if (xQueueReceive(ctl->output_q, &job, portMAX_DELAY) !=
            pdTRUE) {
            continue;
        }
        if (job.keycode) {
#ifndef DICTATION_WIFI_ONLY
            ble_hid_tap(job.keycode);
#endif
            continue;
        }
        if (text_buf[0] == '\0') {
            post_controller(ctl, CTRL_UPLOAD_FAIL, 0, portMAX_DELAY);
            continue;
        }
        post_controller(ctl, CTRL_UPLOAD_OK, 0, portMAX_DELAY);
#ifdef DICTATION_WIFI_ONLY
        /* WiFi-only build: the server already has the final transcript;
         * there is no BLE output side to drive. Log the skipped output and
         * finish the FSM cycle. */
        device_log_event("OUTPUT", "wifi_only (no BLE)");
        post_controller(ctl, CTRL_TYPE_DONE, 0, portMAX_DELAY);
        continue;
#else
        ble_hid_request_fast_conn();
        if (!ble_hid_is_connected()) {
            ESP_LOGW(TAG, "BLE not connected — cannot type");
            post_controller(ctl, CTRL_TYPE_FAIL, 0, portMAX_DELAY);
            continue;
        }
        os_type_t os;
        if (voice_commands_extract_os_change(text_buf, &os)) {
            /* The controller persists the config — never write shared
             * state from this task. */
            post_controller(ctl, CTRL_OS_CHANGE, (int)os, portMAX_DELAY);
            continue;
        }
        if (ble_hid_type_ascii(text_buf) != 0) {
            device_log_event("TYPE_FAIL", "ble not ready");
            post_controller(ctl, CTRL_TYPE_FAIL, 0, portMAX_DELAY);
            continue;
        }
        device_log_event("TYPE_DONE", "keys=%u ms=%u",
                         (unsigned)ble_hid_last_type_count(),
                         (unsigned)ble_hid_last_type_ms());
        post_controller(ctl, CTRL_TYPE_DONE, 0, portMAX_DELAY);
#endif
    }
}

/* ------------------------ controller: session + FSM ---------------------- */

static void set_led_from_fsm(const app_controller_t *ctl) {
    led_hw_set_state(app_fsm_state(&ctl->fsm));
}

static void handle_processing_error(app_controller_t *ctl, app_event_t event) {
    app_state_t prior_state = app_fsm_state(&ctl->fsm);
    if (app_fsm_handle(&ctl->fsm, event) != 0) {
        return;
    }
    /* Leaving RECORDING through an error must stop capture: otherwise
     * s_streaming stays true and every later click fails
     * audio_i2s_start_stream() — permanent ERROR blink, no session. VAD is
     * exempt: its armed session keeps streaming across the error-ack
     * (RECORDING→ERROR→LISTENING resumes on reconnect). */
    if (prior_state == APP_ST_RECORDING &&
        ctl->cfg->trigger_mode != APP_TRIG_VAD) {
        audio_i2s_stop_stream();
    }
    set_led_from_fsm(ctl);
    vTaskDelay(pdMS_TO_TICKS(500));
    app_fsm_handle(&ctl->fsm, APP_EV_ERROR_ACK);
    set_led_from_fsm(ctl);
}

static void handle_button_edge(app_controller_t *ctl, int down) {
    app_event_t event;
    if (!app_fsm_button_edge(&ctl->fsm, down, &event)) {
        return;
    }

    app_state_t prior_state = app_fsm_state(&ctl->fsm);
    if (app_fsm_handle(&ctl->fsm, event) != 0) {
        return;
    }
    set_led_from_fsm(ctl);

    if (event == APP_EV_START) {
        if (!ws_transcribe_is_connected()) {
            device_log_event("CLICK_FAIL", "ws_down");
            handle_processing_error(ctl, APP_EV_AUDIO_FAIL);
        } else if (audio_i2s_start_stream() != 0) {
            device_log_event("CLICK_FAIL", "audio_start streaming=%d",
                             audio_i2s_busy());
            handle_processing_error(ctl, APP_EV_AUDIO_FAIL);
        } else {
            ws_transcribe_session_start();
            if (ctl->cfg->trigger_mode != APP_TRIG_VAD) {
                ws_transcribe_utterance_start();
            }
        }
    } else if (event == APP_EV_STOP) {
        audio_i2s_stop_stream();
        if (ctl->cfg->trigger_mode != APP_TRIG_VAD) {
            ws_transcribe_utterance_end();
        }
        ws_transcribe_session_stop();
    } else if (event == APP_EV_ARM) {
        if (!ws_transcribe_is_connected()) {
            device_log_event("CLICK_FAIL", "ws_down");
            handle_processing_error(ctl, APP_EV_AUDIO_FAIL);
            return;
        }
        if (audio_i2s_start_stream() != 0) {
            device_log_event("CLICK_FAIL", "audio_start streaming=%d",
                             audio_i2s_busy());
            handle_processing_error(ctl, APP_EV_AUDIO_FAIL);
            return;
        }
        ws_transcribe_session_start();
    } else if (event == APP_EV_DISARM && prior_state != APP_ST_IDLE) {
        audio_i2s_stop_stream();
        ws_transcribe_session_stop();
    }
}

/* ------------------------------ config_set ------------------------------- */

static void send_config_ack(int ok, const char *detail) {
    char buf[CONFIG_CMD_ACK_MAX];
    if (config_cmd_build_ack(buf, sizeof buf, ok, detail) > 0) {
        ws_transcribe_send_text(buf);
    }
}

/* Runs on the controller task: parse + validate the payload, persist to
 * NVS, then apply changes live where feasible. The ack is queued to the WS
 * sender before any reconfigure, so it reaches the server over the current
 * connection. */
static void handle_config_cmd(app_controller_t *ctl, char *payload) {
    app_config_t merged;
    uint32_t changed = 0;
    config_cmd_result_t result;
    if (config_cmd_apply(payload, ctl->cfg, &merged, &changed, &result) !=
        0) {
        ESP_LOGW(TAG, "config_set rejected: %s",
                 result.detail[0] ? result.detail : "(no detail)");
        device_log_event("CONFIG_SET", "ok=0 detail=%s",
                         result.detail[0] ? result.detail : "(no detail)");
        send_config_ack(0, result.detail);
        free(payload);
        return;
    }
    if (app_config_save_nvs(&merged) != 0) {
        ESP_LOGE(TAG, "config_set: nvs save failed");
        device_log_event("CONFIG_SET", "ok=0 detail=nvs write failed");
        send_config_ack(0, "nvs write failed");
        free(payload);
        return;
    }
    *ctl->cfg = merged;
#ifndef DICTATION_WIFI_ONLY
    if (changed & CFG_F_OS_TYPE) {
        voice_commands_set_os(ctl->cfg->os_type);
    }
#endif
    if ((changed & CFG_F_TRIGGER) != 0 &&
        app_fsm_state(&ctl->fsm) == APP_ST_IDLE) {
        app_fsm_init(&ctl->fsm, ctl->cfg->trigger_mode);
    }
    send_config_ack(1, NULL);
    if (changed & CFG_F_BASE_URL) {
        if (ws_transcribe_reconfigure(ctl->cfg->parakeet_base_url) != 0) {
            ESP_LOGW(TAG,
                     "config_set: url applies on reboot (reconfigure failed)");
        }
    }
    char fields[160];
    config_cmd_changed_fields(changed, fields, sizeof fields);
    device_log_event("CONFIG_SET", "fields=%s ok=1",
                     fields[0] != '\0' ? fields : "(none)");
    ESP_LOGI(TAG, "config_set applied (changed=0x%x)", (unsigned)changed);
    free(payload);
}

/* --------------------------- controller task ----------------------------- */

static void handle_ws_event(app_controller_t *ctl,
                            const controller_event_t *event) {
    switch (event->ws_event) {
    case WS_EVT_VOICE_START:
        if (app_fsm_handle(&ctl->fsm, APP_EV_VOICE_START) == 0) {
            set_led_from_fsm(ctl);
        }
        break;
    case WS_EVT_UTTERANCE_END:
        if (app_fsm_handle(&ctl->fsm, APP_EV_UTTERANCE_READY) == 0) {
            set_led_from_fsm(ctl);
        }
        break;
    case WS_EVT_DROPPED:
        if (app_fsm_handle(&ctl->fsm, APP_EV_UTTERANCE_DROPPED) == 0) {
            set_led_from_fsm(ctl);
        }
        break;
    case WS_EVT_CONNECTED:
        if (app_fsm_state(&ctl->fsm) == APP_ST_LISTENING) {
            ws_transcribe_session_start();
        } else if (app_fsm_state(&ctl->fsm) == APP_ST_RECORDING) {
            ws_transcribe_session_start();
            if (ctl->cfg->trigger_mode != APP_TRIG_VAD) {
                ws_transcribe_utterance_start();
            }
        }
        /* Catch-up: push everything logged while disconnected
         * (boot/sleep lines predate the connection). The server
         * dedupes lines it already saw live. */
        device_log_push_pending();
        break;
    case WS_EVT_DISCONNECTED:
        if (app_fsm_state(&ctl->fsm) == APP_ST_UPLOADING) {
            handle_processing_error(ctl, APP_EV_UPLOAD_FAIL);
        } else if (app_fsm_state(&ctl->fsm) == APP_ST_RECORDING) {
            device_log_event("SESSION_ABORT", "ws_disconnect mid-recording");
            handle_processing_error(ctl, APP_EV_AUDIO_FAIL);
        }
        /* LISTENING/IDLE: silent — auto-reconnect + case 4 re-arm */
        break;
    case WS_EVT_ERROR:
        ESP_LOGW(TAG, "ws error: %s",
                 event->text[0] ? event->text : "(no detail)");
        handle_processing_error(ctl, APP_EV_UPLOAD_FAIL);
        break;
    case WS_EVT_CONFIG_GET: {
        static char report_buf[CONFIG_CMD_REPORT_MAX];
        if (config_cmd_build_report(ctl->cfg, report_buf,
                                    sizeof report_buf) > 0) {
            ws_transcribe_send_text(report_buf);
        }
        return;
    }
    case WS_EVT_LOG_GET: {
        /* Runs on the controller task: read the log tail from flash
         * and queue the report to the WS sender. */
        static char log_buf[DEVICE_LOG_TAIL_BYTES];
        static char report_buf[DEVICE_LOG_REPORT_MAX];
        size_t log_len = device_log_read_tail(log_buf, sizeof log_buf);
        if (device_log_build_report(report_buf, sizeof report_buf, log_buf,
                                    log_len) > 0) {
            ws_transcribe_send_text(report_buf);
        } else {
            ESP_LOGW(TAG, "log_report build failed");
        }
        break;
    }
    default:
        break;
    }
}

static void controller_task(void *arg) {
    app_controller_t *ctl = (app_controller_t *)arg;
    controller_event_t event;
    for (;;) {
        char *payload;
        while (ctl->cfg_cmd_q != NULL &&
               xQueueReceive(ctl->cfg_cmd_q, &payload, 0) == pdTRUE) {
            handle_config_cmd(ctl, payload);
        }
        if (xQueueReceive(ctl->controller_q, &event, pdMS_TO_TICKS(500)) !=
            pdTRUE) {
            continue;
        }
        switch (event.type) {
#ifdef DICTATION_WIFI_ONLY
        case CTRL_DELETE_WORD:
#endif
        case CTRL_CONTEXT: {
            int row = event.value / BTN_GESTURES;
            int gesture = event.value % BTN_GESTURES;
#ifdef DICTATION_WIFI_ONLY
            if (!ws_transcribe_is_connected()) break;
            bool chord = event.type == CTRL_DELETE_WORD;
            const char *name = "backspace";
            if (!chord) {
                uint8_t code = ctl->cfg->buttons[row][gesture];
                if (!code) break;
                name = button_action_name(code);
            }
            if (!name) break;
            /* Match Android's key names while retaining the saved config names. */
            if (!strcmp(name, "page_up")) name = "pageup";
            if (!strcmp(name, "page_down")) name = "pagedown";
            char json[96];
            int n = snprintf(json, sizeof json,
                             "{\"type\":\"key\",\"id\":%u,\"key\":\"%s\",\"modifiers\":[%s]}",
                             ++ctl->next_key_id, name, chord ? "\"ctrl\"" : "");
            if (n <= 0 || n >= (int)sizeof json || ws_transcribe_send_key(json))
                ESP_LOGW(TAG, "key %u dropped", ctl->next_key_id);
#else
            uint8_t code = ctl->cfg->buttons[row][gesture];
            if (!code) break;
            /* Leave room for a final transcript even during repeated taps. */
            if (ble_hid_is_connected() && uxQueueSpacesAvailable(ctl->output_q) > 1) {
                static output_job_t key;
                key.keycode = code;
                xQueueSend(ctl->output_q, &key, 0);
            }
#endif
            break;
        }
        case CTRL_BUTTON_EDGE:
            handle_button_edge(ctl, event.value);
            break;
        case CTRL_UPLOAD_OK:
            if (app_fsm_handle(&ctl->fsm, APP_EV_UPLOAD_OK) == 0) {
                set_led_from_fsm(ctl);
            }
            break;
        case CTRL_UPLOAD_FAIL:
            handle_processing_error(ctl, APP_EV_UPLOAD_FAIL);
            break;
        case CTRL_TYPE_DONE:
            if (app_fsm_handle(&ctl->fsm, APP_EV_TYPE_DONE) == 0) {
                set_led_from_fsm(ctl);
            }
            break;
        case CTRL_TYPE_FAIL:
            handle_processing_error(ctl, APP_EV_TYPE_FAIL);
            break;
#ifndef DICTATION_WIFI_ONLY
        case CTRL_OS_CHANGE:
            /* OS-change command: apply + persist on the task that owns cfg
             * (the worker only detected the command). */
            ctl->cfg->os_type = (os_type_t)event.value;
            voice_commands_set_os(ctl->cfg->os_type);
            if (app_config_save_nvs(ctl->cfg) != 0) {
                ESP_LOGW(TAG, "os change: nvs save failed");
            }
            device_log_event("TYPE_DONE", "os_change");
            if (app_fsm_handle(&ctl->fsm, APP_EV_TYPE_DONE) == 0) {
                set_led_from_fsm(ctl);
            }
            break;
#endif
        case CTRL_WS_EVENT:
            handle_ws_event(ctl, &event);
            break;
        default:
            break;
        }
    }
}

/* --------------------------- public interface ---------------------------- */

void app_controller_button_edge(int id, int value, void *ctx) {
    app_controller_t *ctl = (app_controller_t *)ctx;
    sleep_mode_activity();
    if (id == BTN_MIC) {
        triple_press_feed(value);
        post_controller(ctl, CTRL_BUTTON_EDGE, value, 0);
#ifdef DICTATION_WIFI_ONLY
    } else if (id == BTN_ENTER_DOWN) {
        post_controller(ctl, CTRL_DELETE_WORD, 0, 0);
#endif
    } else if (id > BTN_MIC && id < BTN_COUNT && value >= 0 && value < BTN_GESTURES) {
        post_controller(ctl, CTRL_CONTEXT, (id - 1) * BTN_GESTURES + value, 0);
    }
}

void app_controller_ws_event(ws_event_t event, const char *text, void *ctx) {
    app_controller_t *ctl = (app_controller_t *)ctx;
    switch (event) {
    case WS_EVT_CONNECTED:
        device_log_event("WS", "CONNECTED");
        ESP_LOGI(TAG, "ws up");
        post_ws_event(ctl, WS_EVT_CONNECTED, NULL);
        return;
    case WS_EVT_DISCONNECTED:
        device_log_event("WS", "DISCONNECTED");
        ESP_LOGW(TAG, "ws down");
        post_ws_event(ctl, WS_EVT_DISCONNECTED, NULL);
        return;
    case WS_EVT_VOICE_START:
        sleep_mode_activity();
        post_ws_event(ctl, WS_EVT_VOICE_START, NULL);
        return;
    case WS_EVT_UTTERANCE_END:
        sleep_mode_activity();
        post_ws_event(ctl, WS_EVT_UTTERANCE_END, NULL);
        return;
    case WS_EVT_DROPPED:
        post_ws_event(ctl, WS_EVT_DROPPED, NULL);
        return;
    case WS_EVT_FINAL: {
        /* Runs on the WS client task (TCP reads + pings) — never block. */
        static output_job_t final_job;
        strncpy(final_job.text, text != NULL ? text : "", sizeof final_job.text - 1);
        final_job.text[sizeof final_job.text - 1] = '\0';
        sleep_mode_activity();
        if (ctl->output_q != NULL &&
            xQueueSend(ctl->output_q, &final_job, 0) != pdTRUE) {
            ESP_LOGW(TAG, "transcript queue full — dropped");
        }
        return;
    }
    case WS_EVT_ERROR:
        post_ws_event(ctl, WS_EVT_ERROR, text);
        return;
    case WS_EVT_CONFIG_SET: {
        /* Payload is a heap copy owned by the callback (ws_transcribe.h);
         * hand it to the controller task or free it. */
        char *payload = (char *)text;
        if (text == NULL) {
            return;
        }
        if (ctl->cfg_cmd_q == NULL ||
            xQueueSend(ctl->cfg_cmd_q, &payload, 0) != pdTRUE) {
            free(payload);
        }
        return;
    }
    case WS_EVT_CONFIG_GET:
        post_ws_event(ctl, WS_EVT_CONFIG_GET, NULL);
        return;
    case WS_EVT_LOG_GET:
        /* Handled on the controller task: the log tail is read from flash
         * there, never in the WS callback. */
        post_ws_event(ctl, WS_EVT_LOG_GET, NULL);
        return;
    case WS_EVT_VERSION_GET: {
        /* Runs on the WS client task — non-blocking; the report is queued
         * to the sender like the acks (static buffer, no heap). */
        static char report_buf[WS_VERSION_REPORT_MAX];
        if (ws_build_version_report(report_buf, sizeof report_buf) > 0) {
            ws_transcribe_send_text(report_buf);
        }
        return;
    }
    case WS_EVT_UNKNOWN:
        break;
    }
}

app_state_t app_controller_state(const app_controller_t *ctl) {
    return app_fsm_state(&ctl->fsm);
}

int app_controller_init(app_controller_t *ctl, app_config_t *cfg) {
    if (ctl == NULL || cfg == NULL) {
        return -1;
    }
    memset(ctl, 0, sizeof *ctl);
    ctl->cfg = cfg;

    app_fsm_init(&ctl->fsm, cfg->trigger_mode);
#ifndef DICTATION_WIFI_ONLY
    voice_commands_set_os(cfg->os_type);
#endif

    ctl->output_q = xQueueCreate(4, sizeof(output_job_t));
    ctl->cfg_cmd_q = xQueueCreate(2, sizeof(char *));
    ctl->controller_q = xQueueCreate(32, sizeof(controller_event_t));
    if (ctl->output_q == NULL || ctl->cfg_cmd_q == NULL ||
        ctl->controller_q == NULL) {
        return -1;
    }
    if (xTaskCreate(worker_task, "worker", 8192, ctl, 5, NULL) != pdPASS) {
        return -1;
    }
    if (xTaskCreate(controller_task, "controller", 4096, ctl, 6, NULL) !=
        pdPASS) {
        return -1;
    }
    return 0;
}
