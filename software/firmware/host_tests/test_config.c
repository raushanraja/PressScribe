#include <assert.h>
#include <string.h>

#include "config.h"

static void test_defaults(void) {
    app_config_t c;
    app_config_set_defaults(&c);
    assert(c.trigger_mode == APP_TRIG_PTT);
    assert(c.max_record_s == 60);
    assert(strcmp(c.ble_device_name, "PressScribe") == 0);
    assert(strncmp(c.parakeet_base_url, "http://", 7) == 0);
    assert(app_config_validate(&c) == 0);
}

static void test_parse_trigger(void) {
    app_trigger_mode_t m;
    assert(app_config_parse_trigger("push_to_talk", &m) == 0);
    assert(m == APP_TRIG_PTT);
    assert(app_config_parse_trigger("toggle", &m) == 0);
    assert(m == APP_TRIG_TOGGLE);
    assert(app_config_parse_trigger("vad", &m) == 0);
    assert(m == APP_TRIG_VAD);
    assert(app_config_parse_trigger("always_listening", &m) == 0);
    assert(m == APP_TRIG_VAD);
    assert(app_config_parse_trigger("nope", &m) == -1);
}

static void test_parse_os(void) {
    os_type_t os;
    assert(app_config_parse_os("windows", &os) == 0);
    assert(os == OS_WINDOWS);
    assert(app_config_parse_os("macos", &os) == 0);
    assert(os == OS_MACOS);
    assert(app_config_parse_os("mac", &os) == 0);
    assert(os == OS_MACOS);
    assert(app_config_parse_os("linux", &os) == 0);
    assert(os == OS_LINUX);
    assert(app_config_parse_os("plan9", &os) == -1);
}

static void test_validate_trigger_mode(void) {
    app_config_t c;
    app_config_set_defaults(&c);
    c.trigger_mode = (app_trigger_mode_t)99;
    assert(app_config_validate(&c) == -1);
}

static void test_trigger_names(void) {
    assert(strcmp(app_trigger_mode_name(APP_TRIG_PTT), "ptt") == 0);
    assert(strcmp(app_trigger_mode_name(APP_TRIG_TOGGLE), "toggle") == 0);
    assert(strcmp(app_trigger_mode_name(APP_TRIG_VAD), "vad") == 0);
    assert(strcmp(app_trigger_mode_name((app_trigger_mode_t)99), "unknown") == 0);
}

static void test_validate_url(void) {
    app_config_t c;
    app_config_set_defaults(&c);
    strcpy(c.parakeet_base_url, "https://x");
    assert(app_config_validate(&c) == -1);
    strcpy(c.parakeet_base_url, "http://");
    assert(app_config_validate(&c) == -1);
    strcpy(c.parakeet_base_url, "http://192.0.2.1:8790");
    assert(app_config_validate(&c) == 0);
}

int main(void) {
    test_defaults();
    test_parse_trigger();
    test_parse_os();
    test_validate_url();
    test_validate_trigger_mode();
    test_trigger_names();
    return 0;
}
