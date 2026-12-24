#include "ws_url.h"

#include <stdio.h>
#include <string.h>

int ws_url_from_base(const char *base_url, char *out, size_t out_cap) {
    if (base_url == NULL || out == NULL || out_cap == 0 ||
        base_url[0] == '\0') {
        return -1;
    }
    const char *host = base_url;
    if (strncmp(host, "http://", 7) == 0) {
        host += 7;
    } else if (strncmp(host, "ws://", 5) == 0) {
        host += 5;
    }
    if (strstr(host, "://") != NULL) {
        return -1;
    }
    size_t host_len = strlen(host);
    while (host_len > 0 && host[host_len - 1] == '/') {
        --host_len;
    }
    if (host_len == 0) {
        return -1;
    }
    int n = snprintf(out, out_cap, "ws://%.*s/ws/stream", (int)host_len, host);
    if (n < 0 || (size_t)n >= out_cap) {
        return -1;
    }
    return 0;
}
