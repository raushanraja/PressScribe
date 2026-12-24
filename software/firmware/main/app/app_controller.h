#pragma once

#include "app_fsm.h"
#include "config.h"
#include "ws_protocol.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef struct app_controller {
    app_fsm_t fsm;
    app_config_t *cfg;
    unsigned next_key_id;
    QueueHandle_t controller_q;
    QueueHandle_t output_q;
    QueueHandle_t cfg_cmd_q; /* char* config_set payloads */
} app_controller_t;

/* Creates the controller and worker tasks and their queues, and resets the
 * FSM to the configured trigger mode. cfg is read by the controller task
 * and must outlive it. Returns 0 on success, -1 on allocation failure. */
int app_controller_init(app_controller_t *ctl, app_config_t *cfg);

/* Button edge callback (button task context, must not block). */
void app_controller_button_edge(int id, int value, void *ctx);

/* WS event callback (WS client task context, must not block). */
void app_controller_ws_event(ws_event_t event, const char *text, void *ctx);

/* Current FSM state (read from any task; written by the controller). */
app_state_t app_controller_state(const app_controller_t *ctl);
