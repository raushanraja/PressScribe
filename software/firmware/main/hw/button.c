#include "button.h"

#include "board.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const int pins[BTN_COUNT] = {BOARD_BTN_GPIO, BOARD_BTN1_GPIO,
                                    BOARD_BTN2_GPIO, BOARD_BTN3_GPIO};
static button_cb_t callback;
static button_scan_t scan;

static unsigned read_buttons(void) {
    unsigned mask = 0;
    for (int i = 0; i < BTN_COUNT; ++i)
        if (!gpio_get_level(pins[i]))
            mask |= 1u << i;
    return mask;
}

static void button_task(void *ctx) {
    for (;;) {
        button_scan_poll(&scan, read_buttons(), esp_timer_get_time() / 1000,
                         callback, ctx);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

int button_init(button_cb_t cb, void *ctx) {
    gpio_config_t io = {
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < BTN_COUNT; ++i)
        io.pin_bit_mask |= 1ULL << pins[i];
    if (!cb || gpio_config(&io) != ESP_OK)
        return -1;
    callback = cb;
    button_scan_init(&scan, read_buttons());
    return xTaskCreate(button_task, "btn", 2048, ctx, 6, NULL) == pdPASS ? 0
                                                                         : -1;
}
