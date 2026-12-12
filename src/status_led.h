#ifndef STATUS_LED_H
#define STATUS_LED_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Status LED patterns, readable in the field without a USB log:
 *
 *   boot        STATUS_LED_BOOT_FLASHES quick flashes, once. Repeating = the board keeps resetting.
 *   connecting  slow blink, STATUS_LED_SLOW_ON_MS on / STATUS_LED_SLOW_OFF_MS off.
 *   failed      bursts of N quick flashes, separated by a pause; N says why (caller's choice).
 *   connected   steady on.
 *
 * status_led_blink() inverts whatever the pattern shows for a short time (a dark flicker while
 * connected). Hardware independent: the caller writes the level.
 */

#define STATUS_LED_BOOT_FLASHES   3u
#define STATUS_LED_FLASH_ON_MS    100u  /* boot flashes */
#define STATUS_LED_FLASH_OFF_MS   100u
#define STATUS_LED_SLOW_ON_MS     500u  /* connecting */
#define STATUS_LED_SLOW_OFF_MS    500u
#define STATUS_LED_BURST_ON_MS    200u  /* failure code: slow enough to count */
#define STATUS_LED_BURST_OFF_MS   200u
#define STATUS_LED_BURST_PAUSE_MS 1200u /* dark gap between failure bursts */

typedef enum {
    STATUS_LED_CONNECTING,
    STATUS_LED_CONNECTED,
    STATUS_LED_FAILED,
} status_led_state_t;

typedef struct {
    status_led_state_t state;
    uint8_t fail_flashes;
    uint32_t state_since_ms;    /* patterns start at the beginning when the state changes */
    bool booting;
    uint32_t boot_start_ms;
    bool blinking;
    uint32_t blink_start_ms;
    uint32_t blink_ms;
} status_led_t;

/* Starts with the boot flashes, then shows "connecting". */
void status_led_init(status_led_t *led, uint32_t now_ms, uint32_t blink_ms);

/* Setting the state it already has does not restart its pattern. */
void status_led_set_connecting(status_led_t *led, uint32_t now_ms);
void status_led_set_connected(status_led_t *led, uint32_t now_ms);
void status_led_set_failed(status_led_t *led, uint32_t now_ms, uint8_t flashes);

/* Short inversion of the current pattern; restarts if one is already running. */
void status_led_blink(status_led_t *led, uint32_t now_ms);

/* The level the LED should have now (true = on). */
bool status_led_level(status_led_t *led, uint32_t now_ms);

#endif
