#pragma once

#include <stdint.h>

#include "hid_keycodes.h"

typedef struct {
    uint8_t modifier;
    uint8_t keycode; /* HID usage ID */
} hid_key_t;

/* Map one ASCII byte. Returns 0 on success, -1 if unsupported. */
int hid_keymap_ascii(char c, hid_key_t *out);

typedef void (*hid_emit_fn)(hid_key_t key, void *ctx);

/* Emit supported ASCII chars only; skip others. Returns count emitted. */
int hid_keymap_type_ascii(const char *text, hid_emit_fn emit, void *ctx);
