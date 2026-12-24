#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_controller.h"
#include "audio_i2s.h"
#ifndef DICTATION_WIFI_ONLY
#include "ble_hid_kbd.h"
#endif
#include "board.h"
#include "button.h"
#include "config.h"
#include "device_log.h"
#include "led_hw.h"

#include "sleep_mode.h"
#include "wifi_sta.h"
#include "ws_transcribe.h"

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "dictation";

static app_controller_t s_controller;
static app_config_t s_cfg;

static void boot_wdt_cb(void *arg) {
    (void)arg;
    esp_restart();
}

/* Disarms the boot watchdog, records the failure in the device log, and
 * parks the device instead of reboot-looping. */
static void halt_boot(esp_timer_handle_t boot_wdt, const char *what) {
    size_t free_heap = esp_get_free_heap_size();
    device_log_event("BOOT_FAIL", "%s free=%u", what, (unsigned)free_heap);
    ESP_LOGE(TAG, "boot failed: %s (free heap %u) — halting, watchdog "
                  "disarmed", what, (unsigned)free_heap);
    if (boot_wdt != NULL) {
        esp_timer_stop(boot_wdt);
        esp_timer_delete(boot_wdt);
    }
    led_hw_set_rgb(24, 0, 0);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void blink_boot(void) {
    /* Blue blink to confirm app is alive (before radios) */
    if (led_hw_init() != 0) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        led_hw_set_rgb(0, 0, 24);
        vTaskDelay(pdMS_TO_TICKS(150));
        led_hw_set_rgb(0, 0, 0);
        vTaskDelay(pdMS_TO_TICKS(150));
    }
}

/* device_log uplink: runs in the caller's task with a built log_push
 * frame; the WS sender task owns delivery and drops the frame when
 * disconnected (flash keeps the authoritative copy for log_get). */
static void ws_log_push_send(const char *json, void *ctx) {
    (void)ctx;
    ws_transcribe_send_text(json);
}

static void init_nvs(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
}

static void start_wifi_and_ws(void) {
    if (s_cfg.wifi_ssid[0] == '\0') {
        ESP_LOGW(TAG, "no WiFi SSID configured");
        return;
    }
    ESP_LOGI(TAG, "wifi sta start");
    led_hw_set_rgb(24, 12, 0);
    if (wifi_sta_start(s_cfg.wifi_ssid, s_cfg.wifi_pass) != 0) {
        ESP_LOGE(TAG, "WiFi init failed");
        led_hw_set_rgb(24, 6, 0);
        vTaskDelay(pdMS_TO_TICKS(300));
        return;
    }
    ESP_LOGI(TAG, "waiting for wifi connection...");
    while (wifi_sta_wait_connected(15000) != 0) {
        ESP_LOGW(TAG, "WiFi not connected, retrying...");
        led_hw_set_rgb(24, 6, 0);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    ESP_LOGI(TAG, "WiFi connected");
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        ESP_LOGI(TAG, "WiFi RSSI: %d dBm", ap.rssi);
        device_log_event("WIFI_IP", "rssi=%d channel=%u", ap.rssi,
                         (unsigned)ap.primary);
    }
    led_hw_set_rgb(0, 24, 0);
    vTaskDelay(pdMS_TO_TICKS(200));

    if (ws_transcribe_init(s_cfg.parakeet_base_url,
                           app_controller_ws_event, &s_controller) != 0) {
        ESP_LOGE(TAG, "WS transcribe init failed");
    } else {
        /* Live action uplink: every log entry is also pushed to
         * the server while connected (the sender drops frames
         * while down — flash keeps the copy log_get serves). */
        device_log_set_uplink(ws_log_push_send, NULL);
    }
}

void app_main(void) {
    esp_timer_handle_t boot_wdt = NULL;
    esp_timer_create_args_t wdt_args = {.callback = boot_wdt_cb,
                                        .name = "boot_wdt"};
    if (esp_timer_create(&wdt_args, &boot_wdt) == ESP_OK) {
        esp_timer_start_once(boot_wdt, 90000000);
    }

    ESP_LOGI(TAG, "esp32-dictation boot");

    blink_boot();

    /* Let USB console stabilize before starting radios. Every boot is a
     * power-on/reset boot (no wakeup source is armed), so always wait. */
    ESP_LOGI(TAG, "waiting 3s for console...");
    vTaskDelay(pdMS_TO_TICKS(3000));

    led_hw_set_rgb(0, 0, 16);
    init_nvs();

    app_config_set_defaults(&s_cfg);
#ifdef ESP_PLATFORM
    app_config_load_nvs(&s_cfg);
#endif
    /* Tag pushed log frames so the server can tell devices apart. */
    device_log_set_source(s_cfg.ble_device_name);

    device_log_init();

    if (app_controller_init(&s_controller, &s_cfg) != 0) {
        halt_boot(boot_wdt, "controller");
    }

    led_hw_init();
    if (audio_i2s_init(BOARD_SAMPLE_RATE) != 0) {
        ESP_LOGE(TAG, "audio init failed");
    }

    start_wifi_and_ws();

#ifndef DICTATION_WIFI_ONLY
    ESP_LOGI(TAG, "ble hid init");
    led_hw_set_rgb(12, 0, 24);
    if (ble_hid_init(s_cfg.ble_device_name) != 0) {
        ESP_LOGE(TAG, "BLE init failed");
    }
#else
    /* WiFi-only build: the Bluetooth stack is never initialized and no
     * advertising starts. Transcripts are delivered by the server; the
     * device only records and streams. */
    ESP_LOGI(TAG, "wifi-only build: BLE HID disabled");
#endif
    wifi_sta_keep_awake();

    if (button_init(app_controller_button_edge, &s_controller) != 0) {
        /* Non-core: the device can still stream and type via WS events. */
        ESP_LOGW(TAG, "button init failed (free heap %u) — continuing "
                      "without button",
                 (unsigned)esp_get_free_heap_size());
        device_log_event("BOOT_WARN", "button_init free=%u",
                         (unsigned)esp_get_free_heap_size());
    }

    if (boot_wdt) {
        esp_timer_stop(boot_wdt);
        esp_timer_delete(boot_wdt);
    }

    led_hw_set_rgb(0, 24, 0);
    vTaskDelay(pdMS_TO_TICKS(300));
    led_hw_set_rgb(0, 0, 0);

    led_hw_set_state(APP_ST_IDLE);
    sleep_mode_init();
    ESP_LOGI(TAG, "ready — trigger=%s max=%us url=%s",
             app_trigger_mode_name(s_cfg.trigger_mode),
             (unsigned)s_cfg.max_record_s, s_cfg.parakeet_base_url);

    for (;;) {
        if (app_controller_state(&s_controller) == APP_ST_IDLE) {
            sleep_mode_check();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
