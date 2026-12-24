#include "config_cmd.h"

#include "app_fsm.h"
#include "board.h"
#include "json_escape.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"

static void reject(config_cmd_result_t *r, const char *fmt, ...) {
    if (r == NULL) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->detail, sizeof r->detail, fmt, ap);
    va_end(ap);
}

static void sanitize(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < cap) {
        char ch = src[i];
        dst[i] = (ch == '"' || ch == '\\') ? '_' : ch;
        ++i;
    }
    dst[i] = '\0';
}

static int take_string(const cJSON *item, char *dst, size_t cap,
                       const char *name, int allow_empty,
                       config_cmd_result_t *r) {
    if (!cJSON_IsString(item)) {
        reject(r, "invalid %s: expected string", name);
        return -1;
    }
    size_t len = strlen(item->valuestring);
    if (len >= cap) {
        reject(r, "invalid %s: too long", name);
        return -1;
    }
    if (!allow_empty && len == 0) {
        reject(r, "invalid %s: empty", name);
        return -1;
    }
    strncpy(dst, item->valuestring, cap);
    return 0;
}

static int take_trigger(const cJSON *item, app_trigger_mode_t *out,
                        config_cmd_result_t *r) {
    if (!cJSON_IsString(item)) {
        reject(r, "invalid trigger_mode: expected string");
        return -1;
    }
    if (app_config_parse_trigger(item->valuestring, out) != 0) {
        char v[48];
        sanitize(v, sizeof v, item->valuestring);
        reject(r, "invalid trigger_mode: %s", v);
        return -1;
    }
    return 0;
}

/* Keep the saved logical row order independent of physical pin numbers. */
#define PIN_STRING_IMPL(pin) #pin
#define PIN_STRING(pin) PIN_STRING_IMPL(pin)
static const char *const pins[] = {
    PIN_STRING(BOARD_BTN1_GPIO),
    PIN_STRING(BOARD_BTN2_GPIO),
    PIN_STRING(BOARD_BTN3_GPIO),
};
static const char *const gestures[] = {"single", "double", "long"};

static int take_buttons(const cJSON *obj, app_config_t *cfg) {
    if (!cJSON_IsObject(obj)) return -1;
    const cJSON *pin, *gesture;
    cJSON_ArrayForEach(pin, obj) {
        int i = 0;
        while (i < BTN_COUNT - 1 && strcmp(pin->string, pins[i])) ++i;
        if (i == BTN_COUNT - 1 || !cJSON_IsObject(pin)) return -1;
        cJSON_ArrayForEach(gesture, pin) {
            int j = 0;
            while (j < BTN_GESTURES && strcmp(gesture->string, gestures[j])) ++j;
            if (j == BTN_GESTURES || !cJSON_IsString(gesture) ||
                button_action_parse(gesture->valuestring, &cfg->buttons[i][j]))
                return -1;
        }
    }
    return 0;
}

static int take_os(const cJSON *item, os_type_t *out,
                   config_cmd_result_t *r) {
    if (!cJSON_IsString(item)) {
        reject(r, "invalid os_type: expected string");
        return -1;
    }
    if (app_config_parse_os(item->valuestring, out) != 0) {
        char v[48];
        sanitize(v, sizeof v, item->valuestring);
        reject(r, "invalid os_type: %s", v);
        return -1;
    }
    return 0;
}

static int take_max_rec(const cJSON *item, uint16_t *out,
                        config_cmd_result_t *r) {
    if (!cJSON_IsNumber(item)) {
        reject(r, "invalid max_record_s: expected number");
        return -1;
    }
    double v = item->valuedouble;
    if (v < 1.0 || v > 120.0 || (double)(int)v != v) {
        reject(r, "invalid max_record_s: %g", v);
        return -1;
    }
    *out = (uint16_t)v;
    return 0;
}

int config_cmd_apply(const char *json, const app_config_t *current,
                     app_config_t *cfg, uint32_t *changed,
                     config_cmd_result_t *result) {
    if (result != NULL) {
        result->detail[0] = '\0';
    }
    if (json == NULL || current == NULL || cfg == NULL || changed == NULL) {
        reject(result, "bad frame");
        return -1;
    }
    cJSON *root = cJSON_Parse(json);
    if (root == NULL) {
        reject(result, "bad json");
        return -1;
    }
    if (!cJSON_IsObject(root)) {
        reject(result, "bad frame");
        cJSON_Delete(root);
        return -1;
    }
    const cJSON *conf = cJSON_GetObjectItemCaseSensitive(root, "config");
    if (conf == NULL) {
        reject(result, "missing field: config");
        goto fail;
    }
    if (!cJSON_IsObject(conf)) {
        reject(result, "config must be an object");
        goto fail;
    }
    /* Merge semantics: start from the current config; only the provided
     * keys are validated and overwrite their field; missing keys keep the
     * current value. An empty config object is a valid no-op. */
    app_config_t merged = *current;
    for (const cJSON *it = conf->child; it != NULL; it = it->next) {
        const char *name = it->string != NULL ? it->string : "";
        int rc = -1;
        if (strcmp(name, "wifi_ssid") == 0) {
            rc = take_string(it, merged.wifi_ssid, sizeof merged.wifi_ssid,
                             name, 0, result);
        } else if (strcmp(name, "wifi_pass") == 0) {
            rc = take_string(it, merged.wifi_pass, sizeof merged.wifi_pass,
                             name, 1, result);
        } else if (strcmp(name, "parakeet_base_url") == 0) {
            rc = take_string(it, merged.parakeet_base_url,
                             sizeof merged.parakeet_base_url, name, 0,
                             result);
        } else if (strcmp(name, "trigger_mode") == 0) {
            rc = take_trigger(it, &merged.trigger_mode, result);
        } else if (strcmp(name, "max_record_s") == 0) {
            rc = take_max_rec(it, &merged.max_record_s, result);
        } else if (strcmp(name, "ble_device_name") == 0) {
            rc = take_string(it, merged.ble_device_name,
                             sizeof merged.ble_device_name, name, 0,
                             result);
        } else if (strcmp(name, "buttons") == 0) {
            rc = take_buttons(it, &merged);
            if (rc) reject(result, "invalid buttons: check GPIO, gesture and action");
        } else if (strcmp(name, "os_type") == 0) {
            rc = take_os(it, &merged.os_type, result);
        } else {
            char key[64];
            sanitize(key, sizeof key, name);
            reject(result, "unknown key: %s", key);
            rc = -1;
        }
        if (rc != 0) {
            goto fail;
        }
    }
    if (app_config_validate(&merged) != 0) {
        reject(result, "invalid config");
        goto fail;
    }
    *changed = 0;
    if (strcmp(merged.wifi_ssid, current->wifi_ssid) != 0) {
        *changed |= CFG_F_WIFI_SSID;
    }
    if (strcmp(merged.wifi_pass, current->wifi_pass) != 0) {
        *changed |= CFG_F_WIFI_PASS;
    }
    if (strcmp(merged.parakeet_base_url, current->parakeet_base_url) != 0) {
        *changed |= CFG_F_BASE_URL;
    }
    if (merged.trigger_mode != current->trigger_mode) {
        *changed |= CFG_F_TRIGGER;
    }
    if (merged.max_record_s != current->max_record_s) {
        *changed |= CFG_F_MAX_REC;
    }
    if (strcmp(merged.ble_device_name, current->ble_device_name) != 0) {
        *changed |= CFG_F_BLE_NAME;
    }
    if (merged.os_type != current->os_type) {
        *changed |= CFG_F_OS_TYPE;
    }
    if (memcmp(merged.buttons, current->buttons, sizeof merged.buttons))
        *changed |= CFG_F_BUTTONS;
    *cfg = merged;
    cJSON_Delete(root);
    return 0;
fail:
    cJSON_Delete(root);
    return -1;
}

int config_cmd_build_ack(char *buf, size_t size, int ok, const char *detail) {
    if (buf == NULL || size == 0) {
        return -1;
    }
    if (ok) {
        return snprintf(buf, size, "{\"type\":\"config_ack\",\"ok\":true}");
    }
    return snprintf(buf, size,
                    "{\"type\":\"config_ack\",\"ok\":false,\"detail\":\"%s\"}",
                    detail != NULL ? detail : "");
}

/* Renders "field1,field2,..." for the changed CFG_F_* flags (device-log
 * detail). Returns the number of bytes written excluding the NUL. */
int config_cmd_changed_fields(uint32_t changed, char *buf, size_t size) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    buf[0] = '\0';
    size_t n = 0;
    static const struct {
        uint32_t bit;
        const char *name;
    } fields[] = {
        {CFG_F_WIFI_SSID, "wifi_ssid"},
        {CFG_F_WIFI_PASS, "wifi_pass"},
        {CFG_F_BASE_URL, "parakeet_base_url"},
        {CFG_F_TRIGGER, "trigger_mode"},
        {CFG_F_MAX_REC, "max_record_s"},
        {CFG_F_BLE_NAME, "ble_device_name"},
        {CFG_F_OS_TYPE, "os_type"},
        {CFG_F_BUTTONS, "buttons"},
    };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        if (!(changed & fields[i].bit)) {
            continue;
        }
        const char *name = fields[i].name;
        size_t name_len = strlen(name);
        if (n + name_len + 1 >= size) {
            break;
        }
        if (n > 0) {
            buf[n++] = ',';
        }
        memcpy(buf + n, name, name_len);
        n += name_len;
    }
    buf[n] = '\0';
    return (int)n;
}

int config_cmd_build_report(const app_config_t *cfg, char *buf, size_t size) {
    if (cfg == NULL || buf == NULL || size == 0) {
        return -1;
    }
    char *out = buf;
    char *end = buf + size;

#define PUT(s)                                                             \
    do {                                                                   \
        size_t n_ = strlen(s);                                             \
        if (out + n_ >= end) {                                             \
            return -1;                                                     \
        }                                                                  \
        memcpy(out, (s), n_);                                              \
        out += n_;                                                         \
    } while (0)

    PUT("{\"type\":\"config_report\",\"config\":{");
    PUT("\"parakeet_base_url\":\"");
    if (json_escape_into(cfg->parakeet_base_url, &out, end) != 0) {
        return -1;
    }
    PUT("\",\"trigger_mode\":\"");
    PUT(app_trigger_mode_name(cfg->trigger_mode));
    PUT("\",\"max_record_s\":");
    {
        char n[8];
        int len = snprintf(n, sizeof n, "%u", (unsigned)cfg->max_record_s);
        if (len <= 0 || out + (size_t)len >= end) {
            return -1;
        }
        memcpy(out, n, (size_t)len);
        out += (size_t)len;
    }
    PUT(",\"ble_device_name\":\"");
    if (json_escape_into(cfg->ble_device_name, &out, end) != 0) {
        return -1;
    }
    PUT("\",\"os_type\":\"");
    PUT(app_config_os_name(cfg->os_type));
    PUT("\",\"buttons\":{");
    for (int i = 0; i < BTN_COUNT - 1; ++i) {
        if (i) PUT(",");
        PUT("\""); PUT(pins[i]); PUT("\":{");
        for (int j = 0; j < BTN_GESTURES; ++j) {
            const char *action = button_action_name(cfg->buttons[i][j]);
            if (!action) return -1;
            if (j) PUT(",");
            PUT("\""); PUT(gestures[j]); PUT("\":\""); PUT(action); PUT("\"");
        }
        PUT("}");
    }
    PUT("}}}");
    *out = '\0';
    return (int)(out - buf);
#undef PUT
}
