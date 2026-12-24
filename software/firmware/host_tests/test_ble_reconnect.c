#include <assert.h>

#include "ble_reconnect.h"

/* The sequence module is clock-free: the test drives the per-peer window by
 * calling window_expired() directly, exactly like the driver's esp_timer
 * callback would. */

static void test_begin_without_peers_falls_back(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    assert(ble_reconnect_seq_begin(&s, 0) == BLE_RECONNECT_ACTION_ADV_GENERIC);
    assert(s.mode == BLE_RECONNECT_MODE_GENERIC);
}

static void test_begin_starts_at_first_peer(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    assert(ble_reconnect_seq_begin(&s, 3) == BLE_RECONNECT_ACTION_ADV_DIRECTED);
    assert(s.mode == BLE_RECONNECT_MODE_DIRECTED);
    assert(s.index == 0);
    assert(s.window_armed);
}

static void test_full_cycle_falls_back_after_last_peer(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    ble_reconnect_seq_begin(&s, 3);

    for (int peer = 0; peer < 3; peer++) {
        assert(s.index == (uint8_t)peer);
        assert(ble_reconnect_seq_window_expired(&s) ==
               BLE_RECONNECT_ACTION_STOP_ADV);
        if (peer < 2) {
            assert(ble_reconnect_seq_adv_stopped(&s) ==
                   BLE_RECONNECT_ACTION_ADV_DIRECTED);
            assert(s.window_armed);
        } else {
            assert(ble_reconnect_seq_adv_stopped(&s) ==
                   BLE_RECONNECT_ACTION_ADV_GENERIC);
            assert(s.mode == BLE_RECONNECT_MODE_GENERIC);
            assert(!s.window_armed);
        }
    }

    /* generic fallback is terminal: no further actions */
    assert(ble_reconnect_seq_window_expired(&s) == BLE_RECONNECT_ACTION_NONE);
    assert(ble_reconnect_seq_adv_stopped(&s) == BLE_RECONNECT_ACTION_NONE);
    assert(ble_reconnect_seq_adv_start_failed(&s) == BLE_RECONNECT_ACTION_NONE);
}

static void test_start_failure_advances_to_next_peer(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    ble_reconnect_seq_begin(&s, 3);

    assert(ble_reconnect_seq_adv_start_failed(&s) ==
           BLE_RECONNECT_ACTION_ADV_DIRECTED);
    assert(s.index == 1);

    assert(ble_reconnect_seq_adv_start_failed(&s) ==
           BLE_RECONNECT_ACTION_ADV_DIRECTED);
    assert(s.index == 2);

    assert(ble_reconnect_seq_adv_start_failed(&s) ==
           BLE_RECONNECT_ACTION_ADV_GENERIC);
    assert(s.mode == BLE_RECONNECT_MODE_GENERIC);
}

static void test_connect_resets_sequence(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    ble_reconnect_seq_begin(&s, 3);
    ble_reconnect_seq_adv_stopped(&s);
    assert(s.index == 1);

    ble_reconnect_seq_connected(&s);
    assert(s.mode == BLE_RECONNECT_MODE_IDLE);
    assert(s.index == 0);

    /* a late stop-complete after connect is ignored */
    assert(ble_reconnect_seq_adv_stopped(&s) == BLE_RECONNECT_ACTION_NONE);

    /* next begin re-runs the preference order from the top */
    assert(ble_reconnect_seq_begin(&s, 3) == BLE_RECONNECT_ACTION_ADV_DIRECTED);
    assert(s.index == 0);
}

static void test_begin_ignored_while_running(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    ble_reconnect_seq_begin(&s, 2);
    assert(ble_reconnect_seq_begin(&s, 4) == BLE_RECONNECT_ACTION_NONE);
    assert(s.index == 0);
    assert(s.count == 2);
}

static void test_double_window_expiry_is_ignored(void) {
    ble_reconnect_seq_t s;
    ble_reconnect_seq_init(&s);
    ble_reconnect_seq_begin(&s, 2);
    assert(ble_reconnect_seq_window_expired(&s) ==
           BLE_RECONNECT_ACTION_STOP_ADV);
    assert(ble_reconnect_seq_window_expired(&s) == BLE_RECONNECT_ACTION_NONE);
}

int main(void) {
    test_begin_without_peers_falls_back();
    test_begin_starts_at_first_peer();
    test_full_cycle_falls_back_after_last_peer();
    test_start_failure_advances_to_next_peer();
    test_connect_resets_sequence();
    test_begin_ignored_while_running();
    test_double_window_expiry_is_ignored();
    return 0;
}
