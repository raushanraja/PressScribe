#pragma once

#include <stdint.h>

#include "app_fsm.h"

int led_hw_init(void);
void led_hw_set_state(app_state_t st);
void led_hw_set_rgb(uint8_t r, uint8_t g, uint8_t b);
