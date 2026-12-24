#pragma once

/* Minimal host-side stub of esp_timer.h — clock is faked by the test. */

#include <stdint.h>

int64_t esp_timer_get_time(void);
