#include "triple_press.h"

#include "device_log.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TP_COUNT 3
#define TP_WINDOW_US 1500000

static int s_count;
static int64_t s_first_us;

void triple_press_feed(int down) {
    if (down) {
        return;
    }
    int64_t now = esp_timer_get_time();
    if (s_count == 0 || (now - s_first_us) > TP_WINDOW_US) {
        s_count = 0;
        s_first_us = now;
    }
    if (++s_count >= TP_COUNT) {
        device_log_event("RESTART", "triple_press");
        ESP_LOGW("triple_press", "3 quick presses — restarting");
        vTaskDelay(pdMS_TO_TICKS(50));
        esp_restart();
    }
}
