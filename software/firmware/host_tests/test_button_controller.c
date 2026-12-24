#include <stdio.h>
#include "app_controller.h"
#include "audio_i2s.h"
#include "ble_hid_kbd.h"
#include "device_log.h"
#include "freertos/task.h"
#include "hid_keycodes.h"
#include "nvs.h"
#include "ws_transcribe.h"
#include <assert.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

static unsigned char saved[9];
static size_t saved_len;
static int write_error, commit_error;
int nvs_set_blob(int h, const char *key, const void *data, size_t len) {
    assert(!strcmp(key, "buttons_v1") && len == sizeof saved);
    if (write_error)
        return -1;
    memcpy(saved, data, len);
    saved_len = len;
    return 0;
}
int nvs_get_blob(int h, const char *key, void *data, size_t *len) {
    assert(!strcmp(key, "buttons_v1") && *len >= saved_len);
    if (!saved_len)
        return -1;
    memcpy(data, saved, saved_len);
    *len = saved_len;
    return 0;
}
int nvs_commit(int h) { return commit_error; }

/* Drain each real task until it would block on an empty queue. */
static jmp_buf blocked;
static void (*worker)(void *), (*controller)(void *);
static app_controller_t ctl;
static app_config_t cfg;
struct queue {
    unsigned cap, size, count;
    unsigned char bytes[8192];
};
static struct queue queues[3];
static int allocated;
QueueHandle_t xQueueCreate(unsigned cap, unsigned size) {
    assert(allocated < 3 && cap * size <= sizeof queues[0].bytes);
    QueueHandle_t q = &queues[allocated++];
    q->size = size;
    q->cap = cap;
    return q;
}
unsigned uxQueueSpacesAvailable(QueueHandle_t q) { return q->cap - q->count; }
int xQueueSend(QueueHandle_t q, const void *data, TickType_t wait) {
    if (!uxQueueSpacesAvailable(q))
        return 0;
    memcpy(q->bytes + q->count++ * q->size, data, q->size);
    return 1;
}
int xQueueReceive(QueueHandle_t q, void *data, TickType_t wait) {
    if (!q->count) {
        if (wait)
            longjmp(blocked, 1);
        return 0;
    }
    memcpy(data, q->bytes, q->size);
    memmove(q->bytes, q->bytes + q->size, --q->count * q->size);
    return 1;
}
int xTaskCreate(void (*fn)(void *), const char *name, unsigned stack, void *ctx,
                int priority, void *handle) {
    if (!strcmp(name, "worker"))
        worker = fn;
    else
        controller = fn;
    return 1;
}
static void drain(void (*task)(void *)) {
    if (!setjmp(blocked))
        task(&ctl);
}
void vTaskDelay(TickType_t ticks) {}
static int edges, taps, connected, typed, recording;
static uint8_t last;
static unsigned key_count;
static int fail_key;
static char sent_key[128];
int ws_transcribe_send_key(const char *json) {
    assert(connected && strlen(json) < sizeof sent_key);
    ++key_count;
    strcpy(sent_key, json);
    return fail_key ? -1 : 0;
}
static char response[1024];
void triple_press_feed(int down) { edges++; }
void sleep_mode_activity(void) {}
void led_hw_set_state(app_state_t state) {}
int audio_i2s_start_stream(void) {
    recording = 1;
    return 0;
}
int audio_i2s_stop_stream(void) {
    recording = 0;
    return 0;
}
bool audio_i2s_busy(void) { return recording; }
bool ws_transcribe_is_connected(void) { return connected; }
int ws_transcribe_reconfigure(const char *url) { return 0; }
int ws_transcribe_session_start(void) { return 0; }
int ws_transcribe_session_stop(void) { return 0; }
int ws_transcribe_utterance_start(void) { return 0; }
int ws_transcribe_utterance_end(void) { return 0; }
int ws_transcribe_send_text(const char *s) {
    assert(strlen(s) < sizeof response);
    strcpy(response, s);
    return 0;
}
size_t ws_build_version_report(char *buf, size_t size) { return 0; }
void device_log_event(const char *event, const char *fmt, ...) {}
size_t device_log_read_tail(char *buf, size_t size) { return 0; }
size_t device_log_build_report(char *buf, size_t size, const char *text,
                               size_t len) {
    return 0;
}
#ifndef DICTATION_WIFI_ONLY
int ble_hid_is_connected(void) { return connected; }
void ble_hid_tap(uint8_t keycode) {
    last = keycode;
    taps++;
}
void ble_hid_request_fast_conn(void) {}
int ble_hid_type_ascii(const char *text) {
    assert(!strcmp(text, "hello"));
    typed++;
    return 0;
}
unsigned ble_hid_last_type_count(void) { return 5; }
uint32_t ble_hid_last_type_ms(void) { return 1; }
void voice_commands_set_os(os_type_t os) {}
int voice_commands_extract_os_change(const char *text, os_type_t *os) {
    return 0;
}
#endif

static void configure(int ok) {
    char *cmd = strdup("{\"config\":{\"buttons\":{\"10\":{\"single\":\"tab\","
                       "\"long\":\"none\"}}}}");
    app_controller_ws_event(WS_EVT_CONFIG_SET, cmd, &ctl);
    drain(controller);
    assert(strstr(response, ok ? "\"ok\":true" : "\"ok\":false"));
}

int main(void) {
    app_config_load_nvs(&cfg);
    assert(cfg.buttons[0][0] == HID_KEY_UP);
    cfg.trigger_mode = APP_TRIG_PTT;
    assert(!app_controller_init(&ctl, &cfg));
    write_error = 1;
    configure(0);
    write_error = 0;
    commit_error = 1;
    configure(0);
    commit_error = 0;
    assert(cfg.buttons[0][0] == HID_KEY_UP);
    configure(1);
    assert(cfg.buttons[0][0] == HID_KEY_TAB && !cfg.buttons[0][2]);
    app_controller_ws_event(WS_EVT_CONFIG_GET, NULL, &ctl);
    drain(controller);
    assert(strstr(response, "\"single\":\"tab\""));
    app_config_t boot;
    app_config_load_nvs(&boot);
    assert(!memcmp(boot.buttons, cfg.buttons, sizeof cfg.buttons));
    saved_len--;
    app_config_load_nvs(&boot);
    assert(boot.buttons[0][0] == HID_KEY_UP);
    saved_len++;
    saved[8] = 255;
    app_config_load_nvs(&boot);
    assert(boot.buttons[0][0] == HID_KEY_UP);

    app_controller_button_edge(1, BTN_SINGLE, &ctl);
    drain(controller);
    connected = 1;
    drain(worker);
    assert(!taps && !key_count);
    app_controller_button_edge(BTN_MIC, 1, &ctl);
    drain(controller);
    assert(recording && edges == 1);
    for (int id = 1; id < BTN_COUNT; id++)
        for (int g = 0; g < BTN_GESTURES; g++) {
            unsigned previous = key_count;
            int before = taps;
            app_controller_button_edge(id, g, &ctl);
            drain(controller);
            drain(worker);
#ifdef DICTATION_WIFI_ONLY
            const char *names[][3] = {{"tab","pageup",NULL},{"enter","escape","space"},{"down","pagedown","end"}};
            const char *name = names[id-1][g];
            assert(!taps && key_count == previous + !!name);
            if (name) {
                char expected[128];
                snprintf(expected, sizeof expected,
                         "{\"type\":\"key\",\"id\":%u,\"key\":\"%s\",\"modifiers\":[]}", key_count, name);
                assert(!strcmp(sent_key, expected));
            }
#else
            uint8_t code = cfg.buttons[id - 1][g];
            assert(taps == before + !!code && (!code || last == code));
#endif
            assert(recording && edges == 1 &&
                   app_controller_state(&ctl) == APP_ST_RECORDING);
        }
#ifdef DICTATION_WIFI_ONLY
    unsigned expected_id = key_count + 1;
    app_controller_button_edge(BTN_ENTER_DOWN, 0, &ctl);
    drain(controller);
    char chord[128];
    snprintf(chord, sizeof chord,
             "{\"type\":\"key\",\"id\":%u,\"key\":\"backspace\",\"modifiers\":[\"ctrl\"]}", expected_id);
    assert(key_count == expected_id && !strcmp(sent_key, chord));
    connected = 0;
    app_controller_button_edge(BTN_ENTER_DOWN, 0, &ctl);
    drain(controller);
    connected = 1;
    assert(key_count == expected_id);
#endif
    fail_key = 1;
    app_controller_button_edge(2, BTN_SINGLE, &ctl);
    drain(controller);
    fail_key = 0;
    assert(recording && edges == 1);
    app_controller_button_edge(BTN_MIC, 0, &ctl);
    drain(controller);
    assert(!recording && edges == 2);
    for (int i = 0; i < 8; i++)
        app_controller_button_edge(1, BTN_SINGLE, &ctl);
    drain(controller);
    assert(uxQueueSpacesAvailable(ctl.output_q) >= 1);
    app_controller_ws_event(WS_EVT_FINAL, "hello", &ctl);
    drain(worker);
    drain(controller);
    assert(app_controller_state(&ctl) == APP_ST_IDLE);
#ifdef DICTATION_WIFI_ONLY
    assert(!typed);
#else
    assert(typed == 1);
#endif
}
void device_log_push_pending(void) {}
