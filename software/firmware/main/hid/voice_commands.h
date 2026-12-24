#pragma once

#include "config.h"
#include "hid_keymap.h"

typedef void (*vc_emit_fn)(hid_key_t key, void *ctx);

void voice_commands_set_os(os_type_t os);

/* If text is an OS-change command ("change operating system to linux",
 * "switch to mac", ...), parses the target into *os and returns 1.
 * Returns 0 when the text is not an OS-change command. The caller owns
 * persisting the config. */
int voice_commands_extract_os_change(const char *text, os_type_t *os);

int voice_commands_type(const char *text, vc_emit_fn emit, void *ctx);
