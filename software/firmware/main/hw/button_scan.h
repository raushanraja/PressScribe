#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { BTN_SINGLE, BTN_DOUBLE, BTN_LONG, BTN_GESTURES };
enum { BTN_MIC, BTN_CONTEXT1, BTN_CONTEXT2, BTN_CONTEXT3, BTN_COUNT, BTN_ENTER_DOWN };
/* MIC delivers down/up immediately after debounce. Context IDs deliver gestures.
 * BTN_ENTER_DOWN is a virtual event, never a physical pin index.
 */
typedef void (*button_cb_t)(int id, int value, void *ctx);

typedef struct {
    bool raw, stable, ignore, pending, held;
    int64_t changed, pressed, released;
} button_state_t;

typedef struct {
    button_state_t key[BTN_COUNT];
} button_scan_t;

void button_scan_init(button_scan_t *scan, unsigned down_mask);
void button_scan_poll(button_scan_t *scan, unsigned down_mask, int64_t now_ms,
                      button_cb_t cb, void *ctx);
