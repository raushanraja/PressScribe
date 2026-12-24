#pragma once

#include <stddef.h>
#include <stdint.h>

/* Persistent event log: short single-line entries appended to a LittleFS
 * file on the "logfs" partition (see partitions.csv). The pure core below
 * is host-testable; the storage half is ESP_PLATFORM-only.
 *
 * Line format: [<uptime_ms>|<boot#>] <EVENT> <detail>\n
 * e.g. [12345|3] BOOT wake=deep_sleep
 *      [13001|3] WS SENT session_start
 *      [13002|3] WS RECV final text="hello world"
 */

#define DEVICE_LOG_LINE_MAX 128  /* per-entry cap (detail truncated to fit) */
#define DEVICE_LOG_RAM_ENTRIES 64 /* RAM-ring fallback capacity */
#define DEVICE_LOG_CAP_BYTES (128 * 1024) /* file cap; older lines are trimmed */
#define DEVICE_LOG_TAIL_BYTES 4096 /* bytes served per log_get */
#define DEVICE_LOG_SOURCE_MAX 48 /* device identity tag in pushed frames */
/* A log_push frame carries at most one tail (the same bytes log_get serves),
 * escaped to at most ~2x. */
#define DEVICE_LOG_PUSH_MAX (DEVICE_LOG_REPORT_MAX)
/* Worst case: escaped text ~2x (log lines are single-line sanitized), plus
 * the JSON wrapper. */
#define DEVICE_LOG_REPORT_MAX (DEVICE_LOG_TAIL_BYTES * 2 + 128)

/* Formats one entry into buf (NUL-terminated, always ends with '\n' when it
 * fits). The detail is sanitized to a single line. Returns the number of
 * bytes written excluding the NUL, or 0 on bad arguments. */
size_t device_log_format(char *buf, size_t size, uint64_t uptime_ms,
                         uint32_t boot_count, const char *event,
                         const char *detail);

/* Copies src into dst (NUL-terminated, cap bytes max) replacing '\r' and
 * '\n' with spaces and other control characters (< 0x20) with '?'. */
void device_log_sanitize(char *dst, size_t cap, const char *src);

/* Bounded RAM ring used when the LittleFS storage is unavailable. */
typedef struct {
    char entries[DEVICE_LOG_RAM_ENTRIES][DEVICE_LOG_LINE_MAX];
    unsigned count; /* entries stored, 0..DEVICE_LOG_RAM_ENTRIES */
    unsigned head;  /* next write slot; oldest entry when the ring is full */
} device_log_ring_t;

void device_log_ring_init(device_log_ring_t *ring);
void device_log_ring_add(device_log_ring_t *ring, const char *line);
/* Writes up to `size` bytes of the ring in chronological order into out
 * (NUL-terminated). Returns the number of bytes written. */
size_t device_log_ring_read(const device_log_ring_t *ring, char *out,
                            size_t size);

/* For a file `content` of `size` bytes, returns the byte offset of the
 * first kept line (a line boundary) such that size - offset <= cap: the
 * minimal trim that drops whole oldest lines. Returns 0 when the content
 * already fits (or no line boundary exists). */
size_t device_log_tail_offset(const char *content, size_t size, size_t cap);

/* JSON-escapes src into dst (cap bytes incl. NUL): quotes and backslashes
 * escaped, control characters as \uXXXX. Returns bytes written excluding
 * the NUL, or -1 when it does not fit. */
int device_log_json_escape(const char *src, char *dst, size_t cap);

/* Builds {"type":"log_report","log":"<escaped text>"}. Returns bytes
 * written excluding the NUL, or 0 when the frame does not fit. */
size_t device_log_build_report(char *buf, size_t size, const char *text,
                               size_t text_len);

/* Identity tag (e.g. the BLE device name) attached to pushed frames so the
 * server can tell devices apart. Pure; keeps the last call. The name is
 * sanitized to [A-Za-z0-9_.-] (others dropped, capped); empty/NULL keeps
 * the previous value. Defaults to "device". */
void device_log_set_source(const char *name);

/* Builds {"type":"log_push","device":"<source>","log":"<escaped text>"}.
 * Returns bytes written excluding the NUL, or 0 when it does not fit. */
size_t device_log_build_push(char *buf, size_t size, const char *text,
                             size_t text_len);

/* Fire-and-forget uplink for pushed frames: invoked with one complete
 * log_push frame per call. Delivery is the sender's problem — drop the
 * frame when disconnected. The callback must not call back into the log
 * (device_log_event) to avoid re-entrancy. */
typedef void (*device_log_uplink_fn)(const char *json, void *ctx);

/* Registers the uplink invoked (with a built log_push frame) for every
 * subsequently logged entry, plus by device_log_push_pending() for the
 * connect-time catch-up. Pure; NULL cb disables pushing. */
void device_log_set_uplink(device_log_uplink_fn cb, void *ctx);

/* Appends one entry: [<uptime_ms>|<boot#>] <EVENT> <detail formatted from
 * fmt>. ESP_PLATFORM: flushes stdio buffers on every write (event rate is
 * low) and falls back to the RAM ring when storage failed. LittleFS caches
 * the data in RAM — call device_log_flush() before powering down. Host
 * builds provide their own definition (e.g. a recorder in a test). */
void device_log_event(const char *event, const char *fmt, ...);

/* Commits all buffered log data to flash (LittleFS fsync). Call before deep
 * sleep or any other power-down: fflush alone only reaches the LittleFS RAM
 * cache, so a power cut could lose the last entries and corrupt the file.
 * Host builds provide their own definition (e.g. a no-op in a test). */
void device_log_flush(void);

#ifdef ESP_PLATFORM

/* Mounts LittleFS (format on failure), bumps and persists the boot counter
 * in NVS ("dictation"/"boot_count"), opens the log file, trims it to the
 * cap, and logs the BOOT event (with the wake cause). Call once after NVS
 * init. Falls back to the RAM ring when storage is unavailable. */
void device_log_init(void);

/* Fills buf with the log text served by log_get: the tail of the log file
 * (up to DEVICE_LOG_TAIL_BYTES, starting at a line boundary), or — when
 * storage is unavailable — a header line noting the RAM-ring fallback
 * followed by the ring contents. Returns bytes written. */
size_t device_log_read_tail(char *buf, size_t size);

/* Pushes everything the server may have missed while disconnected: reads
 * the same tail log_get serves and uplinks it as one log_push frame.
 * Call when the WS connection comes up; the server dedupes re-sent lines.
 * No-op when no uplink is registered or the frame does not fit. */
void device_log_push_pending(void);

#endif /* ESP_PLATFORM */
