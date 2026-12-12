#include "status_led.h"

/*
 * Level of a train of `count` flashes (`on_ms` on, `off_ms` off each) followed by `pause_ms` dark,
 * repeating, at `elapsed_ms` after it started.
 */
static bool flash_train(uint32_t elapsed_ms, uint32_t count, uint32_t on_ms, uint32_t off_ms,
                        uint32_t pause_ms) {
    uint32_t flash_period = on_ms + off_ms;
    uint32_t pos = elapsed_ms % (count * flash_period + pause_ms);
    return pos < count * flash_period && pos % flash_period < on_ms;
}

static void set_state(status_led_t *led, uint32_t now_ms, status_led_state_t state, uint8_t flashes) {
    if (led->state == state && led->fail_flashes == flashes) {
        return;
    }
    led->state = state;
    led->fail_flashes = flashes;
    led->state_since_ms = now_ms;
}

void status_led_init(status_led_t *led, uint32_t now_ms, uint32_t blink_ms) {
    led->state = STATUS_LED_CONNECTING;
    led->fail_flashes = 0;
    led->state_since_ms = now_ms;
    led->booting = true;
    led->boot_start_ms = now_ms;
    led->blinking = false;
    led->blink_start_ms = 0;
    led->blink_ms = blink_ms;
}

void status_led_set_connecting(status_led_t *led, uint32_t now_ms) {
    set_state(led, now_ms, STATUS_LED_CONNECTING, 0);
}

void status_led_set_connected(status_led_t *led, uint32_t now_ms) {
    set_state(led, now_ms, STATUS_LED_CONNECTED, 0);
}

void status_led_set_failed(status_led_t *led, uint32_t now_ms, uint8_t flashes) {
    set_state(led, now_ms, STATUS_LED_FAILED, flashes);
}

void status_led_blink(status_led_t *led, uint32_t now_ms) {
    led->blinking = true;
    led->blink_start_ms = now_ms;
}

static bool pattern_level(status_led_t *led, uint32_t now_ms) {
    if (led->booting) {
        uint32_t elapsed = now_ms - led->boot_start_ms;
        uint32_t flash_period = STATUS_LED_FLASH_ON_MS + STATUS_LED_FLASH_OFF_MS;
        if (elapsed < STATUS_LED_BOOT_FLASHES * flash_period) {
            return elapsed % flash_period < STATUS_LED_FLASH_ON_MS;
        }
        led->booting = false;
        /* State patterns begin after the boot flashes, not part-way through. */
        led->state_since_ms = now_ms;
    }

    uint32_t elapsed = now_ms - led->state_since_ms;
    switch (led->state) {
        case STATUS_LED_CONNECTED:
            return true;
        case STATUS_LED_CONNECTING:
            return flash_train(elapsed, 1, STATUS_LED_SLOW_ON_MS, STATUS_LED_SLOW_OFF_MS, 0);
        case STATUS_LED_FAILED:
            if (led->fail_flashes == 0) {
                return false;
            }
            return flash_train(elapsed, led->fail_flashes, STATUS_LED_BURST_ON_MS,
                               STATUS_LED_BURST_OFF_MS, STATUS_LED_BURST_PAUSE_MS);
    }
    return false;
}

bool status_led_level(status_led_t *led, uint32_t now_ms) {
    bool level = pattern_level(led, now_ms);
    if (led->blinking && now_ms - led->blink_start_ms >= led->blink_ms) {
        led->blinking = false;
    }
    return level != led->blinking;
}
