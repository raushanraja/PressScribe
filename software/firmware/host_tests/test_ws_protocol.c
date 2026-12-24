#include <assert.h>
#include <ctype.h>
#include <string.h>

#include "firmware_version.h"
#include "ws_protocol.h"

static void test_version_string_format(void) {
    /* git-describe-ish: printable, starts alnum, then [A-Za-z0-9._+/-]
     * (the fallback "unknown" passes too). */
    size_t n = strlen(FIRMWARE_VERSION);
    assert(n > 0 && n <= WS_VERSION_MAX);
    for (size_t i = 0; i < n; ++i) {
        char c = FIRMWARE_VERSION[i];
        assert(isalnum((unsigned char)c) || c == '.' || c == '_' ||
               c == '+' || c == '-' || c == '/');
    }
    assert(isalnum((unsigned char)FIRMWARE_VERSION[0]));
}

static void test_build_version_report(void) {
    char buf[WS_VERSION_REPORT_MAX];
    size_t n = ws_build_version_report(buf, sizeof buf);
    assert(n > 0);
    assert(strncmp(buf, "{\"type\":\"version_report\",\"version\":\"",
                   strlen("{\"type\":\"version_report\",\"version\":\"")) ==
           0);
    assert(strstr(buf, FIRMWARE_VERSION) != NULL);
    assert(strcmp(buf + n - 2, "\"}") == 0);
    assert(buf[n] == '\0');
    assert(ws_build_version_report(NULL, sizeof buf) == 0);
    assert(ws_build_version_report(buf, 0) == 0);
    char small[8];
    assert(ws_build_version_report(small, sizeof small) == 0);
}

int main(void) {
    assert(strcmp(ws_control_name(WS_CONTROL_SESSION_START), "session_start") == 0);
    assert(strcmp(ws_control_name(WS_CONTROL_UTTERANCE_END), "utterance_end") == 0);
    assert(ws_event_from_name("final") == WS_EVT_FINAL);
    assert(ws_event_from_name("error") == WS_EVT_ERROR);
    assert(ws_event_from_name("config_set") == WS_EVT_CONFIG_SET);
    assert(strcmp(ws_event_name(WS_EVT_CONFIG_SET), "config_set") == 0);
    assert(ws_event_from_name("config_get") == WS_EVT_CONFIG_GET);
    assert(strcmp(ws_event_name(WS_EVT_CONFIG_GET), "config_get") == 0);
    assert(ws_event_from_name("log_get") == WS_EVT_LOG_GET);
    assert(strcmp(ws_event_name(WS_EVT_LOG_GET), "log_get") == 0);
    assert(ws_event_from_name("version_get") == WS_EVT_VERSION_GET);
    assert(strcmp(ws_event_name(WS_EVT_VERSION_GET), "version_get") == 0);
    assert(ws_event_from_name("bogus") == WS_EVT_UNKNOWN);
    test_version_string_format();
    test_build_version_report();
    return 0;
}
