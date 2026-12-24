#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Ordered reconnect sequencing for remembered BLE peers. Pure state machine
 * (no clock, no IDF): the driver feeds it events and executes the returned
 * actions. A "window" is the per-peer directed-advertising period; the
 * driver owns the wall-clock timer and reports expiry via window_expired(). */

typedef enum {
    BLE_RECONNECT_MODE_IDLE = 0,    /* not sequencing (no peers / connected) */
    BLE_RECONNECT_MODE_DIRECTED,    /* advertising directed to peers[index] */
    BLE_RECONNECT_MODE_GENERIC,     /* fell back to undirected advertising */
} ble_reconnect_mode_t;

typedef enum {
    BLE_RECONNECT_ACTION_NONE = 0,
    BLE_RECONNECT_ACTION_ADV_DIRECTED, /* start directed adv to peers[index] */
    BLE_RECONNECT_ACTION_ADV_GENERIC,  /* start undirected adv (fallback) */
    BLE_RECONNECT_ACTION_STOP_ADV,     /* stop the running directed adv */
} ble_reconnect_action_t;

typedef struct {
    ble_reconnect_mode_t mode;
    uint8_t index;      /* peer index to advertise to in DIRECTED mode */
    uint8_t count;      /* peer count captured at begin() */
    bool window_armed;  /* a per-peer window is currently running */
} ble_reconnect_seq_t;

void ble_reconnect_seq_init(ble_reconnect_seq_t *seq);

/* Called when advertising should start (peers may exist). With peers,
 * enters DIRECTED mode at index 0 and arms the window; without peers,
 * falls straight back to generic advertising. Returns NONE if the
 * sequence is already running. */
ble_reconnect_action_t ble_reconnect_seq_begin(ble_reconnect_seq_t *seq,
                                               uint8_t peer_count);

/* A directed-advertising start failed (e.g. controller rejected the
 * params): skip this peer and advance. */
ble_reconnect_action_t ble_reconnect_seq_adv_start_failed(ble_reconnect_seq_t *seq);

/* The per-peer window expired: ask the driver to stop the current
 * directed advertising. */
ble_reconnect_action_t ble_reconnect_seq_window_expired(ble_reconnect_seq_t *seq);

/* Directed advertising stopped (stop-complete event): move to the next
 * peer, or fall back to generic advertising after the last one. */
ble_reconnect_action_t ble_reconnect_seq_adv_stopped(ble_reconnect_seq_t *seq);

/* A link connected (or the sequence was aborted): back to IDLE so the
 * next disconnect re-runs the preference order from the top. */
void ble_reconnect_seq_connected(ble_reconnect_seq_t *seq);
