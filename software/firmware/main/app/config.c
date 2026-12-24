#include "config.h"

#include "board.h"
#if defined(ESP_PLATFORM) && __has_include("local_settings.h")
#include "local_settings.h"
#else
#include "settings.example.h"
#endif

#include <string.h>
#include "hid_keycodes.h"

static const struct { const char *name; uint8_t code; } actions[] = {
    {"none", 0},
    {"up", HID_KEY_UP},
    {"down", HID_KEY_DOWN},
    {"enter", HID_KEY_ENTER},
    {"left", HID_KEY_LEFT},
    {"right", HID_KEY_RIGHT},
    {"space", HID_KEY_SPACE},
    {"tab", HID_KEY_TAB},
    {"escape", HID_KEY_ESCAPE},
    {"backspace", HID_KEY_BACKSPACE},
    {"delete", HID_KEY_DELETE},
    {"home", HID_KEY_HOME},
    {"end", HID_KEY_END},
    {"page_up", HID_KEY_PAGE_UP},
    {"page_down", HID_KEY_PAGE_DOWN},
};

const char *button_action_name(uint8_t code) {
    for (size_t i = 0; i < sizeof actions / sizeof *actions; ++i)
        if (actions[i].code == code) return actions[i].name;
    return NULL;
}

int button_action_parse(const char *name, uint8_t *out) {
    for (size_t i = 0; i < sizeof actions / sizeof *actions; ++i) {
        if (!strcmp(name, actions[i].name)) {
            *out = actions[i].code;
            return 0;
        }
    }
    return -1;
}

static int valid_buttons(const uint8_t map[][BTN_GESTURES]) {
    for (int i = 0; i < BTN_COUNT - 1; ++i)
        for (int j = 0; j < BTN_GESTURES; ++j)
            if (!button_action_name(map[i][j])) return 0;
    return 1;
}


void app_config_set_defaults(app_config_t *c) {
    if (c == NULL) {
        return;
    }
    memset(c, 0, sizeof(*c));
    strncpy(c->wifi_ssid, PRESS_SSID, sizeof c->wifi_ssid - 1);
    strncpy(c->wifi_pass, PRESS_PASSWORD, sizeof c->wifi_pass - 1);
    strncpy(c->parakeet_base_url, PRESS_SERVER,
            sizeof c->parakeet_base_url - 1);
    c->trigger_mode = APP_TRIG_PTT;
    c->max_record_s = BOARD_MAX_RECORD_S_DEFAULT;
    strncpy(c->ble_device_name, "PressScribe", sizeof c->ble_device_name - 1);
    c->os_type = OS_LINUX;
    static const uint8_t defaults[BTN_COUNT - 1][BTN_GESTURES] = {
        {HID_KEY_UP, HID_KEY_PAGE_UP, HID_KEY_HOME},
        {HID_KEY_ENTER, HID_KEY_ESCAPE, HID_KEY_SPACE},
        {HID_KEY_DOWN, HID_KEY_PAGE_DOWN, HID_KEY_END},
    };
    memcpy(c->buttons, defaults, sizeof defaults);
}

int app_config_parse_trigger(const char *s, app_trigger_mode_t *out) {
    if (s == NULL || out == NULL) {
        return -1;
    }
    if (strcmp(s, "push_to_talk") == 0 || strcmp(s, "ptt") == 0) {
        *out = APP_TRIG_PTT;
        return 0;
    }
    if (strcmp(s, "toggle") == 0) {
        *out = APP_TRIG_TOGGLE;
        return 0;
    }
    if (strcmp(s, "vad") == 0 || strcmp(s, "always_listening") == 0) {
        *out = APP_TRIG_VAD;
        return 0;
    }
    return -1;
}

int app_config_parse_os(const char *s, os_type_t *out) {
    if (s == NULL || out == NULL) {
        return -1;
    }
    if (strcmp(s, "windows") == 0) {
        *out = OS_WINDOWS;
        return 0;
    }
    if (strcmp(s, "macos") == 0 || strcmp(s, "mac") == 0) {
        *out = OS_MACOS;
        return 0;
    }
    if (strcmp(s, "linux") == 0) {
        *out = OS_LINUX;
        return 0;
    }
    return -1;
}

const char *app_config_os_name(os_type_t os) {
    switch (os) {
    case OS_WINDOWS:
        return "windows";
    case OS_MACOS:
        return "macos";
    case OS_LINUX:
        return "linux";
    }
    return "linux";
}

int app_config_validate(const app_config_t *c) {
    if (c == NULL) {
        return -1;
    }
    if (!valid_buttons(c->buttons)) return -1;
    if (strncmp(c->parakeet_base_url, "http://", 7) != 0) {
        return -1;
    }
    if (strlen(c->parakeet_base_url) < 10) {
        return -1;
    }
    if (c->max_record_s == 0 || c->max_record_s > 120) {
        return -1;
    }
    if (c->ble_device_name[0] == '\0') {
        return -1;
    }
    if (c->trigger_mode < APP_TRIG_PTT || c->trigger_mode > APP_TRIG_VAD) {
        return -1;
    }
    return 0;
}

#ifdef ESP_PLATFORM
#include "nvs.h"
#include "nvs_flash.h"

static const char *NVS_NS = "dictation";

int app_config_load_nvs(app_config_t *c) {
    if (c == NULL) {
        return -1;
    }
    app_config_set_defaults(c);
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        return 0; /* defaults */
    }
    size_t len;
    len = sizeof c->wifi_ssid;
    nvs_get_str(h, "wifi_ssid", c->wifi_ssid, &len);
    len = sizeof c->wifi_pass;
    nvs_get_str(h, "wifi_pass", c->wifi_pass, &len);
    len = sizeof c->parakeet_base_url;
    nvs_get_str(h, "parakeet_url", c->parakeet_base_url, &len);
    len = sizeof c->ble_device_name;
    nvs_get_str(h, "ble_name", c->ble_device_name, &len);
    uint8_t mode = 0;
    if (nvs_get_u8(h, "trig_mode", &mode) == ESP_OK) {
        if (mode <= (uint8_t)APP_TRIG_VAD) {
            c->trigger_mode = (app_trigger_mode_t)mode;
        }
    }
    uint16_t max_s = 0;
    if (nvs_get_u16(h, "max_rec_s", &max_s) == ESP_OK && max_s > 0) {
        c->max_record_s = max_s;
    }
    uint8_t os = 0;
    if (nvs_get_u8(h, "os_type", &os) == ESP_OK && os <= (uint8_t)OS_LINUX) {
        c->os_type = (os_type_t)os;
    }
    uint8_t saved[BTN_COUNT - 1][BTN_GESTURES];
    len = sizeof saved;
    if (nvs_get_blob(h, "buttons_v1", saved, &len) == ESP_OK &&
        len == sizeof saved && valid_buttons(saved)) {
        memcpy(c->buttons, saved, sizeof saved);
    }
    nvs_close(h);
    return 0;
}

int app_config_save_nvs(const app_config_t *c) {
    if (c == NULL || app_config_validate(c) != 0) {
        return -1;
    }
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return -1;
    }
    int ok = nvs_set_str(h, "wifi_ssid", c->wifi_ssid) == ESP_OK &&
             nvs_set_str(h, "wifi_pass", c->wifi_pass) == ESP_OK &&
             nvs_set_str(h, "parakeet_url", c->parakeet_base_url) == ESP_OK &&
             nvs_set_str(h, "ble_name", c->ble_device_name) == ESP_OK &&
             nvs_set_u8(h, "trig_mode", (uint8_t)c->trigger_mode) == ESP_OK &&
             nvs_set_u16(h, "max_rec_s", c->max_record_s) == ESP_OK &&
             nvs_set_u8(h, "os_type", (uint8_t)c->os_type) == ESP_OK &&
             nvs_set_blob(h, "buttons_v1", c->buttons, sizeof c->buttons) == ESP_OK &&
             nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok ? 0 : -1;
}
#endif
