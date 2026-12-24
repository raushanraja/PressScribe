#include "button.h"
#include "driver/gpio.h"
#include "freertos/task.h"
#include "triple_press.h"
#include <assert.h>
#include <setjmp.h>

static void (*poll_task)(void *);
static int config_error, task_ok, now, resets, edges, singles, down_only;
static jmp_buf finished;
int gpio_config(const gpio_config_t *io) {
    assert(io->pin_bit_mask == ((1u << 2) | (7u << 9)));
    assert(io->mode == GPIO_MODE_INPUT &&
           io->pull_up_en == GPIO_PULLUP_ENABLE &&
           io->pull_down_en == GPIO_PULLDOWN_DISABLE &&
           io->intr_type == GPIO_INTR_DISABLE);
    return config_error;
}
int gpio_get_level(int pin) {
    /* Three side switches together, followed by three short mic presses. */
    if (pin == 2)
        return !(now >= 600 && now < 1200 && now % 200 < 80);
    assert(pin >= 9 && pin <= 11);
    return !((now >= 50 && now < 130) || (pin == 9 && now >= 500 && now < 580));
}
int64_t esp_timer_get_time(void) { return (int64_t)now * 1000; }
int xTaskCreate(void (*fn)(void *), const char *name, unsigned stack, void *ctx,
                int priority, void *handle) {
    poll_task = fn;
    assert(ctx == &edges);
    return task_ok;
}
void esp_restart(void) { resets++; }
void device_log_event(const char *event, const char *fmt, ...) {}
void vTaskDelay(TickType_t ms) {
    now += ms;
    if (now >= 1500)
        longjmp(finished, 1);
}
static void event(int id, int value, void *ctx) {
    assert(ctx == &edges);
    if (id == BTN_MIC) {
        assert(value == !(edges % 2));
        edges++;
        triple_press_feed(value);
    } else {
        assert(value == BTN_SINGLE);
        if (now >= 800) {
            assert(id == BTN_CONTEXT3);
            down_only++;
        }
        singles |= 1 << id;
    }
}
int main(void) {
    assert(button_init(NULL, NULL) < 0);
    config_error = 1;
    assert(button_init(event, &edges) < 0);
    config_error = 0;
    assert(button_init(event, &edges) < 0);
    task_ok = 1;
    assert(!button_init(event, &edges));
    if (!setjmp(finished))
        poll_task(&edges);
    assert(edges == 6 && singles == 14 && down_only == 1 && resets == 1);
    now += 2000;
    triple_press_feed(0);
    now += 1600;
    triple_press_feed(0);
    triple_press_feed(0);
    assert(resets == 1);
}
