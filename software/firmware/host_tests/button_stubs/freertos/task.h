#pragma once
#include "freertos/FreeRTOS.h"
void vTaskDelay(TickType_t ticks);
int xTaskCreate(void (*fn)(void *), const char *name, unsigned stack, void *ctx,
                int priority, void *handle);
#include "freertos/queue.h"
