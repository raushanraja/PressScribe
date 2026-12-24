#pragma once

#include <stdint.h>

int ble_hid_init(const char *device_name);
int ble_hid_is_connected(void);
int ble_hid_type_ascii(const char *text);
void ble_hid_request_fast_conn(void);

/* Number of HID report keycodes emitted by the last ble_hid_type_ascii
 * call (0 when nothing was typed). Used for the device log. */
unsigned ble_hid_last_type_count(void);

/* Wall-clock milliseconds the last ble_hid_type_ascii call spent pushing
 * reports (0 when nothing was typed). Used for the device log. */
uint32_t ble_hid_last_type_ms(void);

/* Call only from the keyboard worker. */
void ble_hid_tap(uint8_t keycode);
