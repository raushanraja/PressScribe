#include "sleep_mode.h"

#include "device_log.h"

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SLEEP_TIMEOUT_US (5LL * 60 * 1000000)

static const char *TAG = "sleep_mode";
static int64_t s_last_activity_us;

void sleep_mode_init(void) {
    s_last_activity_us = esp_timer_get_time();
}

void sleep_mode_activity(void) {
    s_last_activity_us = esp_timer_get_time();
}

void sleep_mode_check(void) {
    if ((esp_timer_get_time() - s_last_activity_us) < SLEEP_TIMEOUT_US) {
        return;
    }
    /* No wakeup source is armed: the S3 pin-wakeup paths proved unreliable
     * on this hardware (the GPIO-wakeup API is light-sleep-only on
     * ESP32/S2/S3; EXT1 stayed deaf despite clean arming), so the device
     * wakes by RESET or power-cycle (full reboot). Sleeping unarmed also
     * means a held button can never turn the idle timeout into a reboot
     * loop — no hold tracking needed. */
    ESP_LOGI(TAG, "idle timeout — entering deep sleep (wake with RESET)");
    device_log_event("SLEEP_ENTER", "wake=reset");
    device_log_flush();
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_deep_sleep_start();
}
