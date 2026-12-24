#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "device_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sleep_mode.h"

#define FIVE_MIN_US (5LL * 60 * 1000000)

/* Fake clock + call recorder, fed by the stubs below. Sleep arms no wakeup
 * source (reset/power-cycle to wake), so the only observable effects are
 * the SLEEP_ENTER entry, the flush, and the deep-sleep call. */
static int64_t s_now_us;
static int s_deep_sleep_count;
static int s_flush_count;
static char s_logged_event[32];
static char s_logged_detail[64];

int64_t esp_timer_get_time(void) { return s_now_us; }

void device_log_event(const char *event, const char *fmt, ...) {
    (void)fmt;
    strncpy(s_logged_event, event, sizeof s_logged_event - 1);
    s_logged_event[sizeof s_logged_event - 1] = '\0';
    s_logged_detail[0] = '\0';
    if (fmt != NULL) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(s_logged_detail, sizeof s_logged_detail, fmt, ap);
        va_end(ap);
    }
}

void esp_deep_sleep_start(void) { ++s_deep_sleep_count; }

void device_log_flush(void) { ++s_flush_count; }

void vTaskDelay(TickType_t ticks) { (void)ticks; }

static void reset(void) {
    s_now_us = 0;
    s_deep_sleep_count = 0;
    s_flush_count = 0;
    s_logged_event[0] = '\0';
    s_logged_detail[0] = '\0';
}

static void test_no_sleep_before_timeout(void) {
    reset();
    sleep_mode_init();
    s_now_us = FIVE_MIN_US - 1;
    sleep_mode_check();
    assert(s_deep_sleep_count == 0);
    assert(s_logged_event[0] == '\0');
}

static void test_sleeps_at_exact_timeout(void) {
    reset();
    sleep_mode_init();
    s_now_us = FIVE_MIN_US;
    sleep_mode_check();
    assert(s_deep_sleep_count == 1);
    assert(strcmp(s_logged_event, "SLEEP_ENTER") == 0);
    assert(strcmp(s_logged_detail, "wake=reset") == 0);
    assert(s_flush_count == 1);
}

static void test_activity_resets_timeout(void) {
    reset();
    sleep_mode_init();
    s_now_us = FIVE_MIN_US - 1;
    sleep_mode_activity();
    s_now_us = FIVE_MIN_US - 1;
    sleep_mode_check();
    assert(s_deep_sleep_count == 0);
    s_now_us += FIVE_MIN_US;
    sleep_mode_check();
    assert(s_deep_sleep_count == 1);
    assert(strcmp(s_logged_event, "SLEEP_ENTER") == 0);
}

static void test_check_is_idempotent_before_timeout(void) {
    reset();
    sleep_mode_init();
    for (int i = 0; i < 4; ++i) {
        s_now_us += 60LL * 1000000;
        sleep_mode_check();
    }
    assert(s_deep_sleep_count == 0);
    assert(s_logged_event[0] == '\0');
}

int main(void) {
    test_no_sleep_before_timeout();
    test_sleeps_at_exact_timeout();
    test_activity_resets_timeout();
    test_check_is_idempotent_before_timeout();
    return 0;
}
