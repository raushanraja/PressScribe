#pragma once

#include <stdbool.h>

#include "ws_protocol.h"

typedef void (*ws_event_cb_t)(ws_event_t event, const char *text, void *ctx);

/* Creates the WS client (auto-reconnect) and the Core-1 sender task. */
int ws_transcribe_init(const char *parakeet_base_url, ws_event_cb_t cb,
                       void *ctx);

/* Markers: queued to the sender, which flushes pending audio first. */
int ws_transcribe_session_start(void);
int ws_transcribe_session_stop(void);
int ws_transcribe_utterance_start(void);
int ws_transcribe_utterance_end(void);

/* Queues a text frame for the sender task (single-writer discipline).
 * Returns 0 when queued, -1 when disconnected/queue full. */
int ws_transcribe_send_text(const char *json);
/* Best-effort key tap, never replay on a later connection. */
int ws_transcribe_send_key(const char *json);

/* Reconfigures the WS client to a new parakeet base URL at runtime: the
 * sender task tears down the old client and starts a new one. The queued
 * ack (if any) is sent first, then the client is swapped. Persisted config
 * applies on the next connection; a mid-session swap can strand the current
 * session until the next session_start. */
int ws_transcribe_reconfigure(const char *parakeet_base_url);

bool ws_transcribe_is_connected(void);
