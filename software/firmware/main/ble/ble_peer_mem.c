#include "ble_peer_mem.h"

#include <string.h>

#define BLE_PEER_BLOB_VERSION 1
#define BLE_PEER_ENTRY_LEN (BLE_PEER_ADDR_LEN + 1)
#define BLE_PEER_BLOB_MAX (2 + BLE_PEER_MAX * BLE_PEER_ENTRY_LEN)

void ble_peer_list_init(ble_peer_list_t *list) {
    if (list != NULL) {
        memset(list, 0, sizeof *list);
    }
}

bool ble_peer_list_empty(const ble_peer_list_t *list) {
    return list == NULL || list->count == 0;
}

void ble_peer_list_add(ble_peer_list_t *list, const uint8_t *addr,
                       uint8_t addr_type) {
    if (list == NULL || addr == NULL || list->count > BLE_PEER_MAX) {
        return;
    }

    uint8_t i;
    for (i = 0; i < list->count; i++) {
        if (memcmp(list->peers[i].addr, addr, BLE_PEER_ADDR_LEN) == 0) {
            break;
        }
    }

    ble_peer_t entry;
    memcpy(entry.addr, addr, BLE_PEER_ADDR_LEN);
    entry.addr_type = addr_type;

    if (i < list->count) {
        /* existing entry: drop it, shift everything up, insert at front */
        size_t tail = (size_t)(list->count - 1 - i);
        if (tail > 0) {
            memmove(&list->peers[i], &list->peers[i + 1],
                    tail * sizeof list->peers[0]);
        }
        memmove(&list->peers[1], &list->peers[0],
                (size_t)i * sizeof list->peers[0]);
    } else if (list->count == BLE_PEER_MAX) {
        /* full: shift everything up, oldest falls off the end */
        memmove(&list->peers[1], &list->peers[0],
                (BLE_PEER_MAX - 1) * sizeof list->peers[0]);
    } else {
        memmove(&list->peers[1], &list->peers[0],
                (size_t)list->count * sizeof list->peers[0]);
        list->count++;
    }
    list->peers[0] = entry;
}

size_t ble_peer_list_serialize(const ble_peer_list_t *list, uint8_t *buf,
                               size_t cap) {
    if (list == NULL || buf == NULL) {
        return 0;
    }
    size_t len = 2 + (size_t)list->count * BLE_PEER_ENTRY_LEN;
    if (cap < len) {
        return 0;
    }
    buf[0] = BLE_PEER_BLOB_VERSION;
    buf[1] = list->count;
    uint8_t *p = buf + 2;
    for (uint8_t i = 0; i < list->count; i++) {
        memcpy(p, list->peers[i].addr, BLE_PEER_ADDR_LEN);
        p[BLE_PEER_ADDR_LEN] = list->peers[i].addr_type;
        p += BLE_PEER_ENTRY_LEN;
    }
    return len;
}

int ble_peer_list_deserialize(const uint8_t *buf, size_t len,
                              ble_peer_list_t *list) {
    if (list == NULL) {
        return -1;
    }
    ble_peer_list_init(list);
    if (buf == NULL || len < 2 || buf[0] != BLE_PEER_BLOB_VERSION ||
        buf[1] > BLE_PEER_MAX || len != 2 + (size_t)buf[1] * BLE_PEER_ENTRY_LEN) {
        return -1;
    }
    const uint8_t *p = buf + 2;
    for (uint8_t i = 0; i < buf[1]; i++) {
        if (p[BLE_PEER_ADDR_LEN] > 3) {
            return -1; /* invalid address type (PUBLIC/RANDOM/RPA) */
        }
        memcpy(list->peers[i].addr, p, BLE_PEER_ADDR_LEN);
        list->peers[i].addr_type = p[BLE_PEER_ADDR_LEN];
        p += BLE_PEER_ENTRY_LEN;
    }
    list->count = buf[1];
    return 0;
}

#ifdef ESP_PLATFORM
#include "nvs.h"

#define BLE_PEER_NVS_NS "ble_peers"
#define BLE_PEER_NVS_KEY "peers"

int ble_peer_load_nvs(ble_peer_list_t *list) {
    ble_peer_list_init(list);
    if (list == NULL) {
        return -1;
    }
    nvs_handle_t h;
    if (nvs_open(BLE_PEER_NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        return 0; /* no namespace yet — empty list */
    }
    size_t len = 0;
    int rc = -1;
    if (nvs_get_blob(h, BLE_PEER_NVS_KEY, NULL, &len) == ESP_OK &&
        len <= BLE_PEER_BLOB_MAX) {
        uint8_t buf[BLE_PEER_BLOB_MAX];
        if (nvs_get_blob(h, BLE_PEER_NVS_KEY, buf, &len) == ESP_OK) {
            rc = ble_peer_list_deserialize(buf, len, list);
        }
    }
    nvs_close(h);
    return rc;
}

int ble_peer_save_nvs(const ble_peer_list_t *list) {
    if (list == NULL) {
        return -1;
    }
    uint8_t buf[BLE_PEER_BLOB_MAX];
    size_t len = ble_peer_list_serialize(list, buf, sizeof buf);
    if (len == 0) {
        return -1;
    }
    nvs_handle_t h;
    if (nvs_open(BLE_PEER_NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return -1;
    }
    esp_err_t err = nvs_set_blob(h, BLE_PEER_NVS_KEY, buf, len);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err == ESP_OK ? 0 : -1;
}
#endif
