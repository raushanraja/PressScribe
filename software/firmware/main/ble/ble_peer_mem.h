#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Persisted "recent hosts" memory for the BLE HID keyboard. Pure logic:
 * the list is stored in caller-provided memory so it is host-testable.
 * NVS load/save are compiled only on the ESP32 (see config.c pattern). */

#define BLE_PEER_MAX 5
#define BLE_PEER_ADDR_LEN 6

typedef struct {
    uint8_t addr[BLE_PEER_ADDR_LEN];
    uint8_t addr_type;
} ble_peer_t;

typedef struct {
    uint8_t count;
    ble_peer_t peers[BLE_PEER_MAX];
} ble_peer_list_t;

void ble_peer_list_init(ble_peer_list_t *list);

bool ble_peer_list_empty(const ble_peer_list_t *list);

/* Insert at front (most recently connected first). If addr is already in the
 * list, promote it to the front and refresh its addr_type. When the list is
 * full, the oldest entry is evicted. */
void ble_peer_list_add(ble_peer_list_t *list, const uint8_t *addr,
                       uint8_t addr_type);

/* Blob format: [version=1][count][count x (addr(6) + addr_type(1))].
 * Returns bytes written, or 0 if buf is too small. */
size_t ble_peer_list_serialize(const ble_peer_list_t *list, uint8_t *buf,
                               size_t cap);

/* Returns 0 on success, -1 on a malformed blob. */
int ble_peer_list_deserialize(const uint8_t *buf, size_t len,
                              ble_peer_list_t *list);

/* Persistence (ESP32 only; no-op prototypes so the module stays pure on
 * host builds). Returns 0 on success. */
int ble_peer_load_nvs(ble_peer_list_t *list);
int ble_peer_save_nvs(const ble_peer_list_t *list);
