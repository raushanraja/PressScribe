#include <assert.h>
#include <string.h>

#include "hid_keymap.h"

static void test_letters(void) {
    hid_key_t k;
    assert(hid_keymap_ascii('a', &k) == 0);
    assert(k.modifier == 0);
    assert(k.keycode == 0x04);
    assert(hid_keymap_ascii('A', &k) == 0);
    assert(k.modifier == HID_MOD_LEFT_SHIFT);
    assert(k.keycode == 0x04);
}

static void test_space_and_digits(void) {
    hid_key_t k;
    assert(hid_keymap_ascii(' ', &k) == 0);
    assert(k.keycode == 0x2C);
    assert(hid_keymap_ascii('1', &k) == 0);
    assert(k.keycode == 0x1E);
    assert(hid_keymap_ascii('0', &k) == 0);
    assert(k.keycode == 0x27);
}

static void test_unsupported(void) {
    hid_key_t k;
    assert(hid_keymap_ascii('@', &k) == -1);
}

typedef struct {
    int count;
    hid_key_t last;
} emit_ctx_t;

static void on_emit(hid_key_t key, void *ctx) {
    emit_ctx_t *e = ctx;
    e->count++;
    e->last = key;
}

static void test_type_skips_unsupported(void) {
    emit_ctx_t ctx = {0};
    int n = hid_keymap_type_ascii("Hi@!", on_emit, &ctx);
    /* H i !  — @ skipped => 3 */
    assert(n == 3);
    assert(ctx.count == 3);
}

int main(void) {
    test_letters();
    test_space_and_digits();
    test_unsupported();
    test_type_skips_unsupported();
    return 0;
}
