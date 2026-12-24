#pragma once
#include "freertos/FreeRTOS.h"
typedef struct queue *QueueHandle_t;
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY UINT32_MAX
QueueHandle_t xQueueCreate(unsigned capacity, unsigned size);
int xQueueSend(QueueHandle_t q, const void *data, TickType_t wait);
int xQueueReceive(QueueHandle_t q, void *data, TickType_t wait);
unsigned uxQueueSpacesAvailable(QueueHandle_t q);
