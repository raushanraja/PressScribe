#pragma once

/* Minimal host-side stub of driver/rtc_io.h — enough for sleep_mode.c. */

#include <stdint.h>

#include "driver/gpio.h"

typedef int esp_err_t;
#define ESP_OK 0

typedef enum {
    RTC_GPIO_MODE_DISABLED = 0,
    RTC_GPIO_MODE_INPUT_ONLY,
    RTC_GPIO_MODE_OUTPUT_ONLY,
    RTC_GPIO_MODE_INPUT_OUTPUT,
    RTC_GPIO_MODE_OUTPUT_OD,
    RTC_GPIO_MODE_INPUT_OUTPUT_OD,
} rtc_gpio_mode_t;

esp_err_t rtc_gpio_init(gpio_num_t gpio_num);
esp_err_t rtc_gpio_set_direction(gpio_num_t gpio_num, rtc_gpio_mode_t mode);
esp_err_t rtc_gpio_pullup_en(gpio_num_t gpio_num);
uint32_t rtc_gpio_get_level(gpio_num_t gpio_num);
