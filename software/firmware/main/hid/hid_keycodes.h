#pragma once

/* HID usage IDs and modifier bit values shared by the keymap, the voice
 * command engine, and the BLE report sender. Keep keycodes in the keyboard
 * usage range (0x04..0x65). */

/* Modifier byte bits (report byte 0). */
#define HID_MOD_LEFT_CTRL 0x01
#define HID_MOD_LEFT_SHIFT 0x02
#define HID_MOD_LEFT_ALT 0x04
#define HID_MOD_LEFT_GUI 0x08

/* Keycodes (usage IDs). */
#define HID_KEY_A 0x04
#define HID_KEY_1 0x1E
#define HID_KEY_0 0x27
#define HID_KEY_ENTER 0x28
#define HID_KEY_ESCAPE 0x29
#define HID_KEY_BACKSPACE 0x2A
#define HID_KEY_TAB 0x2B
#define HID_KEY_SPACE 0x2C
#define HID_KEY_MINUS 0x2D
#define HID_KEY_APOSTROPHE 0x34
#define HID_KEY_PERIOD 0x37
#define HID_KEY_SLASH 0x38
#define HID_KEY_SEMICOLON 0x33
#define HID_KEY_F2 0x3B
#define HID_KEY_HOME 0x4A
#define HID_KEY_PAGE_UP 0x4B
#define HID_KEY_DELETE 0x4C
#define HID_KEY_END 0x4D
#define HID_KEY_PAGE_DOWN 0x4E
#define HID_KEY_RIGHT 0x4F
#define HID_KEY_LEFT 0x50
#define HID_KEY_DOWN 0x51
#define HID_KEY_UP 0x52
#define HID_KEY_R 0x15

/* Synthetic "hold" marker emitted as a pause between keystrokes. */
#define HID_MOD_PAUSE 0xFF
#define HID_KEY_PAUSE 0xFF
