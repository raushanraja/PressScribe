#include <assert.h>
#include <string.h>

#include "ws_url.h"

int main(void) {
    char out[160];

    assert(ws_url_from_base("http://192.0.2.50:8790", out, sizeof out) == 0);
    assert(strcmp(out, "ws://192.0.2.50:8790/ws/stream") == 0);

    assert(ws_url_from_base("http://192.0.2.50:8790/", out, sizeof out) == 0);
    assert(strcmp(out, "ws://192.0.2.50:8790/ws/stream") == 0);

    assert(ws_url_from_base("192.0.2.50:8790", out, sizeof out) == 0);
    assert(strcmp(out, "ws://192.0.2.50:8790/ws/stream") == 0);

    /* ws:// input is accepted */
    assert(ws_url_from_base("ws://192.0.2.50:8790", out, sizeof out) == 0);
    assert(strcmp(out, "ws://192.0.2.50:8790/ws/stream") == 0);

    /* unrecognized schemes are rejected */
    assert(ws_url_from_base("https://192.0.2.50:8790", out, sizeof out) == -1);

    /* too-small output buffer */
    assert(ws_url_from_base("http://192.0.2.50:8790", out, 10) == -1);

    /* empty / NULL */
    assert(ws_url_from_base("", out, sizeof out) == -1);
    assert(ws_url_from_base(NULL, out, sizeof out) == -1);
    return 0;
}
