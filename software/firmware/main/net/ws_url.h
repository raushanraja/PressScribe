#pragma once

#include <stddef.h>

/* Buffer size for a built ws:// URL: worst case from a 128-char base
 * URL is 143 bytes plus NUL, so 160 gives callers a safe fixed size. */
#define WS_URL_MAX_LEN 160

/* Build ws://<host:port>/ws/stream from a parakeet base URL. Accepted
 * input forms: "http://host:port", "ws://host:port", or bare
 * "host:port", each with optional trailing slashes. Any path after
 * host:port is preserved verbatim
 * ("http://h:p/api" -> "ws://h:p/api/ws/stream"). Unrecognized schemes
 * (e.g. "https://") are rejected.
 * Returns 0 on success, -1 on NULL/empty input, unrecognized scheme,
 * or too-small buffer. */
int ws_url_from_base(const char *base_url, char *out, size_t out_cap);
