#pragma once

/*
 * Pin map for ESP32-S3 + INMP441 I2S MEMS microphone.
 *
 * INMP441 wiring:
 *   VDD  → 3.3V
 *   GND  → GND
 *   SD   → BOARD_I2S_SD_GPIO   (I2S data out from mic)
 *   SCK  → BOARD_I2S_SCK_GPIO  (I2S bit clock / BCLK)
 *   WS   → BOARD_I2S_WS_GPIO   (I2S word select / LRCLK)
 *   L/R  → GND                 (left channel; tie to VDD for right)
 *
 * Adjust GPIOs below for your board.
 */
/* GPIO0 is a strapping pin (download mode if LOW at boot).
 * Use GPIO2 for the user button instead. */
#define BOARD_BTN_GPIO 2
#define BOARD_BTN1_GPIO 10
#define BOARD_BTN2_GPIO 11
#define BOARD_BTN3_GPIO 9
/* WS2812 NeoPixels (not plain GPIO LEDs). Set unused pin to -1. */
#define BOARD_LED_GPIO 48
#define BOARD_LED2_GPIO -1  /* GPIO 9 is the active-low Down input. */
#define BOARD_I2S_SCK_GPIO 4
#define BOARD_I2S_WS_GPIO 5
#define BOARD_I2S_SD_GPIO 6

#define BOARD_SAMPLE_RATE 16000
#define BOARD_MAX_RECORD_S_DEFAULT 60

/* Digital mic gain after I2S→S16 convert (INMP441 has fixed analog gain).
 * 8× (~18 dB) suits speech at ~1–2 m; soft-clip avoids hard distortion. */
#define BOARD_MIC_GAIN 8
