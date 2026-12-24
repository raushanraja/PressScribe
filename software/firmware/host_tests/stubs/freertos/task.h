#pragma once

/* Minimal host-side stub of freertos/task.h — enough for sleep_mode.c. */

#include "FreeRTOS.h"

void vTaskDelay(TickType_t xTicksToDelay);
