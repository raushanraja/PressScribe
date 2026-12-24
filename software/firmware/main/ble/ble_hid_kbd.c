#include "ble_hid_kbd.h"

#include "ble_hid_lifecycle.h"
#include "ble_peer_mem.h"
#include "ble_reconnect.h"
#include "device_log.h"
#include "hid_keycodes.h"
#include "hid_keymap.h"
#include "voice_commands.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatts_api.h"
#include "esp_hidd.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#define ADV_RETRY_US 500000
#define KEEPALIVE_INTERVAL_US (7LL * 1000000)
#define PEER_WINDOW_US (10LL * 1000000)

static const char *TAG = "ble_hid";
static esp_hidd_dev_t *s_hid_dev;
static esp_timer_handle_t s_adv_retry_timer;
static esp_timer_handle_t s_keepalive_timer;
static esp_timer_handle_t s_peer_window_timer;
static ble_hid_lifecycle_t s_lifecycle;
static portMUX_TYPE s_lifecycle_lock = portMUX_INITIALIZER_UNLOCKED;
static esp_bd_addr_t s_peer_addr;
static bool s_peer_addr_valid;
static ble_peer_list_t s_peer_list;
static ble_reconnect_seq_t s_reconnect;
static unsigned s_last_type_count;
static uint32_t s_last_type_ms;

static esp_ble_adv_params_t s_adv_params = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

/* Low-duty directed advertising for the reconnect sequence. The peer address
 * is filled in per entry (peer_addr_type accepts PUBLIC/RANDOM only). */
static esp_ble_adv_params_t s_directed_adv_params = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_DIRECT_IND_LOW,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

/* ESP Bluetooth-base UUID with the standard HID service UUID (0x1812). */
static const uint8_t s_hid_service_uuid[] = {
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x12, 0x18, 0x00, 0x00,
};

/* Minimal keyboard report map (boot keyboard compatible). */
static const uint8_t s_hid_report_map[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xE0,
    0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x03, 0x95, 0x06, 0x75, 0x08, 0x15, 0x00,
    0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00, 0xC0,
};

static unsigned update_lifecycle(ble_hid_lifecycle_event_t event) {
    unsigned actions;
    portENTER_CRITICAL(&s_lifecycle_lock);
    actions = ble_hid_lifecycle_handle(&s_lifecycle, event);
    portEXIT_CRITICAL(&s_lifecycle_lock);
    return actions;
}

static void dispatch_lifecycle(ble_hid_lifecycle_event_t event);

static void run_peer_seq_action(ble_reconnect_action_t action);

static void start_generic_adv(void) {
    esp_err_t err = esp_ble_gap_start_advertising(&s_adv_params);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start advertising failed: %s",
                 esp_err_to_name(err));
        dispatch_lifecycle(BLE_HID_EV_ADV_START_FAILED);
    }
}

static void peer_window_cb(void *arg) {
    (void)arg;
    run_peer_seq_action(ble_reconnect_seq_window_expired(&s_reconnect));
}

static void start_directed_adv(void) {
    const ble_peer_t *peer = &s_peer_list.peers[s_reconnect.index];
    esp_ble_adv_params_t params = s_directed_adv_params;
    memcpy(params.peer_addr, peer->addr, sizeof params.peer_addr);
    params.peer_addr_type =
        peer->addr_type <= BLE_ADDR_TYPE_RANDOM ? peer->addr_type
                                                : BLE_ADDR_TYPE_RANDOM;
    esp_err_t err = esp_ble_gap_start_advertising(&params);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "directed advertising to peer %u failed: %s",
                 s_reconnect.index, esp_err_to_name(err));
        run_peer_seq_action(ble_reconnect_seq_adv_start_failed(&s_reconnect));
        return;
    }
    if (s_peer_window_timer != NULL) {
        esp_timer_start_once(s_peer_window_timer, PEER_WINDOW_US);
    }
    device_log_event("BLE", "ADV_DIRECTED peer=%u addr=%02X:%02X:%02X:%02X:%02X:%02X",
                     s_reconnect.index, peer->addr[0], peer->addr[1],
                     peer->addr[2], peer->addr[3], peer->addr[4], peer->addr[5]);
    ESP_LOGI(TAG,
             "directed advertising to peer %u "
             "(%02X:%02X:%02X:%02X:%02X:%02X), 10s window",
             s_reconnect.index, peer->addr[0], peer->addr[1], peer->addr[2],
             peer->addr[3], peer->addr[4], peer->addr[5]);
}

static void run_peer_seq_action(ble_reconnect_action_t action) {
    switch (action) {
    case BLE_RECONNECT_ACTION_ADV_DIRECTED:
        start_directed_adv();
        break;
    case BLE_RECONNECT_ACTION_ADV_GENERIC:
        ESP_LOGI(TAG, "all remembered peers tried — fallback to general advertising");
        start_generic_adv();
        break;
    case BLE_RECONNECT_ACTION_STOP_ADV:
        if (esp_ble_gap_stop_advertising() != ESP_OK) {
            ESP_LOGW(TAG, "stop directed advertising failed — advancing");
            run_peer_seq_action(ble_reconnect_seq_adv_stopped(&s_reconnect));
        }
        break;
    default:
        break;
    }
}

static void start_advertising_or_sequence(void) {
    if (ble_peer_list_empty(&s_peer_list) ||
        s_reconnect.mode != BLE_RECONNECT_MODE_IDLE) {
        start_generic_adv();
        return;
    }
    ESP_LOGI(TAG, "starting reconnect sequence (%u remembered peer(s))",
             s_peer_list.count);
    run_peer_seq_action(ble_reconnect_seq_begin(&s_reconnect,
                                                s_peer_list.count));
}

static void run_lifecycle_actions(unsigned actions) {
    if (actions & BLE_HID_ACTION_START_ADV) {
        start_advertising_or_sequence();
    }

    if (actions & BLE_HID_ACTION_SCHEDULE_RETRY) {
        if (s_adv_retry_timer == NULL) {
            ESP_LOGE(TAG, "cannot schedule advertising retry: no timer");
            return;
        }
        esp_timer_stop(s_adv_retry_timer);
        esp_err_t err = esp_timer_start_once(s_adv_retry_timer, ADV_RETRY_US);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "schedule advertising retry failed: %s",
                     esp_err_to_name(err));
        } else {
            ESP_LOGW(TAG, "advertising retry scheduled");
        }
    }
}

static void dispatch_lifecycle(ble_hid_lifecycle_event_t event) {
    run_lifecycle_actions(update_lifecycle(event));
}

static void adv_retry_cb(void *arg) {
    (void)arg;
    dispatch_lifecycle(BLE_HID_EV_RETRY_DUE);
}

static void keepalive_cb(void *arg) {
    (void)arg;
    if (s_hid_dev && ble_hid_is_connected()) {
        uint8_t empty[8] = {0};
        esp_hidd_dev_input_set(s_hid_dev, 0, 1, empty, sizeof empty);
    }
}

static void force_disconnect_and_readvertise(void) {
    ESP_LOGW(TAG, "forcing disconnect — host not accepting reports");
    device_log_event("BLE", "FORCE_DISCONNECT");
    esp_timer_stop(s_keepalive_timer);
    if (s_peer_addr_valid) {
        esp_ble_gap_disconnect(s_peer_addr);
    }
}

static void hidd_event_cb(void *handler_args, esp_event_base_t base, int32_t id,
                          void *event_data) {
    (void)handler_args;
    (void)base;
    switch (id) {
    case ESP_HIDD_START_EVENT:
        ESP_LOGI(TAG, "HID start");
        dispatch_lifecycle(BLE_HID_EV_HID_STARTED);
        break;
    case ESP_HIDD_CONNECT_EVENT:
        esp_timer_stop(s_peer_window_timer);
        ble_reconnect_seq_connected(&s_reconnect);
        dispatch_lifecycle(BLE_HID_EV_LINK_CONNECTED);
        device_log_event("BLE", "PEER_CONNECTED");
        ESP_LOGI(TAG, "HID link connected; awaiting authentication");
        break;
    case ESP_HIDD_DISCONNECT_EVENT: {
        esp_hidd_event_data_t *data = event_data;
        device_log_event("BLE", "DISCONNECTED reason=0x%x",
                         data ? data->disconnect.reason : 0);
        ESP_LOGI(TAG, "HID disconnected (reason=0x%x)",
                 data ? data->disconnect.reason : 0);
        esp_timer_stop(s_keepalive_timer);
        s_peer_addr_valid = false;
        dispatch_lifecycle(BLE_HID_EV_LINK_DISCONNECTED);
        break;
    }
    default:
        break;
    }
}

static void gap_event(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        if (param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            dispatch_lifecycle(BLE_HID_EV_ADV_DATA_READY);
        } else {
            ESP_LOGE(TAG, "advertising data configuration failed: %d",
                     param->adv_data_cmpl.status);
        }
        break;

    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (s_reconnect.mode == BLE_RECONNECT_MODE_DIRECTED) {
            if (param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                ESP_LOGI(TAG, "directed advertising started (peer %u)",
                         s_reconnect.index);
                dispatch_lifecycle(BLE_HID_EV_ADV_STARTED);
            } else {
                ESP_LOGW(TAG, "directed advertising start failed: %d",
                         param->adv_start_cmpl.status);
                run_peer_seq_action(
                    ble_reconnect_seq_adv_start_failed(&s_reconnect));
            }
            break;
        }
        if (param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            ESP_LOGI(TAG, "advertising started");
            dispatch_lifecycle(BLE_HID_EV_ADV_STARTED);
        } else {
            ESP_LOGE(TAG, "advertising start failed: %d",
                     param->adv_start_cmpl.status);
            dispatch_lifecycle(BLE_HID_EV_ADV_START_FAILED);
        }
        break;

    case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
        if (s_reconnect.mode == BLE_RECONNECT_MODE_DIRECTED) {
            ESP_LOGI(TAG, "directed advertising stopped (peer %u)",
                     s_reconnect.index);
            run_peer_seq_action(ble_reconnect_seq_adv_stopped(&s_reconnect));
        }
        break;

    case ESP_GAP_BLE_SEC_REQ_EVT:
        ESP_LOGI(TAG, "BLE security request accepted");
        esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
        break;

    case ESP_GAP_BLE_NC_REQ_EVT:
        ESP_LOGI(TAG, "BLE Just Works confirmation accepted");
        esp_ble_confirm_reply(param->ble_security.key_notif.bd_addr, true);
        break;

    case ESP_GAP_BLE_AUTH_CMPL_EVT:
        if (param->ble_security.auth_cmpl.success) {
            device_log_event(
                "BLE", "AUTH_OK addr=%02X:%02X:%02X:%02X:%02X:%02X",
                param->ble_security.auth_cmpl.bd_addr[0],
                param->ble_security.auth_cmpl.bd_addr[1],
                param->ble_security.auth_cmpl.bd_addr[2],
                param->ble_security.auth_cmpl.bd_addr[3],
                param->ble_security.auth_cmpl.bd_addr[4],
                param->ble_security.auth_cmpl.bd_addr[5]);
            ESP_LOGI(TAG, "BLE authentication succeeded");
            memcpy(s_peer_addr, param->ble_security.auth_cmpl.bd_addr,
                   sizeof s_peer_addr);
            s_peer_addr_valid = true;
            ble_peer_list_add(&s_peer_list,
                              param->ble_security.auth_cmpl.bd_addr,
                              (uint8_t)param->ble_security.auth_cmpl.addr_type);
            if (ble_peer_save_nvs(&s_peer_list) == 0) {
                ESP_LOGI(TAG, "peer promoted to front (list=%u)",
                         s_peer_list.count);
            } else {
                ESP_LOGW(TAG, "failed to persist peer list");
            }
            esp_ble_conn_update_params_t p = {
                .min_int = 6,
                .max_int = 6,
                .latency = 0,
                .timeout = 600,
            };
            memcpy(p.bda, param->ble_security.auth_cmpl.bd_addr, sizeof p.bda);
            esp_ble_gap_update_conn_params(&p);
            ESP_LOGI(TAG, "requested 7.5ms connection interval");
            dispatch_lifecycle(BLE_HID_EV_AUTH_SUCCEEDED);
            esp_timer_stop(s_keepalive_timer);
            esp_timer_start_periodic(s_keepalive_timer, KEEPALIVE_INTERVAL_US);
        } else {
            device_log_event("BLE", "AUTH_FAIL reason=0x%x",
                             param->ble_security.auth_cmpl.fail_reason);
            ESP_LOGE(TAG, "BLE authentication failed: 0x%x",
                     param->ble_security.auth_cmpl.fail_reason);
            dispatch_lifecycle(BLE_HID_EV_AUTH_FAILED);
            esp_ble_gap_disconnect(param->ble_security.auth_cmpl.bd_addr);
        }
        break;

    case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
        ESP_LOGI(TAG, "conn params updated: interval=%u (×1.25ms = %ums)",
                 param->update_conn_params.conn_int,
                 param->update_conn_params.conn_int * 125 / 100);
        device_log_event("BLE", "CONN_INT %ums lat=%u",
                         (unsigned)(param->update_conn_params.conn_int * 125 /
                                    100),
                         (unsigned)param->update_conn_params.latency);
        break;

    default:
        break;
    }
}

int ble_hid_init(const char *device_name) {
    const char *name = device_name && device_name[0] ? device_name : "PressScribe";

#define BT_OK(e) do { esp_err_t _e = (e); if (_e != ESP_OK) { ESP_LOGE(TAG, #e " failed: %s", esp_err_to_name(_e)); return -1; } } while(0)

    ble_hid_lifecycle_init(&s_lifecycle);
    ble_reconnect_seq_init(&s_reconnect);
    ble_peer_list_init(&s_peer_list);
    if (ble_peer_load_nvs(&s_peer_list) == 0 && s_peer_list.count > 0) {
        ESP_LOGI(TAG, "loaded %u remembered peer(s); reconnect sequence active",
                 s_peer_list.count);
    }

    BT_OK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    BT_OK(esp_bt_controller_init(&bt_cfg));
    BT_OK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    BT_OK(esp_bluedroid_init());
    BT_OK(esp_bluedroid_enable());

    esp_timer_create_args_t retry_timer_args = {
        .callback = adv_retry_cb,
        .name = "ble_adv_retry",
    };
    BT_OK(esp_timer_create(&retry_timer_args, &s_adv_retry_timer));

    esp_timer_create_args_t keepalive_args = {
        .callback = keepalive_cb,
        .name = "ble_keepalive",
    };
    BT_OK(esp_timer_create(&keepalive_args, &s_keepalive_timer));

    esp_timer_create_args_t peer_window_args = {
        .callback = peer_window_cb,
        .name = "ble_peer_window",
    };
    BT_OK(esp_timer_create(&peer_window_args, &s_peer_window_timer));

    BT_OK(esp_ble_gap_register_callback(gap_event));
    BT_OK(esp_ble_gatts_register_callback(esp_hidd_gatts_event_handler));
    BT_OK(esp_ble_gap_set_device_name(name));

    esp_ble_auth_req_t auth_req = ESP_LE_AUTH_REQ_SC_BOND;
    esp_ble_io_cap_t io_cap = ESP_IO_CAP_NONE;
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t oob_support = ESP_BLE_OOB_DISABLE;
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth_req,
                                         sizeof auth_req));
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &io_cap,
                                         sizeof io_cap));
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size,
                                         sizeof key_size));
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_OOB_SUPPORT, &oob_support,
                                         sizeof oob_support));
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key,
                                         sizeof init_key));
    BT_OK(esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key,
                                         sizeof rsp_key));

    esp_ble_adv_data_t adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = false,
        .min_interval = 0x0006,
        .max_interval = 0x0010,
        .appearance = ESP_HID_APPEARANCE_KEYBOARD,
        .service_uuid_len = sizeof s_hid_service_uuid,
        .p_service_uuid = (uint8_t *)s_hid_service_uuid,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
    BT_OK(esp_ble_gap_config_adv_data(&adv_data));

    esp_hid_raw_report_map_t report_map = {
        .data = s_hid_report_map,
        .len = sizeof s_hid_report_map,
    };
    esp_hid_device_config_t config = {
        .vendor_id = 0x16C0,
        .product_id = 0x05DF,
        .version = 0x0100,
        .device_name = name,
        .manufacturer_name = "audio-transcriber",
        .serial_number = "001",
        .report_maps = &report_map,
        .report_maps_len = 1,
    };

    BT_OK(esp_hidd_dev_init(&config, ESP_HID_TRANSPORT_BLE, hidd_event_cb,
                            &s_hid_dev));
    ESP_LOGI(TAG, "BLE HID init as %s", name);
    return 0;

#undef BT_OK
}

int ble_hid_is_connected(void) {
    int ready;
    portENTER_CRITICAL(&s_lifecycle_lock);
    ready = ble_hid_lifecycle_ready(&s_lifecycle);
    portEXIT_CRITICAL(&s_lifecycle_lock);
    return ready;
}

static void send_report(uint8_t modifier, uint8_t keycode) {
    uint8_t report[8] = {0};
    report[0] = modifier;
    report[2] = keycode;
    if (!s_hid_dev) {
        return;
    }
    for (int attempt = 0; attempt < 5; attempt++) {
        esp_err_t err =
            esp_hidd_dev_input_set(s_hid_dev, 0, 1, report, sizeof report);
        if (err == ESP_OK) {
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(8));
    }
    force_disconnect_and_readvertise();
}

void ble_hid_tap(uint8_t keycode) {
    if (!keycode || !ble_hid_is_connected()) return;
    send_report(0, keycode);
    vTaskDelay(pdMS_TO_TICKS(8));
    send_report(0, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
}

/* Rollover packing: up to 6 same-modifier keys share one press report
 * (boot keyboard report has 6 key slots) + one release. A repeated
 * keycode or a modifier change flushes first — the host would otherwise
 * coalesce the repeat or apply the wrong modifier. */
#define TYPE_BATCH_MAX 6

static hid_key_t s_batch[TYPE_BATCH_MAX];
static int s_batch_n;

static void send_packed_press(void) {
    uint8_t report[8] = {0};
    report[0] = s_batch[0].modifier;
    for (int i = 0; i < s_batch_n; ++i) {
        report[2 + i] = s_batch[i].keycode;
    }
    if (!s_hid_dev) {
        return;
    }
    for (int attempt = 0; attempt < 5; attempt++) {
        esp_err_t err =
            esp_hidd_dev_input_set(s_hid_dev, 0, 1, report, sizeof report);
        if (err == ESP_OK) {
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(8));
    }
    force_disconnect_and_readvertise();
}

static void flush_batch(void) {
    if (s_batch_n == 0) {
        return;
    }
    send_packed_press();
    vTaskDelay(pdMS_TO_TICKS(8));
    send_report(0, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
    s_last_type_count += (unsigned)s_batch_n;
    s_batch_n = 0;
}

static void emit_key(hid_key_t key, void *ctx) {
    (void)ctx;
    if (key.modifier == HID_MOD_PAUSE && key.keycode == HID_KEY_PAUSE) {
        flush_batch();
        vTaskDelay(pdMS_TO_TICKS(500));
        return;
    }
    if (key.keycode == 0) {
        return;
    }
    if (s_batch_n > 0) {
        bool same_mod = (key.modifier == s_batch[0].modifier);
        bool dup = false;
        for (int i = 0; i < s_batch_n; ++i) {
            if (s_batch[i].keycode == key.keycode) {
                dup = true;
                break;
            }
        }
        if (!same_mod || dup || s_batch_n == TYPE_BATCH_MAX) {
            flush_batch();
        }
    }
    s_batch[s_batch_n++] = key;
}

int ble_hid_type_ascii(const char *text) {
    s_last_type_count = 0;
    s_batch_n = 0;
    if (!ble_hid_is_connected() || text == NULL) {
        return -1;
    }
    int64_t start_us = esp_timer_get_time();
    int n = voice_commands_type(text, emit_key, NULL);
    flush_batch();
    s_last_type_ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);
    return n >= 0 ? 0 : -1;
}

unsigned ble_hid_last_type_count(void) {
    return s_last_type_count;
}

uint32_t ble_hid_last_type_ms(void) {
    return s_last_type_ms;
}

void ble_hid_request_fast_conn(void) {
    if (!s_peer_addr_valid) {
        return;
    }
    esp_ble_conn_update_params_t p = {
        .min_int = 6,
        .max_int = 6,
        .latency = 0,
        .timeout = 600,
    };
    memcpy(p.bda, s_peer_addr, sizeof p.bda);
    esp_ble_gap_update_conn_params(&p);
}
