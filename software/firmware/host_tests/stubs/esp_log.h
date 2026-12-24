#pragma once

/* Minimal host-side stub of esp_log.h — logging is a no-op on the host. */

#define ESP_LOGI(tag, format, ...) ((void)0)
#define ESP_LOGW(tag, format, ...) ((void)0)
#define ESP_LOGE(tag, format, ...) ((void)0)
