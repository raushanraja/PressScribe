#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "config_cmd.h"

static void expect_ok(const char *json, uint32_t want_changed) {
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(json, &cur, &merged, &changed, &r) == 0);
    assert(changed == want_changed);
}

static void expect_reject(const char *json, const char *needle) {
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(json, &cur, &merged, &changed, &r) == -1);
    if (needle != NULL) {
        assert(strstr(r.detail, needle) != NULL);
    }
}

static const char *FULL = "{"
    "\"type\":\"config_set\","
    "\"config\":{"
    "\"wifi_ssid\":\"MyNet\","
    "\"wifi_pass\":\"secret\","
    "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
    "\"trigger_mode\":\"vad\","
    "\"max_record_s\":90,"
    "\"ble_device_name\":\"KB2\","
    "\"os_type\":\"macos\""
    "}}";

static void test_full_apply(void) {
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(FULL, &cur, &merged, &changed, &r) == 0);
    assert(strcmp(merged.wifi_ssid, "MyNet") == 0);
    assert(strcmp(merged.wifi_pass, "secret") == 0);
    assert(strcmp(merged.parakeet_base_url, "http://192.0.2.5:8790") == 0);
    assert(merged.trigger_mode == APP_TRIG_VAD);
    assert(merged.max_record_s == 90);
    assert(strcmp(merged.ble_device_name, "KB2") == 0);
    assert(merged.os_type == OS_MACOS);
    assert(changed == (CFG_F_WIFI_SSID | CFG_F_WIFI_PASS | CFG_F_BASE_URL |
                       CFG_F_TRIGGER | CFG_F_MAX_REC | CFG_F_BLE_NAME |
                       CFG_F_OS_TYPE));
    assert(app_config_validate(&merged) == 0);
}

static void test_partial_apply(void) {
    /* Full payload merged over a different current config. */
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    cur.wifi_ssid[0] = '\0';
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(FULL, &cur, &merged, &changed, &r) == 0);
    assert(strcmp(merged.wifi_ssid, "MyNet") == 0);
    assert(changed == (CFG_F_WIFI_SSID | CFG_F_WIFI_PASS | CFG_F_BASE_URL |
                       CFG_F_TRIGGER | CFG_F_MAX_REC | CFG_F_BLE_NAME |
                       CFG_F_OS_TYPE));
}

static void test_no_change(void) {
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(FULL, &cur, &merged, &changed, &r) == 0);
    assert(strcmp(merged.wifi_ssid, "MyNet") == 0);
    assert(changed != 0);
    assert(config_cmd_apply(FULL, &merged, &merged, &changed, &r) == 0);
    assert(changed == 0);
}

static void test_single_field_update(void) {
    const char *json = "{"
        "\"type\":\"config_set\","
        "\"config\":{\"trigger_mode\":\"toggle\"}"
        "}";
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(json, &cur, &merged, &changed, &r) == 0);
    assert(merged.trigger_mode == APP_TRIG_TOGGLE);
    assert(strcmp(merged.wifi_ssid, cur.wifi_ssid) == 0);
    assert(strcmp(merged.wifi_pass, cur.wifi_pass) == 0);
    assert(strcmp(merged.parakeet_base_url, cur.parakeet_base_url) == 0);
    assert(merged.max_record_s == cur.max_record_s);
    assert(strcmp(merged.ble_device_name, cur.ble_device_name) == 0);
    assert(merged.os_type == cur.os_type);
    assert(changed == CFG_F_TRIGGER);
}

static void test_subset_update(void) {
    const char *json = "{"
        "\"type\":\"config_set\","
        "\"config\":{"
        "\"wifi_ssid\":\"MyNet\","
        "\"max_record_s\":45,"
        "\"os_type\":\"windows\""
        "}}";
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(json, &cur, &merged, &changed, &r) == 0);
    assert(strcmp(merged.wifi_ssid, "MyNet") == 0);
    assert(merged.max_record_s == 45);
    assert(merged.os_type == OS_WINDOWS);
    assert(strcmp(merged.wifi_pass, cur.wifi_pass) == 0);
    assert(strcmp(merged.parakeet_base_url, cur.parakeet_base_url) == 0);
    assert(merged.trigger_mode == cur.trigger_mode);
    assert(strcmp(merged.ble_device_name, cur.ble_device_name) == 0);
    assert(changed == (CFG_F_WIFI_SSID | CFG_F_MAX_REC | CFG_F_OS_TYPE));
}

static void test_empty_config_is_noop(void) {
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply("{\"type\":\"config_set\",\"config\":{}}", &cur,
                            &merged, &changed, &r) == 0);
    assert(memcmp(&merged, &cur, sizeof merged) == 0);
    assert(changed == 0);
}

static void test_unknown_key(void) {
    expect_reject("{"
                  "\"type\":\"config_set\","
                  "\"config\":{"
                  "\"wifi_ssid\":\"MyNet\","
                  "\"wifi_pass\":\"x\","
                  "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
                  "\"trigger_mode\":\"vad\","
                  "\"max_record_s\":90,"
                  "\"ble_device_name\":\"KB2\","
                  "\"os_type\":\"linux\","
                  "\"bogus\":1"
                  "}}",
                  "unknown key: bogus");
}

static void test_unknown_key_injection(void) {
    expect_reject("{"
                  "\"type\":\"config_set\","
                  "\"config\":{"
                  "\"wifi_ssid\":\"MyNet\","
                  "\"wifi_pass\":\"x\","
                  "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
                  "\"trigger_mode\":\"vad\","
                  "\"max_record_s\":90,"
                  "\"ble_device_name\":\"KB2\","
                  "\"os_type\":\"linux\","
                  "\"bad\\\"key\":1"
                  "}}",
                  "unknown key: bad_key");
}

static void test_unknown_key_in_partial_payload(void) {
    expect_reject("{\"type\":\"config_set\",\"config\":{\"bogus\":1}}",
                  "unknown key: bogus");
}

static void test_bad_values(void) {
    const char *base = "{"
        "\"type\":\"config_set\","
        "\"config\":{"
        "\"wifi_ssid\":\"MyNet\","
        "\"wifi_pass\":\"x\","
        "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
        "\"trigger_mode\":\"vad\","
        "\"max_record_s\":90,"
        "\"ble_device_name\":\"KB2\","
        "\"os_type\":\"linux\","
        "\"%s\":%s"
        "}}";
    char json[512];
    snprintf(json, sizeof json, base, "trigger_mode", "\"bogus\"");
    expect_reject(json, "invalid trigger_mode");
    snprintf(json, sizeof json, base, "trigger_mode", "5");
    expect_reject(json, "invalid trigger_mode");
    snprintf(json, sizeof json, base, "os_type", "\"plan9\"");
    expect_reject(json, "invalid os_type");
    snprintf(json, sizeof json, base, "max_record_s", "\"90\"");
    expect_reject(json, "invalid max_record_s");
    snprintf(json, sizeof json, base, "max_record_s", "0");
    expect_reject(json, "invalid max_record_s");
    snprintf(json, sizeof json, base, "max_record_s", "121");
    expect_reject(json, "invalid max_record_s");
    snprintf(json, sizeof json, base, "max_record_s", "1.5");
    expect_reject(json, "invalid max_record_s");
    snprintf(json, sizeof json, base, "wifi_ssid", "\"\"");
    expect_reject(json, "invalid wifi_ssid");
    snprintf(json, sizeof json, base, "ble_device_name", "\"\"");
    expect_reject(json, "invalid ble_device_name");
    snprintf(json, sizeof json, base, "parakeet_base_url", "\"192.0.2.5:8790\"");
    expect_reject(json, "invalid config");
    snprintf(json, sizeof json, base, "wifi_pass", "\"x\"");
    expect_ok(json, CFG_F_WIFI_SSID | CFG_F_WIFI_PASS | CFG_F_BASE_URL |
                        CFG_F_TRIGGER | CFG_F_MAX_REC | CFG_F_BLE_NAME);
}

static void test_bad_frame(void) {
    expect_reject(NULL, "bad frame");
    expect_reject("not json", "bad json");
    expect_reject("[]", "bad frame");
    expect_reject("{\"type\":\"config_set\"}", "missing field: config");
    expect_reject("{\"type\":\"config_set\",\"config\":[1,2]}",
                  "config must be an object");
}

static void test_empty_wifi_pass_allowed(void) {
    const char *json = "{"
        "\"type\":\"config_set\","
        "\"config\":{"
        "\"wifi_ssid\":\"OpenNet\","
        "\"wifi_pass\":\"\","
        "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
        "\"trigger_mode\":\"ptt\","
        "\"max_record_s\":60,"
        "\"ble_device_name\":\"KB2\","
        "\"os_type\":\"linux\""
        "}}";
    expect_ok(json, CFG_F_WIFI_SSID | CFG_F_BASE_URL |
                        CFG_F_BLE_NAME);
}

static void test_ack_shape(void) {
    char buf[CONFIG_CMD_ACK_MAX];
    int n = config_cmd_build_ack(buf, sizeof buf, 1, NULL);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"config_ack\",\"ok\":true}") == 0);
    n = config_cmd_build_ack(buf, sizeof buf, 0, "nvs write failed");
    assert(n > 0);
    assert(strcmp(buf,
                  "{\"type\":\"config_ack\",\"ok\":false,\"detail\":\"nvs write failed\"}") == 0);
    assert(config_cmd_build_ack(NULL, 0, 1, NULL) == -1);
}

static void test_aliases(void) {
    const char *json = "{"
        "\"type\":\"config_set\","
        "\"config\":{"
        "\"wifi_ssid\":\"MyNet\","
        "\"wifi_pass\":\"x\","
        "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
        "\"trigger_mode\":\"always_listening\","
        "\"max_record_s\":90,"
        "\"ble_device_name\":\"KB2\","
        "\"os_type\":\"mac\""
        "}}";
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(json, &cur, &merged, &changed, &r) == 0);
    assert(merged.trigger_mode == APP_TRIG_VAD);
    assert(merged.os_type == OS_MACOS);
}

static void test_report_exact(void) {
    app_config_t cfg;
    app_config_set_defaults(&cfg);
    char buf[CONFIG_CMD_REPORT_MAX];
    int n = config_cmd_build_report(&cfg, buf, sizeof buf);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"config_report\",\"config\":{"
                       "\"parakeet_base_url\":\"http://receiver.example:8790\","
                       "\"trigger_mode\":\"ptt\","
                       "\"max_record_s\":60,"
                       "\"ble_device_name\":\"PressScribe\","
                       "\"os_type\":\"linux\""
                       ",\"buttons\":{\"10\":{\"single\":\"up\",\"double\":\"page_up\",\"long\":\"home\"},\"11\":{\"single\":\"enter\",\"double\":\"escape\",\"long\":\"space\"},\"9\":{\"single\":\"down\",\"double\":\"page_down\",\"long\":\"end\"}}}}") == 0);
    assert((size_t)n == strlen(buf));
}

static void test_report_after_apply_round_trips(void) {
    /* FULL applied over defaults, then reported back: every field in wire
     * format (canonical enum names, max_record_s as a number). */
    app_config_t cur, merged;
    app_config_set_defaults(&cur);
    uint32_t changed = 0;
    config_cmd_result_t r;
    assert(config_cmd_apply(FULL, &cur, &merged, &changed, &r) == 0);
    char buf[CONFIG_CMD_REPORT_MAX];
    int n = config_cmd_build_report(&merged, buf, sizeof buf);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"config_report\",\"config\":{"
                       "\"parakeet_base_url\":\"http://192.0.2.5:8790\","
                       "\"trigger_mode\":\"vad\","
                       "\"max_record_s\":90,"
                       "\"ble_device_name\":\"KB2\","
                       "\"os_type\":\"macos\""
                       ",\"buttons\":{\"10\":{\"single\":\"up\",\"double\":\"page_up\",\"long\":\"home\"},\"11\":{\"single\":\"enter\",\"double\":\"escape\",\"long\":\"space\"},\"9\":{\"single\":\"down\",\"double\":\"page_down\",\"long\":\"end\"}}}}") == 0);
}

static void test_report_escapes_strings(void) {
    app_config_t cfg;
    app_config_set_defaults(&cfg);
    strncpy(cfg.wifi_ssid, "a\"b\\c", sizeof cfg.wifi_ssid - 1);
    strncpy(cfg.ble_device_name, "line\nbreak", sizeof cfg.ble_device_name - 1);
    char buf[CONFIG_CMD_REPORT_MAX];
    int n = config_cmd_build_report(&cfg, buf, sizeof buf);
    assert(n > 0);
    assert(!strstr(buf, "wifi_ssid") && !strstr(buf, "wifi_pass"));
    const char *name = strstr(buf, "\"ble_device_name\":\"line\\nbreak\"");
    assert(name != NULL);
}

static void test_report_buffer_too_small(void) {
    app_config_t cfg;
    app_config_set_defaults(&cfg);
    char small[64];
    assert(config_cmd_build_report(&cfg, small, sizeof small) == -1);
    assert(config_cmd_build_report(NULL, small, sizeof small) == -1);
    assert(config_cmd_build_report(&cfg, NULL, 0) == -1);
}

int main(void) {
    test_full_apply();
    test_partial_apply();
    test_no_change();
    test_single_field_update();
    test_subset_update();
    test_empty_config_is_noop();
    test_unknown_key();
    test_unknown_key_injection();
    test_unknown_key_in_partial_payload();
    test_bad_values();
    test_bad_frame();
    test_empty_wifi_pass_allowed();
    test_ack_shape();
    test_aliases();
    test_report_exact();
    test_report_after_apply_round_trips();
    test_report_escapes_strings();
    test_report_buffer_too_small();
    return 0;
}
