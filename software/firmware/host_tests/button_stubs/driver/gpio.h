#pragma once
#include <stddef.h>
#include <stdint.h>
enum {
    ESP_OK,
    GPIO_MODE_INPUT,
    GPIO_PULLUP_ENABLE,
    GPIO_PULLDOWN_DISABLE,
    GPIO_INTR_DISABLE
};
typedef struct {
    uint64_t pin_bit_mask;
    int mode, pull_up_en, pull_down_en, intr_type;
} gpio_config_t;
int gpio_config(const gpio_config_t *io);
int gpio_get_level(int pin);
