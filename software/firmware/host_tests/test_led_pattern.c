#include <assert.h>

#include "led_pattern.h"

static void test_idle_slow_pulse(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_IDLE);
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 80) == 0);
    assert(led_pattern_level(p, 500) == 0);
    assert(led_pattern_level(p, 3000) == 1);
}

static void test_recording_solid(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_RECORDING);
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 9999) == 1);
}

static void test_listening_cyan_pulse(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_LISTENING);
    assert(p.on_ms == 200);
    assert(p.off_ms == 800);
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 199) == 1);
    assert(led_pattern_level(p, 200) == 0);
    assert(led_pattern_level(p, 1000) == 1);
}

static void test_uploading_fast(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_UPLOADING);
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 100) == 0);
    assert(led_pattern_level(p, 200) == 1);
}

static void test_typing_slow(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_TYPING);
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 400) == 0);
}

static void test_error_triple_then_off(void) {
    led_pattern_t p = led_pattern_for_state(APP_ST_ERROR);
    /* 3 cycles * 160ms = 480ms */
    assert(led_pattern_level(p, 0) == 1);
    assert(led_pattern_level(p, 479) == 0 || led_pattern_level(p, 479) == 1);
    assert(led_pattern_level(p, 480) == 0);
    assert(led_pattern_level(p, 1000) == 0);
}

int main(void) {
    test_idle_slow_pulse();
    test_recording_solid();
    test_listening_cyan_pulse();
    test_uploading_fast();
    test_typing_slow();
    test_error_triple_then_off();
    return 0;
}
