#include "led_pattern.h"

#define LED_BRIGHT 24

led_pattern_t led_pattern_for_state(app_state_t st) {
    led_pattern_t p = {0, 1000, 0, 0, 0, 0};
    switch (st) {
    case APP_ST_IDLE:
        p.on_ms = 80;
        p.off_ms = 2920;
        p.b = LED_BRIGHT / 2;
        break;
    case APP_ST_LISTENING:
        p.on_ms = 200;
        p.off_ms = 800;
        p.g = LED_BRIGHT / 4;
        p.b = LED_BRIGHT / 4;
        break;
    case APP_ST_RECORDING:
        p.on_ms = 1000;
        p.off_ms = 0;
        p.r = LED_BRIGHT;
        break;
    case APP_ST_UPLOADING:
        p.on_ms = 100;
        p.off_ms = 100;
        p.g = LED_BRIGHT / 2;
        p.b = LED_BRIGHT;
        break;
    case APP_ST_TYPING:
        p.on_ms = 400;
        p.off_ms = 400;
        p.g = LED_BRIGHT;
        break;
    case APP_ST_ERROR:
        p.on_ms = 80;
        p.off_ms = 80;
        p.repeat = 3;
        p.r = LED_BRIGHT;
        p.g = LED_BRIGHT / 4;
        break;
    }
    return p;
}

int led_pattern_level(led_pattern_t p, uint32_t elapsed_ms) {
    if (p.on_ms <= 0 && p.off_ms <= 0) {
        return 0;
    }
    /* Solid on */
    if (p.on_ms > 0 && p.off_ms <= 0) {
        return 1;
    }
    /* Solid off */
    if (p.on_ms <= 0) {
        return 0;
    }

    const uint32_t cycle = (uint32_t)(p.on_ms + p.off_ms);
    if (cycle == 0) {
        return 0;
    }

    if (p.repeat > 0) {
        const uint32_t total = cycle * (uint32_t)p.repeat;
        if (elapsed_ms >= total) {
            return 0;
        }
    }

    const uint32_t phase = elapsed_ms % cycle;
    return phase < (uint32_t)p.on_ms ? 1 : 0;
}
