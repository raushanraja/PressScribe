#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "device_log.h"

static void test_format_basic(void) {
    char buf[DEVICE_LOG_LINE_MAX + 4];
    size_t n = device_log_format(buf, sizeof buf, 12345, 3, "BOOT",
                                 "wake=deep_sleep");
    assert(strcmp(buf, "[12345|3] BOOT wake=deep_sleep\n") == 0);
    assert(n == strlen(buf));
}

static void test_format_no_detail(void) {
    char buf[DEVICE_LOG_LINE_MAX + 4];
    size_t n = device_log_format(buf, sizeof buf, 1, 2, "WS CONNECTED", NULL);
    assert(n > 0);
    assert(strcmp(buf, "[1|2] WS CONNECTED\n") == 0);
}

static void test_format_empty_detail(void) {
    char buf[DEVICE_LOG_LINE_MAX + 4];
    size_t n = device_log_format(buf, sizeof buf, 7, 1, "SLEEP_ENTER", "");
    assert(strcmp(buf, "[7|1] SLEEP_ENTER\n") == 0);
    assert(n == strlen(buf));
}

static void test_format_sanitizes_detail(void) {
    char buf[DEVICE_LOG_LINE_MAX + 4];
    size_t n = device_log_format(buf, sizeof buf, 5, 1, "WS RECV",
                                 "final text=\"line1\nline2\"");
    assert(n > 0);
    assert(strcmp(buf, "[5|1] WS RECV final text=\"line1 line2\"\n") == 0);
    n = device_log_format(buf, sizeof buf, 5, 1, "WS RECV", "a\x1" "b");
    assert(strcmp(buf, "[5|1] WS RECV a?b\n") == 0);
}

static void test_format_truncates(void) {
    char buf[32];
    size_t n = device_log_format(buf, sizeof buf, 1234567890123ULL, 999,
                                 "WS RECV", "final text=\"a very long ...\"");
    assert(n == 31);
    assert(buf[n] == '\0');
    assert(strncmp(buf, "[1234567890123|999] WS RECV", 27) == 0);
}

static void test_format_bad_args(void) {
    char buf[64];
    assert(device_log_format(NULL, sizeof buf, 1, 1, "E", NULL) == 0);
    assert(device_log_format(buf, 0, 1, 1, "E", NULL) == 0);
    assert(device_log_format(buf, sizeof buf, 1, 1, NULL, NULL) == 0);
}

static void test_sanitize(void) {
    char dst[64];
    device_log_sanitize(dst, sizeof dst, "a\rb\nc");
    assert(strcmp(dst, "a b c") == 0);
    device_log_sanitize(dst, sizeof dst, "x\x01y\x1fz");
    assert(strcmp(dst, "x?y?z") == 0);
    device_log_sanitize(dst, sizeof dst, NULL);
    assert(strcmp(dst, "") == 0);
}

static void test_ring_basic(void) {
    device_log_ring_t ring;
    device_log_ring_init(&ring);
    device_log_ring_add(&ring, "a\n");
    device_log_ring_add(&ring, "b\n");
    device_log_ring_add(&ring, "c\n");
    char out[256];
    size_t n = device_log_ring_read(&ring, out, sizeof out);
    assert(n > 0);
    assert(strcmp(out, "a\nb\nc\n") == 0);
    assert(n == strlen(out));
}

static void test_ring_overwrites_oldest(void) {
    device_log_ring_t ring;
    device_log_ring_init(&ring);
    for (int i = 0; i < DEVICE_LOG_RAM_ENTRIES + 6; ++i) {
        char line[32];
        snprintf(line, sizeof line, "line %d\n", i);
        device_log_ring_add(&ring, line);
    }
    char out[DEVICE_LOG_RAM_ENTRIES * DEVICE_LOG_LINE_MAX];
    size_t n = device_log_ring_read(&ring, out, sizeof out);
    assert(n > 0);
    assert(strncmp(out, "line 6\n", 7) == 0);
    assert(strstr(out, "line 0\n") == NULL);
    assert(strstr(out, "line 69\n") != NULL);
}

static void test_ring_read_truncates(void) {
    device_log_ring_t ring;
    device_log_ring_init(&ring);
    device_log_ring_add(&ring, "abcdef\n");
    char out[4];
    size_t n = device_log_ring_read(&ring, out, sizeof out);
    assert(n == 0);
    assert(out[0] == '\0');
}

static void test_tail_offset(void) {
    const char *content = "[1|1] A\n[2|1] B\n[3|1] C\n[4|1] D\n[5|1] E\n";
    size_t size = strlen(content);
    /* Cap 12: keep the lines from offset 32 (8 bytes) — the first line
     * boundary at or after size-cap. */
    size_t off = device_log_tail_offset(content, size, 12);
    assert(off == 32);
    assert(size - off <= 12);
    /* Cap >= size: no trim */
    assert(device_log_tail_offset(content, size, size) == 0);
    assert(device_log_tail_offset(content, size, size + 100) == 0);
    /* No line boundary: drop a partial tail */
    assert(device_log_tail_offset("no newline here", 15, 5) == 10);
    assert(device_log_tail_offset(NULL, 15, 5) == 0);
}

static void test_json_escape(void) {
    char dst[256];
    int n = device_log_json_escape("[1|1] a\"b\\c\n", dst, sizeof dst);
    assert(n > 0);
    assert(strcmp(dst, "[1|1] a\\\"b\\\\c\\n") == 0);
    n = device_log_json_escape("ctrl\x01", dst, sizeof dst);
    assert(strcmp(dst, "ctrl\\u0001") == 0);
    assert(device_log_json_escape("abc", dst, 2) == -1);
    assert(device_log_json_escape(NULL, dst, sizeof dst) == -1);
    assert(device_log_json_escape("abc", NULL, sizeof dst) == -1);
}

static void test_build_report_empty(void) {
    char buf[128];
    size_t n = device_log_build_report(buf, sizeof buf, "", 0);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"log_report\",\"log\":\"\"}") == 0);
    assert(n == strlen(buf));
}

static void test_build_report_escapes(void) {
    char buf[256];
    const char *text = "[1|1] WS RECV final text=\"hi\"\n[2|1] BOOT\n";
    size_t n = device_log_build_report(buf, sizeof buf, text, strlen(text));
    assert(n > 0);
    assert(strcmp(buf,
                  "{\"type\":\"log_report\",\"log\":\"[1|1] WS RECV final "
                  "text=\\\"hi\\\"\\n[2|1] BOOT\\n\"}") == 0);
}

static void test_build_report_too_small(void) {
    char small[8];
    assert(device_log_build_report(small, sizeof small, "abc", 3) == 0);
    assert(device_log_build_report(NULL, sizeof small, "abc", 3) == 0);
    assert(device_log_build_report(small, 0, "abc", 3) == 0);
}

static void test_build_push_shape(void) {
    char buf[256];
    device_log_set_source("KB1");
    const char *text = "[1|1] BOOT wake=timer\n";
    size_t n = device_log_build_push(buf, sizeof buf, text, strlen(text));
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"log_push\",\"device\":\"KB1\","
                       "\"log\":\"[1|1] BOOT wake=timer\\n\"}") == 0);
    assert(n == strlen(buf));
}

static void test_build_push_escapes(void) {
    char buf[256];
    device_log_set_source("d");
    size_t n = device_log_build_push(buf, sizeof buf, "a\"b\\c", 5);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"log_push\",\"device\":\"d\","
                       "\"log\":\"a\\\"b\\\\c\"}") == 0);
}

static void test_build_push_empty(void) {
    char buf[256];
    device_log_set_source("d");
    size_t n = device_log_build_push(buf, sizeof buf, "", 0);
    assert(n > 0);
    assert(strcmp(buf, "{\"type\":\"log_push\",\"device\":\"d\","
                       "\"log\":\"\"}") == 0);
}

static void test_build_push_too_small(void) {
    char small[16];
    assert(device_log_build_push(small, sizeof small, "abc", 3) == 0);
    assert(device_log_build_push(NULL, sizeof small, "abc", 3) == 0);
    assert(device_log_build_push(small, 0, "abc", 3) == 0);
}

static void test_set_source_sanitizes(void) {
    char buf[256];
    device_log_set_source("PressScribe");
    assert(device_log_build_push(buf, sizeof buf, "x", 1) > 0);
    assert(strstr(buf, "\"device\":\"PressScribe\"") != NULL);
    /* Spaces and punctuation are dropped, not escaped. */
    device_log_set_source("KB 2!..");
    assert(device_log_build_push(buf, sizeof buf, "x", 1) > 0);
    assert(strstr(buf, "\"device\":\"KB2..\"") != NULL);
    /* Empty/NULL keeps the previous value. */
    device_log_set_source("");
    device_log_set_source(NULL);
    assert(device_log_build_push(buf, sizeof buf, "x", 1) > 0);
    assert(strstr(buf, "\"device\":\"KB2..\"") != NULL);
    /* NULL uplink disables pushing without crashing. */
    device_log_set_uplink(NULL, NULL);
}

int main(void) {
    test_format_basic();
    test_format_no_detail();
    test_format_empty_detail();
    test_format_sanitizes_detail();
    test_format_truncates();
    test_format_bad_args();
    test_sanitize();
    test_ring_basic();
    test_ring_overwrites_oldest();
    test_ring_read_truncates();
    test_tail_offset();
    test_json_escape();
    test_build_report_empty();
    test_build_report_escapes();
    test_build_report_too_small();
    test_build_push_shape();
    test_build_push_escapes();
    test_build_push_empty();
    test_build_push_too_small();
    test_set_source_sanitizes();
    return 0;
}
