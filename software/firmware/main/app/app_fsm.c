#include "app_fsm.h"

#include <stddef.h>

void app_fsm_init(app_fsm_t *f, app_trigger_mode_t mode) {
    if (f == NULL) {
        return;
    }
    f->state = APP_ST_IDLE;
    f->trigger_mode = mode;
    f->vad_armed = 0;
}

int app_fsm_vad_armed(const app_fsm_t *f) {
    return f != NULL && f->vad_armed;
}

const char *app_trigger_mode_name(app_trigger_mode_t mode) {
    switch (mode) {
    case APP_TRIG_PTT:
        return "ptt";
    case APP_TRIG_TOGGLE:
        return "toggle";
    case APP_TRIG_VAD:
        return "vad";
    }
    return "unknown";
}

app_state_t app_fsm_state(const app_fsm_t *f) {
    if (f == NULL) {
        return APP_ST_IDLE;
    }
    return f->state;
}

int app_fsm_handle(app_fsm_t *f, app_event_t ev) {
    if (f == NULL) {
        return -1;
    }

    if (f->trigger_mode == APP_TRIG_VAD) {
        if (ev == APP_EV_ARM && f->state == APP_ST_IDLE && !f->vad_armed) {
            f->vad_armed = 1;
            f->state = APP_ST_LISTENING;
            return 0;
        }
        if (ev == APP_EV_DISARM && f->vad_armed) {
            f->vad_armed = 0;
            if (f->state == APP_ST_LISTENING ||
                f->state == APP_ST_RECORDING) {
                f->state = APP_ST_IDLE;
            }
            return 0;
        }
    }

    switch (f->state) {
    case APP_ST_IDLE:
        if (ev == APP_EV_START) {
            f->state = APP_ST_RECORDING;
            return 0;
        }
        break;
    case APP_ST_LISTENING:
        if (ev == APP_EV_VOICE_START) {
            f->state = APP_ST_RECORDING;
            return 0;
        }
        if (ev == APP_EV_AUDIO_FAIL) {
            f->state = APP_ST_ERROR;
            return 0;
        }
        break;
    case APP_ST_RECORDING:
        if (f->trigger_mode == APP_TRIG_VAD &&
            ev == APP_EV_UTTERANCE_READY) {
            f->state = APP_ST_UPLOADING;
            return 0;
        }
        if (f->trigger_mode == APP_TRIG_VAD &&
            ev == APP_EV_UTTERANCE_DROPPED) {
            f->state = f->vad_armed ? APP_ST_LISTENING : APP_ST_IDLE;
            return 0;
        }
        if (ev == APP_EV_AUDIO_FAIL) {
            f->state = APP_ST_ERROR;
            return 0;
        }
        if (ev == APP_EV_STOP) {
            f->state = APP_ST_UPLOADING;
            return 0;
        }
        break;
    case APP_ST_UPLOADING:
        if (ev == APP_EV_UTTERANCE_DROPPED) {
            f->state = f->vad_armed ? APP_ST_LISTENING : APP_ST_IDLE;
            return 0;
        }
        if (ev == APP_EV_UPLOAD_OK) {
            f->state = APP_ST_TYPING;
            return 0;
        }
        if (ev == APP_EV_UPLOAD_FAIL) {
            f->state = APP_ST_ERROR;
            return 0;
        }
        break;
    case APP_ST_TYPING:
        if (ev == APP_EV_TYPE_DONE) {
            f->state = f->vad_armed ? APP_ST_LISTENING : APP_ST_IDLE;
            return 0;
        }
        if (ev == APP_EV_TYPE_FAIL) {
            f->state = APP_ST_ERROR;
            return 0;
        }
        break;
    case APP_ST_ERROR:
        if (ev == APP_EV_ERROR_ACK) {
            f->state = f->vad_armed ? APP_ST_LISTENING : APP_ST_IDLE;
            return 0;
        }
        break;
    }
    return -1;
}

int app_fsm_button_edge(app_fsm_t *f, int down, app_event_t *out_ev) {
    if (f == NULL || out_ev == NULL) {
        return 0;
    }

    if (f->trigger_mode == APP_TRIG_VAD) {
        if (!down) {
            return 0;
        }
        if (f->vad_armed) {
            *out_ev = APP_EV_DISARM;
            return 1;
        }
        if (f->state == APP_ST_IDLE) {
            *out_ev = APP_EV_ARM;
            return 1;
        }
        return 0;
    }

    if (f->trigger_mode == APP_TRIG_PTT) {
        if (down && f->state == APP_ST_IDLE) {
            *out_ev = APP_EV_START;
            return 1;
        }
        if (!down && f->state == APP_ST_RECORDING) {
            *out_ev = APP_EV_STOP;
            return 1;
        }
        return 0;
    }

    /* toggle: only presses matter */
    if (!down) {
        return 0;
    }
    if (f->state == APP_ST_IDLE) {
        *out_ev = APP_EV_START;
        return 1;
    }
    if (f->state == APP_ST_RECORDING) {
        *out_ev = APP_EV_STOP;
        return 1;
    }
    return 0;
}
