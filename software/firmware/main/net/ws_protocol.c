#include "ws_protocol.h"

#include <string.h>

#include "device_log.h"
#include "firmware_version.h"

const char *ws_control_name(ws_control_t control) {
    switch (control) {
    case WS_CONTROL_SESSION_START:
        return "session_start";
    case WS_CONTROL_SESSION_STOP:
        return "session_stop";
    case WS_CONTROL_UTTERANCE_START:
        return "utterance_start";
    case WS_CONTROL_UTTERANCE_END:
        return "utterance_end";
    default:
        return NULL;
    }
}

ws_event_t ws_event_from_name(const char *name) {
    if (name == NULL) {
        return WS_EVT_UNKNOWN;
    }
    if (strcmp(name, "connected") == 0) {
        return WS_EVT_CONNECTED;
    }
    if (strcmp(name, "disconnected") == 0) {
        return WS_EVT_DISCONNECTED;
    }
    if (strcmp(name, "voice_start") == 0) {
        return WS_EVT_VOICE_START;
    }
    if (strcmp(name, "utterance_end") == 0) {
        return WS_EVT_UTTERANCE_END;
    }
    if (strcmp(name, "final") == 0) {
        return WS_EVT_FINAL;
    }
    if (strcmp(name, "dropped") == 0) {
        return WS_EVT_DROPPED;
    }
    if (strcmp(name, "error") == 0) {
        return WS_EVT_ERROR;
    }
    if (strcmp(name, "config_set") == 0) {
        return WS_EVT_CONFIG_SET;
    }
    if (strcmp(name, "config_get") == 0) {
        return WS_EVT_CONFIG_GET;
    }
    if (strcmp(name, "log_get") == 0) {
        return WS_EVT_LOG_GET;
    }
    if (strcmp(name, "version_get") == 0) {
        return WS_EVT_VERSION_GET;
    }
    return WS_EVT_UNKNOWN;
}

const char *ws_event_name(ws_event_t event) {
    switch (event) {
    case WS_EVT_CONNECTED:
        return "connected";
    case WS_EVT_DISCONNECTED:
        return "disconnected";
    case WS_EVT_VOICE_START:
        return "voice_start";
    case WS_EVT_UTTERANCE_END:
        return "utterance_end";
    case WS_EVT_FINAL:
        return "final";
    case WS_EVT_DROPPED:
        return "dropped";
    case WS_EVT_ERROR:
        return "error";
    case WS_EVT_CONFIG_SET:
        return "config_set";
    case WS_EVT_CONFIG_GET:
        return "config_get";
    case WS_EVT_LOG_GET:
        return "log_get";
    case WS_EVT_VERSION_GET:
        return "version_get";
    default:
        return "unknown";
    }
}

size_t ws_build_version_report(char *buf, size_t size) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    const char prefix[] = "{\"type\":\"version_report\",\"version\":\"";
    const char suffix[] = "\"}";
    size_t n = 0;
    if (sizeof prefix - 1 >= size) {
        return 0;
    }
    memcpy(buf, prefix, sizeof prefix - 1);
    n += sizeof prefix - 1;
    char escaped[WS_VERSION_MAX * 2 + 1];
    int esc_len = device_log_json_escape(FIRMWARE_VERSION, escaped,
                                         sizeof escaped);
    if (esc_len < 0 || (size_t)esc_len > size - n - (sizeof suffix - 1)) {
        return 0;
    }
    memcpy(buf + n, escaped, (size_t)esc_len);
    n += (size_t)esc_len;
    memcpy(buf + n, suffix, sizeof suffix - 1);
    n += sizeof suffix - 1;
    buf[n] = '\0';
    return n;
}
