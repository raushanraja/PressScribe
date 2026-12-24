#include <assert.h>

#include "ble_hid_lifecycle.h"

static void test_waits_for_hid_and_adv_data(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_HID_STARTED) ==
           BLE_HID_ACTION_NONE);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_DATA_READY) ==
           BLE_HID_ACTION_START_ADV);
}

static void test_waits_for_adv_data_and_hid(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_DATA_READY) ==
           BLE_HID_ACTION_NONE);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_HID_STARTED) ==
           BLE_HID_ACTION_START_ADV);
}

static void test_not_ready_until_authenticated(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_LINK_CONNECTED);
    assert(!ble_hid_lifecycle_ready(&f));

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_AUTH_SUCCEEDED);
    assert(ble_hid_lifecycle_ready(&f));
}

static void test_auth_success_without_link_is_not_ready(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_AUTH_SUCCEEDED);
    assert(!ble_hid_lifecycle_ready(&f));
}

static void test_failed_pair_recovers_advertising(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_HID_STARTED);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_DATA_READY) ==
           BLE_HID_ACTION_START_ADV);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_STARTED);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_LINK_CONNECTED);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_AUTH_FAILED);
    assert(!ble_hid_lifecycle_ready(&f));

    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_LINK_DISCONNECTED) ==
           BLE_HID_ACTION_START_ADV);
}

static void test_advertising_failure_schedules_one_retry(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_HID_STARTED);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_DATA_READY);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_START_FAILED) ==
           BLE_HID_ACTION_SCHEDULE_RETRY);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_START_FAILED) ==
           BLE_HID_ACTION_NONE);
    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_RETRY_DUE) ==
           BLE_HID_ACTION_START_ADV);
}

static void test_link_cancels_pending_advertising_retry(void) {
    ble_hid_lifecycle_t f;
    ble_hid_lifecycle_init(&f);

    ble_hid_lifecycle_handle(&f, BLE_HID_EV_HID_STARTED);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_DATA_READY);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_ADV_START_FAILED);
    ble_hid_lifecycle_handle(&f, BLE_HID_EV_LINK_CONNECTED);

    assert(ble_hid_lifecycle_handle(&f, BLE_HID_EV_RETRY_DUE) ==
           BLE_HID_ACTION_NONE);
}

int main(void) {
    test_waits_for_hid_and_adv_data();
    test_waits_for_adv_data_and_hid();
    test_not_ready_until_authenticated();
    test_auth_success_without_link_is_not_ready();
    test_failed_pair_recovers_advertising();
    test_advertising_failure_schedules_one_retry();
    test_link_cancels_pending_advertising_retry();
    return 0;
}
