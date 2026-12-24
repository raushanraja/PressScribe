#include "board.h"
#include "button_scan.h"
#include "config_cmd.h"
#include "hid_keycodes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int events[64], count;
static void event(int id, int value, void *ctx) {
    assert(ctx == events);
    events[count++] = id * 10 + value;
}
static button_scan_t scan;
static void tick(int ms, unsigned mask) {
    button_scan_poll(&scan, mask, ms, event, events);
}
static void edge(int ms, unsigned mask) {
    tick(ms, mask);
    tick(ms + 31, mask);
}
static void gestures(void) {
    assert(BOARD_BTN_GPIO == 2 && BOARD_BTN1_GPIO == 10 &&
           BOARD_BTN2_GPIO == 11 && BOARD_BTN3_GPIO == 9);
    assert(BOARD_LED_GPIO == 48 && BOARD_LED2_GPIO == -1);
    button_scan_init(&scan, 0);
    tick(0, 15);
    tick(8, 0);
    tick(15, 15);
    tick(44, 15);
    assert(!count);
    tick(46, 15);
    assert(count == 1 && events[0] == 1);
    edge(100, 0);
    assert(count == 2 && events[1] == 0);
    tick(430, 0);
    assert(count == 2);
    tick(431, 0);
    assert(count == 5);
    for (int i = 1; i <= 3; i++)
        assert(events[i + 1] == 10 * i + BTN_SINGLE);
    for (int i = 1; i <= 3; i++) {
        unsigned mask = 1u << i;
        int t = i * 4000;
        count = 0;
        edge(t, mask);
        edge(t + 90, 0);
        edge(t + 200, mask);
        edge(t + 290, 0);
        tick(t + 700, 0);
        assert(count == 1 && events[0] == i * 10 + BTN_DOUBLE);
        edge(t + 800, mask);
        tick(t + 1530, mask);
        assert(count == 1);
        tick(t + 1531, mask);
        tick(t + 2000, mask);
        edge(t + 2050, 0);
        tick(t + 2450, 0);
        assert(count == 2 && events[1] == i * 10 + BTN_LONG);
        edge(t + 2500, mask);
        edge(t + 2600, 0);
        edge(t + 3000, mask);
        edge(t + 3100, 0);
        tick(t + 3500, 0);
        assert(count == 4 && events[2] == i * 10 + BTN_SINGLE &&
               events[3] == i * 10 + BTN_SINGLE);
    }
    count = 0;
    button_scan_init(&scan, 14);
    tick(1000, 14);
    edge(1200, 0);
    tick(2000, 0);
    assert(!count);
    edge(2100, 3);
    edge(2200, 1);
    edge(2300, 3);
    tick(3031, 3);
    edge(3100, 0);
    tick(3500, 0);
    assert(count == 4 && events[0] == 1 && events[1] == 10 + BTN_SINGLE &&
           events[2] == 10 + BTN_LONG && events[3] == 0);
}
static void chords(void) {
    const unsigned enter = 1u << BTN_CONTEXT2, down = 1u << BTN_CONTEXT3;
    const unsigned both = enter | down;
    for (unsigned first = enter; first <= down; first *= 2) {
        count = 0;
        button_scan_init(&scan, 0);
        edge(0, first);
        edge(150, both);
        tick(1200, both);
        edge(1300, first);
        edge(1400, 0);
        tick(1800, 0);
        assert(count == 1 && events[0] == BTN_ENTER_DOWN * 10);
        edge(2000, both | 1);
        edge(2100, 0);
        tick(2500, 0);
        assert(count == 4 && events[1] == 1 && events[2] == BTN_ENTER_DOWN * 10 &&
               events[3] == 0);
    }
    count = 0;
    button_scan_init(&scan, 0);
    edge(0, enter);
    edge(151, both);
    edge(250, 0);
    tick(600, 0);
    assert(count == 2 && events[0] == BTN_CONTEXT2 * 10 && events[1] == BTN_CONTEXT3 * 10);
    count = 0;
    edge(700, enter);
    edge(750, 0);
    edge(800, down);
    edge(850, 0);
    tick(1250, 0);
    assert(count == 2 && events[0] == BTN_CONTEXT2 * 10 && events[1] == BTN_CONTEXT3 * 10);
    count = 0;
    button_scan_init(&scan, enter);
    edge(0, both);
    edge(100, 0);
    tick(500, 0);
    assert(count == 1 && events[0] == BTN_CONTEXT3 * 10);
}
static void mappings(void) {
    app_config_t cur, out;
    app_config_set_defaults(&cur);
    assert(cur.buttons[0][0] == HID_KEY_UP &&
           cur.buttons[1][0] == HID_KEY_ENTER &&
           cur.buttons[2][0] == HID_KEY_DOWN);
    uint32_t changed;
    config_cmd_result_t r;
    const char *patch =
        "{\"config\":{\"buttons\":{\"10\":{\"single\":\"left\"},\"11\":{"
        "\"double\":\"none\"},\"9\":{\"long\":\"tab\"}}}}";
    assert(!config_cmd_apply(patch, &cur, &out, &changed, &r) &&
           changed == CFG_F_BUTTONS);
    assert(out.buttons[0][0] == HID_KEY_LEFT && !out.buttons[1][1] &&
           out.buttons[2][2] == HID_KEY_TAB);
    assert(out.buttons[1][0] == HID_KEY_ENTER &&
           out.trigger_mode == cur.trigger_mode);
    char buf[CONFIG_CMD_REPORT_MAX];
    assert(config_cmd_build_report(&out, buf, sizeof buf) > 0);
    assert(!config_cmd_apply(buf, &out, &cur, &changed, &r) && !changed);
    const char *bad[] = {"null",
                         "[]",
                         "{\"2\":{}}",
                         "{\"12\":{}}",
                         "{\"10\":1}",
                         "{\"10\":{\"hold\":\"up\"}}",
                         "{\"11\":{\"double\":5}}",
                         "{\"9\":{\"single\":\"down\",\"long\":\"unknown\"}}"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        snprintf(buf, sizeof buf, "{\"config\":{\"buttons\":%s}}", bad[i]);
        app_config_t before = cur;
        assert(config_cmd_apply(buf, &cur, &cur, &changed, &r) < 0 &&
               !memcmp(&before, &cur, sizeof cur));
    }
    const char *actions[] = {"none",   "up",   "down",  "left",    "right",
                             "enter",  "tab",  "space", "escape",  "backspace",
                             "delete", "home", "end",   "page_up", "page_down"};
    for (unsigned n = 0; n < sizeof actions / sizeof *actions; n++) {
        uint8_t code;
        assert(!button_action_parse(actions[n], &code));
        assert(!strcmp(button_action_name(code), actions[n]));
    }
    assert(config_cmd_build_report(&cur, buf, 32) < 0);
    assert(config_cmd_changed_fields(CFG_F_BUTTONS, buf, sizeof buf) > 0 &&
           !strcmp(buf, "buttons"));
    cur.buttons[0][1] = 255;
    assert(app_config_validate(&cur) < 0);
}
int main(void) {
    gestures();
    chords();
    mappings();
    return 0;
}
