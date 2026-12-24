#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"

/* Bitmask of app_config_t fields, used for change detection between the
 * device's current config and a config_set payload. */
#define CFG_F_WIFI_SSID (1u << 0)
#define CFG_F_WIFI_PASS (1u << 1)
#define CFG_F_BASE_URL (1u << 2)
#define CFG_F_TRIGGER (1u << 3)
#define CFG_F_MAX_REC (1u << 4)
#define CFG_F_BLE_NAME (1u << 5)
#define CFG_F_BUTTONS (1u << 7)
#define CFG_F_OS_TYPE (1u << 6)

#define CONFIG_CMD_ACK_MAX 192
#define CONFIG_CMD_REPORT_MAX 1024
#define CONFIG_CMD_DETAIL_MAX 128

typedef struct {
    char detail[CONFIG_CMD_DETAIL_MAX];
} config_cmd_result_t;

/* Parses a {"type":"config_set","config":{...}} payload and validates it.
 * Any subset of the app_config_t fields may be present: trigger_mode and
 * os_type as strings, max_record_s as a number, buttons as a GPIO-to-gesture
 * map, the rest as strings.
 * Provided keys are merged into the caller's current config (missing keys
 * keep their current value; an empty config object is a no-op). Unknown
 * keys and invalid values are rejected, and nothing is changed. On success
 * *cfg is overwritten with the merged config and *changed is set to the
 * bitmask of fields that differ from the caller's previous config.
 * Returns 0 on success, -1 on rejection (result.detail describes the error). */
int config_cmd_apply(const char *json, const app_config_t *current,
                     app_config_t *cfg, uint32_t *changed,
                     config_cmd_result_t *result);

/* Renders the acknowledgement frame:
 * {"type":"config_ack","ok":true} or
 * {"type":"config_ack","ok":false,"detail":"..."}
 * Returns the number of bytes written (excluding NUL). */
int config_cmd_build_ack(char *buf, size_t size, int ok, const char *detail);

/* Renders "field1,field2,..." for the changed CFG_F_* bits (device-log
 * detail). Returns the number of bytes written (excluding NUL). */
int config_cmd_changed_fields(uint32_t changed, char *buf, size_t size);

/* Config reports omit both Wi-Fi fields. */
int config_cmd_build_report(const app_config_t *cfg, char *buf, size_t size);
