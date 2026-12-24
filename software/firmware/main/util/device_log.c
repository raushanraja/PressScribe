#include "device_log.h"
#include "firmware_version.h"
#include "json_escape.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM

#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "nvs.h"

#include <unistd.h>

static const char *TAG = "devlog";

#define LOG_NVS_NS "dictation"
#define LOG_NVS_KEY "boot_count"
#define LOG_BASE_PATH "/log"
#define LOG_PATH "/log/device.log"

static FILE *s_file;
static device_log_ring_t s_ring;
static bool s_storage_ok;
static uint32_t s_boot_count;

#endif /* ESP_PLATFORM */

/* ---------------------------- pure core ---------------------------- */

void device_log_sanitize(char *dst, size_t cap, const char *src) {
    if (dst == NULL || cap == 0) {
        return;
    }
    size_t i = 0;
    if (src != NULL) {
        while (src[i] != '\0' && i + 1 < cap) {
            unsigned char ch = (unsigned char)src[i];
            if (ch == '\r' || ch == '\n') {
                dst[i] = ' ';
            } else if (ch < 0x20) {
                dst[i] = '?';
            } else {
                dst[i] = (char)ch;
            }
            ++i;
        }
    }
    dst[i] = '\0';
}

size_t device_log_format(char *buf, size_t size, uint64_t uptime_ms,
                         uint32_t boot_count, const char *event,
                         const char *detail) {
    if (buf == NULL || size == 0 || event == NULL) {
        return 0;
    }
    char line[DEVICE_LOG_LINE_MAX + 2];
    int n = snprintf(line, sizeof line, "[%llu|%u] %s",
                     (unsigned long long)uptime_ms, (unsigned)boot_count,
                     event);
    if (n < 0) {
        return 0;
    }
    if (detail != NULL && detail[0] != '\0') {
        char detail_san[DEVICE_LOG_LINE_MAX];
        device_log_sanitize(detail_san, sizeof detail_san, detail);
        int more = snprintf(line + n, sizeof line - (size_t)n, " %s",
                            detail_san);
        if (more > 0) {
            n += more;
        }
    }
    int nl = snprintf(line + n, sizeof line - (size_t)n, "\n");
    if (nl > 0) {
        n += nl;
    }
    size_t len = (size_t)n;
    if (len >= size) {
        len = size - 1;
    }
    memcpy(buf, line, len);
    buf[len] = '\0';
    return len;
}

void device_log_ring_init(device_log_ring_t *ring) {
    if (ring == NULL) {
        return;
    }
    memset(ring, 0, sizeof *ring);
}

void device_log_ring_add(device_log_ring_t *ring, const char *line) {
    if (ring == NULL || line == NULL) {
        return;
    }
    char *slot = ring->entries[ring->head];
    size_t cap = sizeof ring->entries[0];
    strncpy(slot, line, cap - 1);
    slot[cap - 1] = '\0';
    ring->head = (ring->head + 1) % DEVICE_LOG_RAM_ENTRIES;
    if (ring->count < DEVICE_LOG_RAM_ENTRIES) {
        ++ring->count;
    }
}

size_t device_log_ring_read(const device_log_ring_t *ring, char *out,
                            size_t size) {
    if (ring == NULL || out == NULL || size == 0) {
        return 0;
    }
    size_t written = 0;
    unsigned start = ring->count < DEVICE_LOG_RAM_ENTRIES ? 0 : ring->head;
    for (unsigned i = 0; i < ring->count; ++i) {
        const char *line = ring->entries[(start + i) % DEVICE_LOG_RAM_ENTRIES];
        size_t len = strlen(line);
        if (written + len + 1 > size) {
            break;
        }
        memcpy(out + written, line, len);
        written += len;
    }
    out[written] = '\0';
    return written;
}

size_t device_log_tail_offset(const char *content, size_t size, size_t cap) {
    if (content == NULL || size <= cap) {
        return 0;
    }
    size_t keep = size - cap; /* at least this many bytes must go */
    size_t i = keep;
    while (i < size && content[i] != '\n') {
        ++i;
    }
    if (i == size) {
        return keep; /* no boundary: drop a partial line */
    }
    return i + 1;
}

int device_log_json_escape(const char *src, char *dst, size_t cap) {
    if (src == NULL || dst == NULL || cap == 0) {
        return -1;
    }
    char *out = dst;
    char *end = dst + cap;
    if (json_escape_into(src, &out, end) != 0) {
        return -1;
    }
    *out = '\0';
    return (int)(out - dst);
}

size_t device_log_build_report(char *buf, size_t size, const char *text,
                               size_t text_len) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    const char prefix[] = "{\"type\":\"log_report\",\"log\":\"";
    const char suffix[] = "\"}";
    size_t n = 0;
    if (sizeof prefix - 1 >= size) {
        return 0;
    }
    memcpy(buf, prefix, sizeof prefix - 1);
    n += sizeof prefix - 1;
    char *escaped = NULL;
    if (text_len > 0) {
        size_t esc_cap = size - n - (sizeof suffix - 1);
        escaped = malloc(esc_cap + 1);
        if (escaped == NULL) {
            return 0;
        }
        /* Escape only the given text_len bytes (text may be a non-NUL
         * terminated slice). */
        char *tmp = malloc(text_len + 1);
        if (tmp == NULL) {
            free(escaped);
            return 0;
        }
        memcpy(tmp, text, text_len);
        tmp[text_len] = '\0';
        int esc_len = device_log_json_escape(tmp, escaped, esc_cap + 1);
        free(tmp);
        if (esc_len < 0) {
            free(escaped);
            return 0;
        }
        memcpy(buf + n, escaped, (size_t)esc_len);
        n += (size_t)esc_len;
        free(escaped);
    }
    if (n + (sizeof suffix - 1) >= size) {
        return 0;
    }
    memcpy(buf + n, suffix, sizeof suffix - 1);
    n += sizeof suffix - 1;
    buf[n] = '\0';
    return n;
}

static char s_source[DEVICE_LOG_SOURCE_MAX] = "device";
static device_log_uplink_fn s_uplink_cb;
static void *s_uplink_ctx;

void device_log_set_source(const char *name) {
    if (name == NULL) {
        return;
    }
    char clean[DEVICE_LOG_SOURCE_MAX];
    size_t out = 0;
    for (const char *p = name; *p != '\0' && out + 1 < sizeof clean; ++p) {
        char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') {
            clean[out++] = c;
        }
    }
    if (out == 0) {
        return; /* empty after sanitize: keep the previous value */
    }
    clean[out] = '\0';
    memcpy(s_source, clean, out + 1);
}

void device_log_set_uplink(device_log_uplink_fn cb, void *ctx) {
    s_uplink_cb = cb;
    s_uplink_ctx = ctx;
}

size_t device_log_build_push(char *buf, size_t size, const char *text,
                             size_t text_len) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    const char prefix[] = "{\"type\":\"log_push\",\"device\":\"";
    const char middle[] = "\",\"log\":\"";
    const char suffix[] = "\"}";
    size_t src_len = strlen(s_source);
    if (sizeof prefix - 1 + src_len + sizeof middle - 1 >= size) {
        return 0;
    }
    size_t n = 0;
    memcpy(buf, prefix, sizeof prefix - 1);
    n += sizeof prefix - 1;
    memcpy(buf + n, s_source, src_len);
    n += src_len;
    memcpy(buf + n, middle, sizeof middle - 1);
    n += sizeof middle - 1;
    char *escaped = NULL;
    if (text_len > 0) {
        size_t esc_cap = size - n - (sizeof suffix - 1);
        escaped = malloc(esc_cap + 1);
        if (escaped == NULL) {
            return 0;
        }
        /* Escape only the given text_len bytes (text may be a non-NUL
         * terminated slice). */
        char *tmp = malloc(text_len + 1);
        if (tmp == NULL) {
            free(escaped);
            return 0;
        }
        memcpy(tmp, text, text_len);
        tmp[text_len] = '\0';
        int esc_len = device_log_json_escape(tmp, escaped, esc_cap + 1);
        free(tmp);
        if (esc_len < 0) {
            free(escaped);
            return 0;
        }
        memcpy(buf + n, escaped, (size_t)esc_len);
        n += (size_t)esc_len;
        free(escaped);
    }
    if (n + (sizeof suffix - 1) >= size) {
        return 0;
    }
    memcpy(buf + n, suffix, sizeof suffix - 1);
    n += sizeof suffix - 1;
    buf[n] = '\0';
    return n;
}

#ifdef ESP_PLATFORM

static const char *wake_cause_name(void) {
    /* No wakeup source is armed (reset/power-cycle only), so the cause is
     * always "normal"; anything else indicates an unexpected wake. */
    return esp_sleep_get_wakeup_causes() == 0 ? "normal" : "other";
}

/* Rewrites the file keeping only the tail within DEVICE_LOG_CAP_BYTES.
 * Runs after an append pushed the file over the cap (size <= cap + one
 * line, so the whole file fits in RAM). */
static void trim_file(void) {
    if (s_file == NULL) {
        return;
    }
    if (fseek(s_file, 0, SEEK_END) != 0) {
        return;
    }
    long size = ftell(s_file);
    if (size <= (long)DEVICE_LOG_CAP_BYTES) {
        return;
    }
    char *content = malloc((size_t)size + 1);
    if (content == NULL) {
        ESP_LOGW(TAG, "trim: no memory (%ld bytes)", size);
        return;
    }
    rewind(s_file);
    size_t got = fread(content, 1, (size_t)size, s_file);
    size_t start = device_log_tail_offset(content, got, DEVICE_LOG_CAP_BYTES);
    fclose(s_file);
    s_file = fopen(LOG_PATH, "w");
    if (s_file == NULL) {
        ESP_LOGE(TAG, "trim: reopen failed — logging disabled");
        free(content);
        return;
    }
    if (start < got &&
        fwrite(content + start, 1, got - start, s_file) != got - start) {
        ESP_LOGE(TAG, "trim: rewrite failed");
    }
    fflush(s_file);
    fclose(s_file);
    s_file = fopen(LOG_PATH, "a+");
    if (s_file == NULL) {
        ESP_LOGE(TAG, "trim: reopen append failed — logging disabled");
    }
    free(content);
}

static size_t read_file_tail(char *buf, size_t size) {
    if (s_file == NULL) {
        return 0;
    }
    /* A freshly opened stream starts at offset 0 (fopen "a+"), so size the
     * file with an explicit seek rather than trusting the current offset. */
    if (fseek(s_file, 0, SEEK_END) != 0) {
        return 0;
    }
    long fsize = ftell(s_file);
    if (fsize <= 0) {
        return 0;
    }
    if ((size_t)fsize <= size) {
        rewind(s_file);
        return fread(buf, 1, (size_t)fsize, s_file);
    }
    /* Read the last `size` bytes, then skip the partial first line. */
    size_t want = size;
    if (fseek(s_file, -((long)want), SEEK_END) != 0) {
        return 0;
    }
    size_t got = fread(buf, 1, want, s_file);
    size_t skip = 0;
    while (skip < got && buf[skip] != '\n') {
        ++skip;
    }
    if (skip < got) {
        memmove(buf, buf + skip + 1, got - skip - 1);
        return got - skip - 1;
    }
    return got; /* single over-long line: return the partial tail */
}

void device_log_init(void) {
    device_log_ring_init(&s_ring);
    nvs_handle_t handle;
    if (nvs_open(LOG_NVS_NS, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_get_u32(handle, LOG_NVS_KEY, &s_boot_count);
        ++s_boot_count;
        nvs_set_u32(handle, LOG_NVS_KEY, s_boot_count);
        nvs_commit(handle);
        nvs_close(handle);
    }

    esp_vfs_littlefs_conf_t conf = {
        .base_path = LOG_BASE_PATH,
        .partition_label = "logfs",
        .format_if_mount_failed = true,
        .dont_mount = false,
    };
    if (esp_vfs_littlefs_register(&conf) != ESP_OK) {
        ESP_LOGE(TAG, "littlefs mount failed — RAM ring fallback");
        s_storage_ok = false;
    } else {
        /* "a+": appends still land at EOF (O_APPEND), but the tail reader
         * and the trim pass can fread the file. A plain "a" stream is
         * write-only, and newlib refuses reads on it (EBADF). */
        s_file = fopen(LOG_PATH, "a+");
        if (s_file == NULL) {
            ESP_LOGE(TAG, "open %s failed — RAM ring fallback", LOG_PATH);
            s_storage_ok = false;
        } else {
            s_storage_ok = true;
            trim_file();
        }
    }
    device_log_event("BOOT", "wake=%s v=%s", wake_cause_name(),
                     FIRMWARE_VERSION);
}

/* Builds one log_push frame for a single entry line and hands it to the
 * uplink. Best-effort: an oversized line is dropped, never truncated
 * mid-frame (truncated JSON would poison the server parse). */
static void uplink_emit(const char *line) {
    device_log_uplink_fn cb = s_uplink_cb;
    if (cb == NULL || line == NULL) {
        return;
    }
    /* Escaped worst case is ~2x (lines are sanitized single-line, so only
     * quotes and backslashes expand) plus the JSON wrapper. */
    char frame[DEVICE_LOG_LINE_MAX * 2 + 64];
    if (device_log_build_push(frame, sizeof frame, line, strlen(line)) == 0) {
        return;
    }
    cb(frame, s_uplink_ctx);
}

void device_log_event(const char *event, const char *fmt, ...) {
    if (event == NULL) {
        return;
    }
    char detail[DEVICE_LOG_LINE_MAX];
    if (fmt != NULL) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(detail, sizeof detail, fmt, ap);
        va_end(ap);
    } else {
        detail[0] = '\0';
    }
    char line[DEVICE_LOG_LINE_MAX + 2];
    size_t n = device_log_format(line, sizeof line,
                                 (uint64_t)(esp_timer_get_time() / 1000),
                                 s_boot_count, event, detail);
    if (n == 0) {
        return;
    }
    if (s_storage_ok && s_file != NULL) {
        if (fwrite(line, 1, n, s_file) == n) {
            fflush(s_file);
            trim_file();
        } else {
            ESP_LOGE(TAG, "write failed — switching to RAM ring");
            s_storage_ok = false;
            device_log_ring_add(&s_ring, line);
        }
    } else {
        device_log_ring_add(&s_ring, line);
    }
    /* Live action uplink: the server sees every entry as it happens (when
     * connected). The frame carries its own copy — no storage dependency. */
    uplink_emit(line);
}

void device_log_flush(void) {
    if (!s_storage_ok || s_file == NULL) {
        return;
    }
    if (fflush(s_file) != 0 || fsync(fileno(s_file)) != 0) {
        ESP_LOGE(TAG, "fsync failed — last entries may be lost");
    }
}

void device_log_push_pending(void) {
    if (s_uplink_cb == NULL) {
        return;
    }
    /* Same bytes log_get serves, as one frame queued to the sender like the
     * acks. Heap-sized: ~12 KB total is too much for the WS event task's
     * stack, and the sender queue takes a single frame anyway. */
    char *tail = malloc(DEVICE_LOG_TAIL_BYTES);
    char *frame = malloc(DEVICE_LOG_PUSH_MAX);
    if (tail == NULL || frame == NULL) {
        free(tail);
        free(frame);
        return;
    }
    size_t tail_len = device_log_read_tail(tail, DEVICE_LOG_TAIL_BYTES);
    if (tail_len > 0 &&
        device_log_build_push(frame, DEVICE_LOG_PUSH_MAX, tail, tail_len) >
            0) {
        s_uplink_cb(frame, s_uplink_ctx);
    }
    free(tail);
    free(frame);
}

size_t device_log_read_tail(char *buf, size_t size) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    if (s_storage_ok && s_file != NULL) {
        return read_file_tail(buf, size);
    }
    /* RAM fallback: note the loss, then dump the ring. */
    int header = snprintf(buf, size,
                          "# storage unavailable — RAM ring (%u entries; "
                          "lost on reboot)\n",
                          s_ring.count);
    if (header < 0 || (size_t)header >= size) {
        return 0;
    }
    size_t written = (size_t)header;
    size_t rest = size - written;
    if (rest > 0) {
        written += device_log_ring_read(&s_ring, buf + written, rest);
    }
    return written;
}

#endif /* ESP_PLATFORM */
