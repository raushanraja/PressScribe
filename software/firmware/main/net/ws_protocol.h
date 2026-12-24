#pragma once

#include <stddef.h>

typedef enum {
    WS_CONTROL_SESSION_START = 0,
    WS_CONTROL_SESSION_STOP,
    WS_CONTROL_UTTERANCE_START,
    WS_CONTROL_UTTERANCE_END,
} ws_control_t;

typedef enum {
    WS_EVT_CONNECTED = 0,
    WS_EVT_DISCONNECTED,
    WS_EVT_VOICE_START,
    WS_EVT_UTTERANCE_END,
    WS_EVT_FINAL,
    WS_EVT_DROPPED,
    WS_EVT_ERROR,
    WS_EVT_CONFIG_SET,
    WS_EVT_CONFIG_GET,
    WS_EVT_LOG_GET,
    WS_EVT_VERSION_GET,
    WS_EVT_UNKNOWN,
} ws_event_t;

/* Max length of the version string carried in a version_report (the
 * compile-time FIRMWARE_VERSION). */
#define WS_VERSION_MAX 128
/* Worst case: escaped version ~2x, plus the JSON wrapper. */
#define WS_VERSION_REPORT_MAX (WS_VERSION_MAX * 2 + 64)

const char *ws_control_name(ws_control_t control);
ws_event_t ws_event_from_name(const char *name);
const char *ws_event_name(ws_event_t event);

/* Builds {"type":"version_report","version":"<escaped FIRMWARE_VERSION>"}.
 * Returns bytes written excluding the NUL, or 0 when the frame does not
 * fit. */
size_t ws_build_version_report(char *buf, size_t size);
