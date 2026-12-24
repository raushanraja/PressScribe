#pragma once
#include <stddef.h>
#include <stdint.h>
typedef int nvs_handle_t;
enum { ESP_OK, NVS_READONLY, NVS_READWRITE };
#define nvs_open(ns, mode, h) (*(h) = 1, ESP_OK)
#define nvs_close(h) ((void)(h))
#define nvs_get_str(...) ((void)0)
#define nvs_get_u8(...) (-1)
#define nvs_get_u16(...) (-1)
#define nvs_set_str(...) ESP_OK
#define nvs_set_u8(...) ESP_OK
#define nvs_set_u16(...) ESP_OK
int nvs_set_blob(int h, const char *key, const void *data, size_t len);
int nvs_get_blob(int h, const char *key, void *data, size_t *len);
int nvs_commit(int h);
