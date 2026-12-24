#include <assert.h>

#include "app_fsm.h"

static void test_happy_path(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
    assert(app_fsm_handle(&f, APP_EV_START) == 0);
    assert(app_fsm_state(&f) == APP_ST_RECORDING);
    assert(app_fsm_handle(&f, APP_EV_STOP) == 0);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_handle(&f, APP_EV_UPLOAD_OK) == 0);
    assert(app_fsm_state(&f) == APP_ST_TYPING);
    assert(app_fsm_handle(&f, APP_EV_TYPE_DONE) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_illegal_while_uploading(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    app_fsm_handle(&f, APP_EV_START);
    app_fsm_handle(&f, APP_EV_STOP);
    assert(app_fsm_handle(&f, APP_EV_START) == -1);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
}

static void test_upload_fail_and_ack(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    app_fsm_handle(&f, APP_EV_START);
    app_fsm_handle(&f, APP_EV_STOP);
    assert(app_fsm_handle(&f, APP_EV_UPLOAD_FAIL) == 0);
    assert(app_fsm_state(&f) == APP_ST_ERROR);
    assert(app_fsm_handle(&f, APP_EV_ERROR_ACK) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_type_fail(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    app_fsm_handle(&f, APP_EV_START);
    app_fsm_handle(&f, APP_EV_STOP);
    app_fsm_handle(&f, APP_EV_UPLOAD_OK);
    assert(app_fsm_handle(&f, APP_EV_TYPE_FAIL) == 0);
    assert(app_fsm_state(&f) == APP_ST_ERROR);
}

static void test_capture_failure_enters_error_in_legacy_modes(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    app_fsm_handle(&f, APP_EV_START);
    assert(app_fsm_handle(&f, APP_EV_AUDIO_FAIL) == 0);
    assert(app_fsm_state(&f) == APP_ST_ERROR);
    assert(app_fsm_handle(&f, APP_EV_ERROR_ACK) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_ptt_edges(void) {
    app_fsm_t f;
    app_event_t ev;
    app_fsm_init(&f, APP_TRIG_PTT);
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_START);
    app_fsm_handle(&f, ev);
    assert(app_fsm_button_edge(&f, 0, &ev) == 1);
    assert(ev == APP_EV_STOP);
}

static void test_toggle_edges(void) {
    app_fsm_t f;
    app_event_t ev;
    app_fsm_init(&f, APP_TRIG_TOGGLE);
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_START);
    app_fsm_handle(&f, ev);
    assert(app_fsm_button_edge(&f, 0, &ev) == 0); /* ignore release */
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_STOP);
}

static void test_vad_arms_and_segments_speech(void) {
    app_fsm_t f;
    app_event_t ev;
    app_fsm_init(&f, APP_TRIG_VAD);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
    assert(app_fsm_vad_armed(&f) == 0);

    assert(app_fsm_button_edge(&f, 0, &ev) == 0);
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_ARM);
    assert(app_fsm_handle(&f, ev) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);
    assert(app_fsm_vad_armed(&f) == 1);

    assert(app_fsm_handle(&f, APP_EV_VOICE_START) == 0);
    assert(app_fsm_state(&f) == APP_ST_RECORDING);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_READY) == 0);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_handle(&f, APP_EV_UPLOAD_OK) == 0);
    assert(app_fsm_state(&f) == APP_ST_TYPING);
    assert(app_fsm_handle(&f, APP_EV_TYPE_DONE) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);
    assert(app_fsm_vad_armed(&f) == 1);
}

static void test_vad_disarm_discards_recording(void) {
    app_fsm_t f;
    app_event_t ev;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_DISARM);
    assert(app_fsm_handle(&f, ev) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
    assert(app_fsm_vad_armed(&f) == 0);
}

static void test_vad_disarm_while_listening_rejects_stale_audio(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    assert(app_fsm_handle(&f, APP_EV_DISARM) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
    assert(app_fsm_handle(&f, APP_EV_VOICE_START) == -1);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_READY) == -1);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_vad_disarm_during_processing_prevents_resume(void) {
    app_fsm_t f;
    app_event_t ev;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    app_fsm_handle(&f, APP_EV_UTTERANCE_READY);
    assert(app_fsm_button_edge(&f, 1, &ev) == 1);
    assert(ev == APP_EV_DISARM);
    assert(app_fsm_handle(&f, ev) == 0);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_vad_armed(&f) == 0);
    app_fsm_handle(&f, APP_EV_UPLOAD_OK);
    app_fsm_handle(&f, APP_EV_TYPE_DONE);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_vad_drop_and_audio_error_resume_listening(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_DROPPED) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);

    assert(app_fsm_handle(&f, APP_EV_AUDIO_FAIL) == 0);
    assert(app_fsm_state(&f) == APP_ST_ERROR);
    assert(app_fsm_handle(&f, APP_EV_ERROR_ACK) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);
}

static void test_vad_disarm_during_typing_prevents_resume(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    app_fsm_handle(&f, APP_EV_UTTERANCE_READY);
    app_fsm_handle(&f, APP_EV_UPLOAD_OK);
    assert(app_fsm_state(&f) == APP_ST_TYPING);
    assert(app_fsm_handle(&f, APP_EV_DISARM) == 0);
    assert(app_fsm_state(&f) == APP_ST_TYPING);
    assert(app_fsm_handle(&f, APP_EV_TYPE_DONE) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_vad_processing_failures_resume_when_armed(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    app_fsm_handle(&f, APP_EV_UTTERANCE_READY);
    assert(app_fsm_handle(&f, APP_EV_UPLOAD_FAIL) == 0);
    assert(app_fsm_handle(&f, APP_EV_ERROR_ACK) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);

    app_fsm_handle(&f, APP_EV_VOICE_START);
    app_fsm_handle(&f, APP_EV_UTTERANCE_READY);
    app_fsm_handle(&f, APP_EV_UPLOAD_OK);
    assert(app_fsm_handle(&f, APP_EV_TYPE_FAIL) == 0);
    assert(app_fsm_handle(&f, APP_EV_ERROR_ACK) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);
}

static void test_vad_dropped_while_uploading_resumes_listening(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_VAD);
    app_fsm_handle(&f, APP_EV_ARM);
    app_fsm_handle(&f, APP_EV_VOICE_START);
    app_fsm_handle(&f, APP_EV_UTTERANCE_READY);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_DROPPED) == 0);
    assert(app_fsm_state(&f) == APP_ST_LISTENING);
    assert(app_fsm_vad_armed(&f) == 1);
}

static void test_ptt_dropped_while_uploading_returns_idle(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_PTT);
    app_fsm_handle(&f, APP_EV_START);
    app_fsm_handle(&f, APP_EV_STOP);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_DROPPED) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

static void test_toggle_dropped_while_uploading_returns_idle(void) {
    app_fsm_t f;
    app_fsm_init(&f, APP_TRIG_TOGGLE);
    app_fsm_handle(&f, APP_EV_START);
    app_fsm_handle(&f, APP_EV_STOP);
    assert(app_fsm_state(&f) == APP_ST_UPLOADING);
    assert(app_fsm_handle(&f, APP_EV_UTTERANCE_DROPPED) == 0);
    assert(app_fsm_state(&f) == APP_ST_IDLE);
}

int main(void) {
    test_happy_path();
    test_illegal_while_uploading();
    test_upload_fail_and_ack();
    test_type_fail();
    test_capture_failure_enters_error_in_legacy_modes();
    test_ptt_edges();
    test_toggle_edges();
    test_vad_arms_and_segments_speech();
    test_vad_disarm_discards_recording();
    test_vad_disarm_while_listening_rejects_stale_audio();
    test_vad_disarm_during_processing_prevents_resume();
    test_vad_drop_and_audio_error_resume_listening();
    test_vad_disarm_during_typing_prevents_resume();
    test_vad_processing_failures_resume_when_armed();
    test_vad_dropped_while_uploading_resumes_listening();
    test_ptt_dropped_while_uploading_returns_idle();
    test_toggle_dropped_while_uploading_returns_idle();
    return 0;
}
