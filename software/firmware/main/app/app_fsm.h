#pragma once

typedef enum {
    APP_ST_IDLE = 0,
    APP_ST_LISTENING,
    APP_ST_RECORDING,
    APP_ST_UPLOADING,
    APP_ST_TYPING,
    APP_ST_ERROR,
} app_state_t;

typedef enum {
    APP_EV_START = 0,
    APP_EV_STOP,
    APP_EV_UPLOAD_OK,
    APP_EV_UPLOAD_FAIL,
    APP_EV_TYPE_DONE,
    APP_EV_TYPE_FAIL,
    APP_EV_ERROR_ACK,
    APP_EV_ARM,
    APP_EV_DISARM,
    APP_EV_VOICE_START,
    APP_EV_UTTERANCE_READY,
    APP_EV_UTTERANCE_DROPPED,
    APP_EV_AUDIO_FAIL,
} app_event_t;

typedef enum {
    APP_TRIG_PTT = 0,
    APP_TRIG_TOGGLE = 1,
    APP_TRIG_VAD = 2,
} app_trigger_mode_t;

typedef struct {
    app_state_t state;
    app_trigger_mode_t trigger_mode;
    int vad_armed;
} app_fsm_t;

void app_fsm_init(app_fsm_t *f, app_trigger_mode_t mode);
int app_fsm_handle(app_fsm_t *f, app_event_t ev);
app_state_t app_fsm_state(const app_fsm_t *f);
int app_fsm_vad_armed(const app_fsm_t *f);
const char *app_trigger_mode_name(app_trigger_mode_t mode);

/* Map button edge to at most one event. down=1 press, down=0 release.
 * Returns 1 if out_ev set, 0 if no event. */
int app_fsm_button_edge(app_fsm_t *f, int down, app_event_t *out_ev);
