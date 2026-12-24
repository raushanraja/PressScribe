#include "audio_i2s.h"

#include "board.h"
#include "device_log.h"

#include <stdlib.h>
#include <string.h>

#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "audio_i2s";

#define FRAME_SAMPLES 320U          /* 20 ms @ 16 kHz */
#define CHUNK_BYTES 1280U           /* 40 ms s16 = sender trigger level */
#define STREAM_BUFFER_BYTES (128U * 1024U) /* ~4 s stall tolerance */

static i2s_chan_handle_t s_rx;
static StreamBufferHandle_t s_stream;
static TaskHandle_t s_task;
static uint32_t s_rate;
static volatile bool s_streaming;
static volatile uint32_t s_dropped_frames;
static volatile uint32_t s_last_drop_log;
static volatile uint32_t s_epoch;

/* Soft-clip into int16: linear below thr, then diminishing excess. */
static inline int16_t soft_clip_s16(int32_t x) {
    const int32_t thr = 28000;
    const int32_t head = 32767 - thr;
    if (x > thr) {
        int32_t over = x - thr;
        x = thr + (over * head) / (over + head);
        if (x > 32767) {
            x = 32767;
        }
    } else if (x < -thr) {
        int32_t over = (-thr) - x;
        x = -thr - (over * (32768 - thr)) / (over + (32768 - thr));
        if (x < -32768) {
            x = -32768;
        }
    }
    return (int16_t)x;
}

/* INMP441: 24-bit left-justified in 32-bit slot → take top 16, then gain. */
static inline int16_t sample_from_i2s32(int32_t raw) {
    int32_t s = (int32_t)(int16_t)(raw >> 16);
    return soft_clip_s16(s * (int32_t)BOARD_MIC_GAIN);
}

static void capture_task(void *arg) {
    (void)arg;
    static int32_t raw[FRAME_SAMPLES];   /* single-owner task → static is safe */
    static int16_t frame[FRAME_SAMPLES];
    static uint8_t chunk[CHUNK_BYTES];  /* one stream-buffer message = 40 ms */
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        uint32_t my_epoch = s_epoch;  /* session that owns this channel run */
        size_t chunk_off = 0;
        int read_err = 0;
        while (s_streaming) {
            size_t bytes_read = 0;
            esp_err_t err = i2s_channel_read(s_rx, raw, sizeof raw,
                                             &bytes_read, pdMS_TO_TICKS(100));
            if (err == ESP_ERR_TIMEOUT) {
                continue;
            }
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "I2S read failed: %s", esp_err_to_name(err));
                s_streaming = false;
                read_err = 1;
                break;
            }
            size_t samples = bytes_read / sizeof raw[0];
            for (size_t i = 0; i < samples; ++i) {
                frame[i] = sample_from_i2s32(raw[i]);
            }
            /* Pack into CHUNK_BYTES messages. CRITICAL: stream buffers are
             * message-preserving — the sender receives ONE message per call,
             * so every send must be exactly CHUNK_BYTES or audio is dropped. */
            const uint8_t *p = (const uint8_t *)frame;
            size_t bytes = samples * sizeof frame[0];
            while (bytes > 0) {
                size_t take = CHUNK_BYTES - chunk_off;
                if (take > bytes) {
                    take = bytes;
                }
                memcpy(chunk + chunk_off, p, take);
                chunk_off += take;
                p += take;
                bytes -= take;
                if (chunk_off == CHUNK_BYTES) {
                    size_t sent =
                        xStreamBufferSend(s_stream, chunk, CHUNK_BYTES, 0);
                    if (sent != CHUNK_BYTES) {
                        uint32_t drops = ++s_dropped_frames;
                        if (drops - s_last_drop_log >= 50) {
                            s_last_drop_log = drops;
                            ESP_LOGW(TAG, "stream buffer overflow (%u drops)",
                                     (unsigned)drops);
                        }
                    }
                    chunk_off = 0;
                }
            }
        }
        /* On a normal (non-error) stop, flush the partial chunk so ≤39 ms of
         * PTT tail isn't clipped — zero-pad to a full CHUNK_BYTES message. */
        if (!read_err && chunk_off > 0 && my_epoch == s_epoch) {
            memset(chunk + chunk_off, 0, CHUNK_BYTES - chunk_off);
            xStreamBufferSend(s_stream, chunk, CHUNK_BYTES, 0);
        }
        /* Only disable the channel if this session still owns it: a re-arm
         * (higher epoch) may already have re-enabled it under us. */
        if (my_epoch == s_epoch) {
            i2s_channel_disable(s_rx);
        }
    }
}

int audio_i2s_init(uint32_t sample_rate) {
    s_rate = sample_rate ? sample_rate : BOARD_SAMPLE_RATE;
    s_stream = xStreamBufferCreateWithCaps(STREAM_BUFFER_BYTES, CHUNK_BYTES,
                                           MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_stream == NULL) {
        s_stream = xStreamBufferCreate(STREAM_BUFFER_BYTES, CHUNK_BYTES);
    }
    if (s_stream == NULL) {
        ESP_LOGE(TAG, "stream buffer alloc failed");
        return -1;
    }

    i2s_chan_config_t chan_cfg =
        I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    if (i2s_new_channel(&chan_cfg, NULL, &s_rx) != ESP_OK) {
        return -1;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(s_rate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                        I2S_SLOT_MODE_MONO),
        .gpio_cfg =
            {
                .mclk = I2S_GPIO_UNUSED,
                .bclk = BOARD_I2S_SCK_GPIO,
                .ws = BOARD_I2S_WS_GPIO,
                .dout = I2S_GPIO_UNUSED,
                .din = BOARD_I2S_SD_GPIO,
                .invert_flags =
                    {
                        .mclk_inv = false,
                        .bclk_inv = false,
                        .ws_inv = false,
                    },
            },
    };
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    if (i2s_channel_init_std_mode(s_rx, &std_cfg) != ESP_OK) {
        return -1;
    }
    if (xTaskCreatePinnedToCore(capture_task, "i2s_cap", 6144, NULL, 5,
                                &s_task, 0) != pdPASS) {
        return -1;
    }
    ESP_LOGI(TAG, "init ok rate=%u stream=%uKB (Core 0 capture)",
             (unsigned)s_rate, (unsigned)(STREAM_BUFFER_BYTES / 1024));
    return 0;
}

int audio_i2s_start_stream(void) {
    if (s_rx == NULL || s_stream == NULL) {
        return -1;
    }
    if (s_streaming) {
        /* Stuck capture from an aborted session (e.g. a WS drop mid-recording
         * that never reached stop_stream). Adopt the channel for a new
         * session: the old loop exits on its next check and skips the
         * disable/flush because the epoch is bumped below, mirroring the
         * fast re-arm tolerance in the comment above. */
        ESP_LOGW(TAG, "start_stream while already streaming — recovering");
        device_log_event("AUDIO", "start_stream stuck streaming=true — recovered");
        s_streaming = false;
    }
    xStreamBufferReset(s_stream);
    s_dropped_frames = 0;
    s_last_drop_log = 0;
    ++s_epoch;  /* claim the channel before enabling (see capture_task) */
    /* already-running = fast re-arm merged into the old loop's channel */
    esp_err_t e = i2s_channel_enable(s_rx);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
        return -1;
    }
    s_streaming = true;
    xTaskNotifyGive(s_task);
    return 0;
}

int audio_i2s_stop_stream(void) {
    s_streaming = false;
    return 0; /* capture task disables the channel on loop exit */
}

StreamBufferHandle_t audio_i2s_stream(void) {
    return s_stream;
}

bool audio_i2s_busy(void) {
    return s_streaming;
}
