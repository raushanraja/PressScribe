#include <assert.h>
#include <string.h>

#include "ble_peer_mem.h"

static void test_init_empty(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    assert(ble_peer_list_empty(&l));
    assert(l.count == 0);
}

static void test_insertion_most_recent_first(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t a[6] = {0xaa, 0, 0, 0, 0, 0};
    uint8_t b[6] = {0xbb, 0, 0, 0, 0, 0};
    uint8_t c[6] = {0xcc, 0, 0, 0, 0, 0};

    ble_peer_list_add(&l, a, 0);
    ble_peer_list_add(&l, b, 1);
    ble_peer_list_add(&l, c, 0);

    assert(l.count == 3);
    assert(memcmp(l.peers[0].addr, c, 6) == 0);
    assert(memcmp(l.peers[1].addr, b, 6) == 0);
    assert(memcmp(l.peers[2].addr, a, 6) == 0);
    assert(l.peers[1].addr_type == 1);
}

static void test_promotion_of_existing_entry(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t a[6] = {0xaa, 0, 0, 0, 0, 0};
    uint8_t b[6] = {0xbb, 0, 0, 0, 0, 0};
    uint8_t c[6] = {0xcc, 0, 0, 0, 0, 0};

    ble_peer_list_add(&l, a, 0);
    ble_peer_list_add(&l, b, 0);
    ble_peer_list_add(&l, c, 0);
    /* [c, b, a] — reconnect to b: promote to front, order of the rest kept */
    ble_peer_list_add(&l, b, 0);

    assert(l.count == 3);
    assert(memcmp(l.peers[0].addr, b, 6) == 0);
    assert(memcmp(l.peers[1].addr, c, 6) == 0);
    assert(memcmp(l.peers[2].addr, a, 6) == 0);
}

static void test_promotion_updates_addr_type(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t a[6] = {0xaa, 0, 0, 0, 0, 0};

    ble_peer_list_add(&l, a, 0);
    ble_peer_list_add(&l, a, 1);
    assert(l.count == 1);
    assert(l.peers[0].addr_type == 1);
}

static void test_eviction_at_six_entries(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t addr[6];

    for (int i = 0; i < 6; i++) {
        addr[0] = (uint8_t)i;
        memset(addr + 1, 0, 5);
        ble_peer_list_add(&l, addr, 0);
    }

    assert(l.count == BLE_PEER_MAX);
    assert(l.peers[0].addr[0] == 5);
    assert(l.peers[1].addr[0] == 4);
    assert(l.peers[2].addr[0] == 3);
    assert(l.peers[3].addr[0] == 2);
    assert(l.peers[4].addr[0] == 1);
}

static void test_serialize_deserialize_round_trip(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t a[6] = {0xaa, 0x01, 0x02, 0x03, 0x04, 0x05};
    uint8_t b[6] = {0xbb, 0x11, 0x22, 0x33, 0x44, 0x55};

    ble_peer_list_add(&l, b, 1);
    ble_peer_list_add(&l, a, 0);

    uint8_t buf[64];
    size_t len = ble_peer_list_serialize(&l, buf, sizeof buf);
    assert(len == 2 + 2 * 7);

    ble_peer_list_t out;
    assert(ble_peer_list_deserialize(buf, len, &out) == 0);
    assert(out.count == 2);
    assert(memcmp(out.peers[0].addr, a, 6) == 0);
    assert(out.peers[0].addr_type == 0);
    assert(memcmp(out.peers[1].addr, b, 6) == 0);
    assert(out.peers[1].addr_type == 1);
}

static void test_serialize_empty_round_trip(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t buf[64];
    size_t len = ble_peer_list_serialize(&l, buf, sizeof buf);
    assert(len == 2);
    ble_peer_list_t out;
    assert(ble_peer_list_deserialize(buf, len, &out) == 0);
    assert(ble_peer_list_empty(&out));
}

static void test_deserialize_rejects_bad_blobs(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);

    uint8_t buf[64];
    uint8_t a[6] = {0xaa, 0, 0, 0, 0, 0};
    ble_peer_list_add(&l, a, 3);
    size_t len = ble_peer_list_serialize(&l, buf, sizeof buf);

    /* wrong version */
    buf[0] = 2;
    assert(ble_peer_list_deserialize(buf, len, &l) == -1);
    /* count above max */
    buf[0] = 1;
    buf[1] = BLE_PEER_MAX + 1;
    assert(ble_peer_list_deserialize(buf, len, &l) == -1);
    /* truncated */
    buf[1] = 1;
    assert(ble_peer_list_deserialize(buf, len - 1, &l) == -1);
    /* invalid addr type */
    buf[1] = 1;
    buf[2 + 6] = 4;
    assert(ble_peer_list_deserialize(buf, len, &l) == -1);
}

static void test_full_serialize_rejects_small_buffer(void) {
    ble_peer_list_t l;
    ble_peer_list_init(&l);
    uint8_t a[6] = {0xaa, 0, 0, 0, 0, 0};
    ble_peer_list_add(&l, a, 0);
    uint8_t buf[2];
    assert(ble_peer_list_serialize(&l, buf, sizeof buf) == 0);
}

int main(void) {
    test_init_empty();
    test_insertion_most_recent_first();
    test_promotion_of_existing_entry();
    test_promotion_updates_addr_type();
    test_eviction_at_six_entries();
    test_serialize_deserialize_round_trip();
    test_serialize_empty_round_trip();
    test_deserialize_rejects_bad_blobs();
    test_full_serialize_rejects_small_buffer();
    return 0;
}
