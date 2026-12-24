#include <assert.h>
#include <string.h>

#include "hid_keycodes.h"
#include "voice_commands.h"

typedef struct {
    hid_key_t keys[256];
    int n;
} rec_t;

static void rec_emit(hid_key_t key, void *ctx) {
    rec_t *r = (rec_t *)ctx;
    if (r->n < 256) {
        r->keys[r->n++] = key;
    }
}

static void test_extract_os_change(void) {
    os_type_t os = OS_LINUX;

    assert(voice_commands_extract_os_change(
               "change operating system to windows.", &os) == 1);
    assert(os == OS_WINDOWS);
    assert(voice_commands_extract_os_change("switch to mac", &os) == 1);
    assert(os == OS_MACOS);
    assert(voice_commands_extract_os_change("change os to linux", &os) == 1);
    assert(os == OS_LINUX);
    assert(voice_commands_extract_os_change("SET OS TO macos!", &os) == 1);
    assert(os == OS_MACOS);
    assert(voice_commands_extract_os_change("switch to windows", &os) == 1);
    assert(os == OS_WINDOWS);

    /* not an OS command */
    assert(voice_commands_extract_os_change("open gmail", &os) == 0);
    assert(voice_commands_extract_os_change("change to mars", &os) == 0);
    assert(voice_commands_extract_os_change("", &os) == 0);
    assert(voice_commands_extract_os_change(NULL, &os) == 0);
    assert(voice_commands_extract_os_change("change to", &os) == 0);
}

static void test_type_plain_text(void) {
    rec_t r;
    memset(&r, 0, sizeof r);
    assert(voice_commands_type("hello", rec_emit, &r) == 5);
    assert(r.n == 5);
    assert(r.keys[0].keycode == HID_KEY_A + ('h' - 'a'));
}

static void test_type_key_command(void) {
    rec_t r;
    memset(&r, 0, sizeof r);
    assert(voice_commands_type("enter", rec_emit, &r) == 1);
    assert(r.n == 1);
    assert(r.keys[0].modifier == 0);
    assert(r.keys[0].keycode == HID_KEY_ENTER);
}

static void test_type_sequence_command(void) {
    rec_t r;
    memset(&r, 0, sizeof r);
    assert(voice_commands_type("clear input", rec_emit, &r) == 1);
    assert(r.n == 2);
    assert(r.keys[0].modifier == HID_MOD_LEFT_CTRL);
    assert(r.keys[0].keycode == HID_KEY_A);
    assert(r.keys[1].keycode == HID_KEY_BACKSPACE);
}

int main(void) {
    test_extract_os_change();
    test_type_plain_text();
    test_type_key_command();
    test_type_sequence_command();
    return 0;
}
