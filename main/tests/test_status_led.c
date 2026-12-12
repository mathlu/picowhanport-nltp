#include "status_led.h"
#include "test_util.h"

#define BLINK 150u
#define BOOT_MS (STATUS_LED_BOOT_FLASHES * (STATUS_LED_FLASH_ON_MS + STATUS_LED_FLASH_OFF_MS))
#define BURST_PERIOD (STATUS_LED_BURST_ON_MS + STATUS_LED_BURST_OFF_MS)

/* Counts rising edges of the LED in [from, to), sampling every millisecond. */
static unsigned count_flashes(status_led_t *led, uint32_t from, uint32_t to) {
    unsigned flashes = 0;
    bool prev = false;
    for (uint32_t t = from; t != to; ++t) {
        bool level = status_led_level(led, t);
        if (level && !prev) {
            flashes++;
        }
        prev = level;
    }
    return flashes;
}

/* An LED that has finished its boot flashes at t = BOOT_MS. */
static void init_booted(status_led_t *led) {
    status_led_init(led, 0, BLINK);
    (void)status_led_level(led, BOOT_MS);
}

static void boot_shows_quick_flashes_then_connecting(void) {
    status_led_t led;
    status_led_init(&led, 0, BLINK);

    CHECK(count_flashes(&led, 0, BOOT_MS) == STATUS_LED_BOOT_FLASHES);
    CHECK(status_led_level(&led, 0));
    CHECK(!status_led_level(&led, STATUS_LED_FLASH_ON_MS));

    /* Then the slow blink, starting with its on phase. */
    CHECK(status_led_level(&led, BOOT_MS));
    CHECK(status_led_level(&led, BOOT_MS + STATUS_LED_SLOW_ON_MS - 1));
    CHECK(!status_led_level(&led, BOOT_MS + STATUS_LED_SLOW_ON_MS));
}

static void boot_flashes_are_not_cut_short_by_a_state_change(void) {
    status_led_t led;
    status_led_init(&led, 0, BLINK);
    status_led_set_connected(&led, 10);

    CHECK(count_flashes(&led, 0, BOOT_MS) == STATUS_LED_BOOT_FLASHES);
    CHECK(status_led_level(&led, BOOT_MS + 1000));
}

static void connecting_is_a_slow_blink(void) {
    status_led_t led;
    init_booted(&led);
    uint32_t period = STATUS_LED_SLOW_ON_MS + STATUS_LED_SLOW_OFF_MS;

    CHECK(count_flashes(&led, BOOT_MS, BOOT_MS + 5 * period) == 5);
}

static void connected_is_steady_on(void) {
    status_led_t led;
    init_booted(&led);
    status_led_set_connected(&led, 1000);

    for (uint32_t t = 1000; t < 10000; t += 7) {
        CHECK(status_led_level(&led, t));
    }
}

static void failure_shows_counted_bursts(void) {
    for (uint8_t n = 2; n <= 4; ++n) {
        status_led_t led;
        init_booted(&led);
        status_led_set_failed(&led, 1000, n);

        uint32_t period = n * BURST_PERIOD + STATUS_LED_BURST_PAUSE_MS;
        CHECK(count_flashes(&led, 1000, 1000 + period) == n);
        CHECK(count_flashes(&led, 1000 + period, 1000 + 3 * period) == 2u * n);
        /* Dark during the pause between bursts. */
        CHECK(!status_led_level(&led, 1000 + period - 1));
        CHECK(!status_led_level(&led, 1000 + n * BURST_PERIOD));
    }
}

static void same_state_does_not_restart_pattern(void) {
    status_led_t led;
    init_booted(&led);
    status_led_set_failed(&led, 1000, 3);
    status_led_set_failed(&led, 1100, 3);
    CHECK(led.state_since_ms == 1000);

    /* A different code does restart it. */
    status_led_set_failed(&led, 1200, 2);
    CHECK(led.state_since_ms == 1200);
    CHECK(status_led_level(&led, 1200));
}

static void state_change_starts_pattern_from_the_beginning(void) {
    status_led_t led;
    init_booted(&led);
    status_led_set_connected(&led, 1000);
    status_led_set_connecting(&led, 1234);

    CHECK(status_led_level(&led, 1234));
    CHECK(!status_led_level(&led, 1234 + STATUS_LED_SLOW_ON_MS));
}

static void transfer_blink_while_connected_is_a_dark_flicker(void) {
    status_led_t led;
    init_booted(&led);
    status_led_set_connected(&led, 1000);

    status_led_blink(&led, 2000);
    CHECK(!status_led_level(&led, 2000));
    CHECK(!status_led_level(&led, 2000 + BLINK - 1));
    CHECK(status_led_level(&led, 2000 + BLINK));
}

static void new_blink_restarts_the_timer(void) {
    status_led_t led;
    init_booted(&led);
    status_led_set_connected(&led, 0);

    status_led_blink(&led, 1000);
    status_led_blink(&led, 1100);
    CHECK(!status_led_level(&led, 1000 + BLINK));   /* would have ended without the restart */
    CHECK(status_led_level(&led, 1100 + BLINK));
}

static void patterns_survive_millisecond_counter_wrap(void) {
    status_led_t led;
    uint32_t start = UINT32_MAX - 300;
    status_led_init(&led, start, BLINK);

    CHECK(count_flashes(&led, start, start + BOOT_MS) == STATUS_LED_BOOT_FLASHES);  /* wraps */
    status_led_set_failed(&led, start + BOOT_MS, 3);
    uint32_t period = 3 * BURST_PERIOD + STATUS_LED_BURST_PAUSE_MS;
    CHECK(count_flashes(&led, start + BOOT_MS, start + BOOT_MS + period) == 3);
}

int main(void) {
    printf("status_led\n");
    RUN_TEST(boot_shows_quick_flashes_then_connecting);
    RUN_TEST(boot_flashes_are_not_cut_short_by_a_state_change);
    RUN_TEST(connecting_is_a_slow_blink);
    RUN_TEST(connected_is_steady_on);
    RUN_TEST(failure_shows_counted_bursts);
    RUN_TEST(same_state_does_not_restart_pattern);
    RUN_TEST(state_change_starts_pattern_from_the_beginning);
    RUN_TEST(transfer_blink_while_connected_is_a_dark_flicker);
    RUN_TEST(new_blink_restarts_the_timer);
    RUN_TEST(patterns_survive_millisecond_counter_wrap);
    return TEST_RESULT();
}
