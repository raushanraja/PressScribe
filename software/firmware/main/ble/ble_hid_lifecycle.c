#include "ble_hid_lifecycle.h"

#include <stddef.h>
#include <string.h>

static unsigned maybe_start_advertising(ble_hid_lifecycle_t *state) {
    if (!state->hid_started || !state->adv_data_ready || state->linked ||
        state->advertising || state->adv_starting) {
        return BLE_HID_ACTION_NONE;
    }

    state->adv_starting = true;
    return BLE_HID_ACTION_START_ADV;
}

void ble_hid_lifecycle_init(ble_hid_lifecycle_t *state) {
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

unsigned ble_hid_lifecycle_handle(ble_hid_lifecycle_t *state,
                                  ble_hid_lifecycle_event_t event) {
    if (state == NULL) {
        return BLE_HID_ACTION_NONE;
    }

    switch (event) {
    case BLE_HID_EV_HID_STARTED:
        state->hid_started = true;
        return maybe_start_advertising(state);

    case BLE_HID_EV_ADV_DATA_READY:
        state->adv_data_ready = true;
        return maybe_start_advertising(state);

    case BLE_HID_EV_ADV_STARTED:
        state->advertising = !state->linked;
        state->adv_starting = false;
        state->retry_pending = false;
        return BLE_HID_ACTION_NONE;

    case BLE_HID_EV_ADV_START_FAILED:
        state->advertising = false;
        state->adv_starting = false;
        if (state->hid_started && state->adv_data_ready && !state->linked &&
            !state->retry_pending) {
            state->retry_pending = true;
            return BLE_HID_ACTION_SCHEDULE_RETRY;
        }
        return BLE_HID_ACTION_NONE;

    case BLE_HID_EV_LINK_CONNECTED:
        state->linked = true;
        state->authenticated = false;
        state->advertising = false;
        state->adv_starting = false;
        state->retry_pending = false;
        return BLE_HID_ACTION_NONE;

    case BLE_HID_EV_AUTH_SUCCEEDED:
        state->authenticated = state->linked;
        return BLE_HID_ACTION_NONE;

    case BLE_HID_EV_AUTH_FAILED:
        state->authenticated = false;
        return BLE_HID_ACTION_NONE;

    case BLE_HID_EV_LINK_DISCONNECTED:
        state->linked = false;
        state->authenticated = false;
        state->advertising = false;
        state->adv_starting = false;
        state->retry_pending = false;
        return maybe_start_advertising(state);

    case BLE_HID_EV_RETRY_DUE:
        state->retry_pending = false;
        return maybe_start_advertising(state);
    }

    return BLE_HID_ACTION_NONE;
}

bool ble_hid_lifecycle_ready(const ble_hid_lifecycle_t *state) {
    return state != NULL && state->linked && state->authenticated;
}
