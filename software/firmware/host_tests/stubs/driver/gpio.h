#pragma once

/* Minimal host-side stub of driver/gpio.h — enough for sleep_mode.c. */

typedef int gpio_num_t;

typedef enum {
    GPIO_INTR_DISABLE = 0,
    GPIO_INTR_POSEDGE = 1,
    GPIO_INTR_NEGEDGE = 2,
    GPIO_INTR_ANYEDGE = 3,
    GPIO_INTR_LOW_LEVEL = 4,
    GPIO_INTR_HIGH_LEVEL = 5,
} gpio_int_type_t;

int gpio_wakeup_enable(gpio_num_t gpio_num, gpio_int_type_t intr_type);
int gpio_get_level(gpio_num_t gpio_num);
