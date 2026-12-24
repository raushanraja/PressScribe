#pragma once

/* Minimal host-side stub of freertos/FreeRTOS.h — enough for sleep_mode.c. */

#include <stdint.h>

typedef uint32_t TickType_t;

#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
