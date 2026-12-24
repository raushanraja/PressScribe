#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"

/* Init I2S + DMA capture path and allocate the PSRAM stream buffer. */
int audio_i2s_init(uint32_t sample_rate);

/* Enable the mic and start pushing s16 frames into the stream buffer. */
int audio_i2s_start_stream(void);

/* Stop capture. Buffered audio remains for the sender to flush. */
int audio_i2s_stop_stream(void);

/* True while capture is running (stream started and not yet stopped). */
bool audio_i2s_busy(void);

/* Stream buffer the capture task writes (1280-byte messages = 40 ms). */
StreamBufferHandle_t audio_i2s_stream(void);
