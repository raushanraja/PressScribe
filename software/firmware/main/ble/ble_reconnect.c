#include "ble_reconnect.h"

#include <stddef.h>

void ble_reconnect_seq_init(ble_reconnect_seq_t *seq) {
    if (seq != NULL) {
        seq->mode = BLE_RECONNECT_MODE_IDLE;
        seq->index = 0;
        seq->count = 0;
        seq->window_armed = false;
    }
}

/* Advance to the next peer, or fall back to generic advertising after the
 * last one. */
static ble_reconnect_action_t advance(ble_reconnect_seq_t *seq) {
    if (seq->index + 1 < seq->count) {
        seq->index++;
        seq->window_armed = true;
        return BLE_RECONNECT_ACTION_ADV_DIRECTED;
    }
    seq->mode = BLE_RECONNECT_MODE_GENERIC;
    seq->index = 0;
    seq->window_armed = false;
    return BLE_RECONNECT_ACTION_ADV_GENERIC;
}

ble_reconnect_action_t ble_reconnect_seq_begin(ble_reconnect_seq_t *seq,
                                               uint8_t peer_count) {
    if (seq == NULL || seq->mode != BLE_RECONNECT_MODE_IDLE) {
        return BLE_RECONNECT_ACTION_NONE;
    }
    if (peer_count == 0) {
        seq->mode = BLE_RECONNECT_MODE_GENERIC;
        seq->count = 0;
        return BLE_RECONNECT_ACTION_ADV_GENERIC;
    }
    seq->mode = BLE_RECONNECT_MODE_DIRECTED;
    seq->count = peer_count;
    seq->index = 0;
    seq->window_armed = true;
    return BLE_RECONNECT_ACTION_ADV_DIRECTED;
}

ble_reconnect_action_t ble_reconnect_seq_adv_start_failed(ble_reconnect_seq_t *seq) {
    if (seq == NULL || seq->mode != BLE_RECONNECT_MODE_DIRECTED) {
        return BLE_RECONNECT_ACTION_NONE;
    }
    return advance(seq);
}

ble_reconnect_action_t ble_reconnect_seq_window_expired(ble_reconnect_seq_t *seq) {
    if (seq == NULL || seq->mode != BLE_RECONNECT_MODE_DIRECTED ||
        !seq->window_armed) {
        return BLE_RECONNECT_ACTION_NONE;
    }
    seq->window_armed = false;
    return BLE_RECONNECT_ACTION_STOP_ADV;
}

ble_reconnect_action_t ble_reconnect_seq_adv_stopped(ble_reconnect_seq_t *seq) {
    if (seq == NULL || seq->mode != BLE_RECONNECT_MODE_DIRECTED) {
        return BLE_RECONNECT_ACTION_NONE;
    }
    return advance(seq);
}

void ble_reconnect_seq_connected(ble_reconnect_seq_t *seq) {
    ble_reconnect_seq_init(seq);
}
