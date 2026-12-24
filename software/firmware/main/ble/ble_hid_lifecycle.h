#pragma once

#include <stdbool.h>

typedef enum {
    BLE_HID_EV_HID_STARTED = 0,
    BLE_HID_EV_ADV_DATA_READY,
    BLE_HID_EV_ADV_STARTED,
    BLE_HID_EV_ADV_START_FAILED,
    BLE_HID_EV_LINK_CONNECTED,
    BLE_HID_EV_AUTH_SUCCEEDED,
    BLE_HID_EV_AUTH_FAILED,
    BLE_HID_EV_LINK_DISCONNECTED,
    BLE_HID_EV_RETRY_DUE,
} ble_hid_lifecycle_event_t;

typedef enum {
    BLE_HID_ACTION_NONE = 0,
    BLE_HID_ACTION_START_ADV = 1 << 0,
    BLE_HID_ACTION_SCHEDULE_RETRY = 1 << 1,
} ble_hid_lifecycle_action_t;

typedef struct {
    bool hid_started;
    bool adv_data_ready;
    bool advertising;
    bool adv_starting;
    bool retry_pending;
    bool linked;
    bool authenticated;
} ble_hid_lifecycle_t;

void ble_hid_lifecycle_init(ble_hid_lifecycle_t *state);
unsigned ble_hid_lifecycle_handle(ble_hid_lifecycle_t *state,
                                  ble_hid_lifecycle_event_t event);
bool ble_hid_lifecycle_ready(const ble_hid_lifecycle_t *state);
