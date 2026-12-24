#pragma once

#include <stdint.h>

#include "app_fsm.h"

typedef struct {
    uint32_t on_ms;
    uint32_t off_ms;
    uint8_t repeat; /* 0 = forever; >0 = that many on-off cycles then off */
    uint8_t r;      /* LED color while on */
    uint8_t g;
    uint8_t b;
} led_pattern_t;

led_pattern_t led_pattern_for_state(app_state_t st);

/* Return LED level 0/1 for elapsed_ms since pattern start. */
int led_pattern_level(led_pattern_t p, uint32_t elapsed_ms);
