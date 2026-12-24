#pragma once

/* Minimal host-side stub of esp_sleep.h — enough for sleep_mode.c.
 * Cause values mirror the IDF enum so bit math matches production. */

#include <stdint.h>

typedef int esp_err_t;
#define ESP_OK 0

typedef enum {
    ESP_SLEEP_WAKEUP_UNDEFINED = 0,
    ESP_SLEEP_WAKEUP_EXT1 = 2,
    ESP_SLEEP_WAKEUP_TIMER = 3,
    ESP_SLEEP_WAKEUP_GPIO = 6,
} esp_sleep_wakeup_cause_t;

typedef enum {
    ESP_EXT1_WAKEUP_ANY_LOW = 0,
    ESP_EXT1_WAKEUP_ANY_HIGH = 1,
} esp_sleep_ext1_wakeup_mode_t;

uint32_t esp_sleep_get_wakeup_causes(void);
esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t io_mask,
                                       esp_sleep_ext1_wakeup_mode_t mode);
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t time_in_us);
void esp_deep_sleep_start(void);
