#include "led_hw.h"

#include "board.h"
#include "led_pattern.h"

#include "driver/rmt_tx.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string.h>

/* WS2812-class NeoPixels (RGB byte order on this board), one pixel per pin. */
#define LED_RMT_RES_HZ 10000000
#define LED_MAX_STRIPS 2

static const char *TAG = "led_hw";

static led_pattern_t s_pat;
static int64_t s_pat_start_us;
static TaskHandle_t s_task;
static app_state_t s_state = APP_ST_IDLE;
static int s_last_on = -1;

static rmt_channel_handle_t s_rmt[LED_MAX_STRIPS];
static int s_n_rmt;
static rmt_encoder_handle_t s_enc;
static uint8_t s_rgb[3];
static int s_inited;

static const rmt_symbol_word_t ws_zero = {
    .level0 = 1,
    .duration0 = 0.3 * LED_RMT_RES_HZ / 1000000,
    .level1 = 0,
    .duration1 = 0.9 * LED_RMT_RES_HZ / 1000000,
};

static const rmt_symbol_word_t ws_one = {
    .level0 = 1,
    .duration0 = 0.9 * LED_RMT_RES_HZ / 1000000,
    .level1 = 0,
    .duration1 = 0.3 * LED_RMT_RES_HZ / 1000000,
};

static const rmt_symbol_word_t ws_reset = {
    .level0 = 0,
    .duration0 = LED_RMT_RES_HZ / 1000000 * 50 / 2,
    .level1 = 0,
    .duration1 = LED_RMT_RES_HZ / 1000000 * 50 / 2,
};

static size_t ws_encode_cb(const void *data, size_t data_size,
                           size_t symbols_written, size_t symbols_free,
                           rmt_symbol_word_t *symbols, bool *done, void *arg) {
    (void)arg;
    if (symbols_free < 8) {
        return 0;
    }

    size_t data_pos = symbols_written / 8;
    const uint8_t *bytes = (const uint8_t *)data;
    if (data_pos < data_size) {
        size_t n = 0;
        for (int mask = 0x80; mask != 0; mask >>= 1) {
            symbols[n++] = (bytes[data_pos] & mask) ? ws_one : ws_zero;
        }
        return n;
    }

    symbols[0] = ws_reset;
    *done = true;
    return 1;
}

/* Transmits s_rgb to every configured strip, waiting for each to finish. */
static void led_transmit(void) {
    if (!s_enc || s_n_rmt <= 0) {
        return;
    }
    rmt_transmit_config_t tx = {
        .loop_count = 0,
    };
    for (int i = 0; i < s_n_rmt; ++i) {
        if (rmt_transmit(s_rmt[i], s_enc, s_rgb, sizeof s_rgb, &tx) == ESP_OK) {
            rmt_tx_wait_all_done(s_rmt[i], pdMS_TO_TICKS(50));
        }
    }
}

static void led_apply(int on) {
    if (on) {
        s_rgb[0] = s_pat.r;
        s_rgb[1] = s_pat.g;
        s_rgb[2] = s_pat.b;
    } else {
        memset(s_rgb, 0, sizeof s_rgb);
    }
    led_transmit();
}

static void led_task(void *arg) {
    (void)arg;
    for (;;) {
        int64_t now = esp_timer_get_time();
        uint32_t elapsed_ms = (uint32_t)((now - s_pat_start_us) / 1000);
        int level = led_pattern_level(s_pat, elapsed_ms);
        if (level != s_last_on) {
            s_last_on = level;
            led_apply(level);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static int led_add_strip(int gpio) {
    if (gpio < 0 || s_n_rmt >= LED_MAX_STRIPS) {
        return -1;
    }

    rmt_tx_channel_config_t tx_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = gpio,
        .mem_block_symbols = 64,
        .resolution_hz = LED_RMT_RES_HZ,
        .trans_queue_depth = 4,
    };
    rmt_channel_handle_t ch = NULL;
    esp_err_t err = rmt_new_tx_channel(&tx_cfg, &ch);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "rmt_new_tx_channel gpio %d: %s", gpio,
                 esp_err_to_name(err));
        return -1;
    }
    err = rmt_enable(ch);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "rmt_enable gpio %d: %s", gpio, esp_err_to_name(err));
        return -1;
    }
    s_rmt[s_n_rmt++] = ch;
    return 0;
}

int led_hw_init(void) {
    if (s_inited) {
        return 0;
    }

    rmt_simple_encoder_config_t enc_cfg = {
        .callback = ws_encode_cb,
    };
    esp_err_t err = rmt_new_simple_encoder(&enc_cfg, &s_enc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "rmt_new_simple_encoder: %s", esp_err_to_name(err));
        return -1;
    }

    static const int pins[] = {BOARD_LED_GPIO, BOARD_LED2_GPIO};
    for (size_t i = 0; i < sizeof pins / sizeof pins[0]; ++i) {
        if (pins[i] >= 0) {
            led_add_strip(pins[i]);
        }
    }
    if (s_n_rmt <= 0) {
        ESP_LOGE(TAG, "no NeoPixel strips configured");
        return -1;
    }

    s_state = APP_ST_IDLE;
    s_pat = led_pattern_for_state(APP_ST_IDLE);
    s_pat_start_us = esp_timer_get_time();
    s_last_on = -1;
    led_apply(0);
    s_inited = 1;

    if (s_task == NULL) {
        xTaskCreate(led_task, "led", 3072, NULL, 5, &s_task);
    }
    return 0;
}

void led_hw_set_rgb(uint8_t r, uint8_t g, uint8_t b) {
    s_rgb[0] = r;
    s_rgb[1] = g;
    s_rgb[2] = b;
    led_transmit();
}

void led_hw_set_state(app_state_t st) {
    s_state = st;
    s_pat = led_pattern_for_state(st);
    s_pat_start_us = esp_timer_get_time();
    s_last_on = -1;
}
