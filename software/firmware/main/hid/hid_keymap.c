#include "hid_keymap.h"

#include "hid_keycodes.h"

#include <ctype.h>
#include <stddef.h>

int hid_keymap_ascii(char c, hid_key_t *out) {
    if (out == NULL) {
        return -1;
    }
    out->modifier = 0;
    out->keycode = 0;

    if (c >= 'a' && c <= 'z') {
        out->keycode = (uint8_t)(HID_KEY_A + (c - 'a'));
        return 0;
    }
    if (c >= 'A' && c <= 'Z') {
        out->modifier = HID_MOD_LEFT_SHIFT;
        out->keycode = (uint8_t)(HID_KEY_A + (c - 'A'));
        return 0;
    }
    if (c >= '1' && c <= '9') {
        out->keycode = (uint8_t)(HID_KEY_1 + (c - '1'));
        return 0;
    }
    if (c == '0') {
        out->keycode = HID_KEY_0;
        return 0;
    }

    switch (c) {
    case ' ':
        out->keycode = HID_KEY_SPACE;
        return 0;
    case '\n':
    case '\r':
        out->keycode = HID_KEY_ENTER;
        return 0;
    case '\t':
        out->keycode = HID_KEY_TAB;
        return 0;
    case '.':
        out->keycode = HID_KEY_PERIOD;
        return 0;
    case ',':
        out->keycode = 0x36;
        return 0;
    case '/':
        out->keycode = HID_KEY_SLASH;
        return 0;
    case '-':
        out->keycode = HID_KEY_MINUS;
        return 0;
    case '\'':
        out->keycode = HID_KEY_APOSTROPHE;
        return 0;
    case '!':
        out->modifier = HID_MOD_LEFT_SHIFT;
        out->keycode = HID_KEY_1;
        return 0;
    case '?':
        out->modifier = HID_MOD_LEFT_SHIFT;
        out->keycode = HID_KEY_SLASH;
        return 0;
    case ':':
        out->modifier = HID_MOD_LEFT_SHIFT;
        out->keycode = HID_KEY_SEMICOLON;
        return 0;
    case ';':
        out->keycode = HID_KEY_SEMICOLON;
        return 0;
    default:
        return -1;
    }
}

int hid_keymap_type_ascii(const char *text, hid_emit_fn emit, void *ctx) {
    if (text == NULL || emit == NULL) {
        return -1;
    }
    int count = 0;
    for (const char *p = text; *p; ++p) {
        hid_key_t key;
        if (hid_keymap_ascii(*p, &key) == 0) {
            emit(key, ctx);
            ++count;
        }
    }
    return count;
}
