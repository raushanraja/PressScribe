#include "wifi_sta.h"

#include "device_log.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi_sta";
static EventGroupHandle_t s_wifi_events;
static const int WIFI_OK = BIT0;
/* Restore the original low-power request, in quarter-dBm units.
 * The radio can quantize this to a lower supported step. */
static const int8_t WIFI_TX_LIMIT = 36;

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id,
                               void *data) {
    (void)arg;
    /* The first connect is explicit in wifi_sta_start, after TX setup. */
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *info = data;
        xEventGroupClearBits(s_wifi_events, WIFI_OK);
        ESP_LOGW(TAG, "WiFi disconnected reason=%u RSSI=%d",
                 info ? (unsigned)info->reason : 0, info ? info->rssi : 0);
        esp_err_t err = esp_wifi_connect();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "WiFi reconnect: %s", esp_err_to_name(err));
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "WiFi got IP");
        xEventGroupSetBits(s_wifi_events, WIFI_OK);
    }
}

#define WIFI_CHECK(e, label)                                                   \
    do {                                                                       \
        esp_err_t _e = (e);                                                    \
        if (_e != ESP_OK && _e != ESP_ERR_INVALID_STATE) {                     \
            ESP_LOGE(TAG, "%s: %s", label, esp_err_to_name(_e));               \
            return -1;                                                         \
        }                                                                      \
    } while (0)

int wifi_sta_start(const char *ssid, const char *pass) {
    if (ssid == NULL || ssid[0] == '\0') {
        ESP_LOGW(TAG, "WiFi SSID empty — skip connect");
        return -1;
    }
    if (s_wifi_events == NULL) {
        s_wifi_events = xEventGroupCreate();
    }
    WIFI_CHECK(esp_netif_init(), "esp_netif_init");
    WIFI_CHECK(esp_event_loop_create_default(), "esp_event_loop_create_default");
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    WIFI_CHECK(esp_wifi_init(&cfg), "esp_wifi_init");
    WIFI_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                          &wifi_event_handler, NULL),
               "wifi event register");
    WIFI_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                          &wifi_event_handler, NULL),
               "ip event register");

    wifi_config_t wcfg = {0};
    strncpy((char *)wcfg.sta.ssid, ssid, sizeof wcfg.sta.ssid - 1);
    if (pass) {
        strncpy((char *)wcfg.sta.password, pass, sizeof wcfg.sta.password - 1);
    }
    wcfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    WIFI_CHECK(esp_wifi_set_mode(WIFI_MODE_STA), "wifi set_mode");
    /* Leave the factory-derived station address set by ESP-IDF intact. */
    WIFI_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wcfg), "wifi set_config");
    WIFI_CHECK(esp_wifi_start(), "wifi start");
    esp_err_t err = esp_wifi_set_max_tx_power(WIFI_TX_LIMIT);
    int8_t actual = 0;
    if (err == ESP_OK) {
        err = esp_wifi_get_max_tx_power(&actual);
    }
    if (err != ESP_OK || actual > WIFI_TX_LIMIT) {
        ESP_LOGE(TAG, "WiFi TX limit failed: %s readback=%d",
                 esp_err_to_name(err), actual);
        device_log_event("WIFI_TX_FAIL", "err=%d readback=%d", err, actual);
        return -1;
    }
    ESP_LOGI(TAG, "WiFi TX requested=%d readback=%d (quarter dBm)",
             WIFI_TX_LIMIT, actual);
    device_log_event("WIFI_TX", "requested=%d readback=%d quarter_dBm",
                     WIFI_TX_LIMIT, actual);
    wifi_sta_keep_awake();
    err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WiFi connect: %s", esp_err_to_name(err));
        return -1;
    }
    return 0;
}

#undef WIFI_CHECK

void wifi_sta_keep_awake(void) {
    /* BLE co-ex can re-enable station power save when BT starts, which makes
     * the radio sleep between AP beacons and adds 50-280ms of latency to TCP
     * ACKs. Re-assert WIFI_PS_NONE so WS audio streaming is not starved. */
    esp_err_t e = esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGI(TAG, "PS kept disabled: %s", esp_err_to_name(e));
}

int wifi_sta_wait_connected(int timeout_ms) {
    if (s_wifi_events == NULL) {
        return -1;
    }
    EventBits_t bits = xEventGroupWaitBits(s_wifi_events, WIFI_OK,
                                           pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    return (bits & WIFI_OK) ? 0 : -1;
}
