#pragma once

#include <stdint.h>

#include "app_fsm.h"
#include "button_scan.h"

typedef enum {
    OS_WINDOWS = 0,
    OS_MACOS = 1,
    OS_LINUX = 2,
} os_type_t;

typedef struct {
    char wifi_ssid[33];
    char wifi_pass[65];
    char parakeet_base_url[128];
    app_trigger_mode_t trigger_mode;
    uint16_t max_record_s;
    char ble_device_name[32];
    os_type_t os_type;
    uint8_t buttons[BTN_COUNT - 1][BTN_GESTURES];
} app_config_t;

void app_config_set_defaults(app_config_t *c);
int app_config_parse_trigger(const char *s, app_trigger_mode_t *out);
int app_config_parse_os(const char *s, os_type_t *out);
int app_config_validate(const app_config_t *c);

/* Canonical wire name for an OS, or "linux" for an unknown value. */
const char *app_config_os_name(os_type_t os);

#ifdef ESP_PLATFORM
int app_config_load_nvs(app_config_t *c);
int app_config_save_nvs(const app_config_t *c);
#endif

const char *button_action_name(uint8_t code);
int button_action_parse(const char *name, uint8_t *out);
