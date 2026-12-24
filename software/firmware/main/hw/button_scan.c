#include "button_scan.h"

enum { DEBOUNCE_MS = 30, DOUBLE_MS = 300, LONG_MS = 700, CHORD_MS = 150 };

void button_scan_init(button_scan_t *scan, unsigned mask) {
    for (int i = 0; i < BTN_COUNT; ++i) {
        bool down = (mask >> i) & 1;
        scan->key[i] = (button_state_t){
            .raw = down, .stable = down, .ignore = down && i != BTN_MIC};
    }
}

void button_scan_poll(button_scan_t *scan, unsigned mask, int64_t now,
                      button_cb_t cb, void *ctx) {
    for (int i = 0; i < BTN_COUNT; ++i) {
        button_state_t *k = &scan->key[i];
        bool down = (mask >> i) & 1;
        if (down != k->raw) {
            k->raw = down;
            k->changed = now;
        }
        if (k->pending && !k->stable && now - k->released >= DOUBLE_MS) {
            cb(i, BTN_SINGLE, ctx);
            k->pending = false;
        }
        if (down != k->stable && now - k->changed >= DEBOUNCE_MS) {
            k->stable = down;
            if (i == BTN_MIC) {
                cb(i, down, ctx);
            } else if (k->ignore) {
                k->ignore = false;
            } else if (down) {
                k->pressed = now;
                k->held = false;
            } else if (!k->held) {
                if (k->pending) {
                    cb(i, BTN_DOUBLE, ctx);
                    k->pending = false;
                } else {
                    k->pending = true;
                    k->released = now;
                }
            }
        }
        if (i != BTN_MIC && k->stable && !k->ignore && !k->held &&
            now - k->pressed >= LONG_MS) {
            /* A tap followed by a hold is two independent actions. */
            if (k->pending)
                cb(i, BTN_SINGLE, ctx);
            k->pending = false;
            k->held = true;
            cb(i, BTN_LONG, ctx);
        }
    }
#ifdef DICTATION_WIFI_ONLY
    /* Decide after debouncing all pins so scan order cannot create a chord.
     * Only the two physical keys together qualify, even if Up is released later. */
    button_state_t *enter = &scan->key[BTN_CONTEXT2];
    button_state_t *down = &scan->key[BTN_CONTEXT3];
    button_state_t *up = &scan->key[BTN_CONTEXT1];
    int64_t delta = enter->pressed - down->pressed;
    if ((enter->pressed == now || down->pressed == now) &&
        enter->stable && down->stable && enter->raw && down->raw &&
        !up->stable && !up->raw && !enter->ignore && !down->ignore &&
        !enter->held && !down->held && delta >= -CHORD_MS && delta <= CHORD_MS) {
        for (int i = BTN_CONTEXT2; i <= BTN_CONTEXT3; ++i) {
            button_state_t *k = &scan->key[i];
            if (k->pending) cb(i, BTN_SINGLE, ctx);  /* Earlier completed tap. */
            k->pending = false;
            k->held = true;  /* Consume both holds and releases. */
        }
        cb(BTN_ENTER_DOWN, 0, ctx);
    }
#endif
}
