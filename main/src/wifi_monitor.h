#ifndef WIFI_MONITOR_H
#define WIFI_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Keeps a Wi-Fi station connection up. Feed it the link status every main-loop iteration; it says
 * when to start a (non-blocking) connect attempt. Hardware independent: the caller maps the driver's
 * status codes and performs the connect.
 *
 *   DOWN --retry delay elapsed--> CONNECTING --link up--> UP --link lost--> DOWN
 *                                 CONNECTING --failed or timed out--> DOWN
 */

typedef enum {
    WIFI_DOWN,
    WIFI_CONNECTING,
    WIFI_UP,
} wifi_state_t;

typedef enum {
    WIFI_LINK_DOWN,         /* not associated, nothing in progress */
    WIFI_LINK_JOINING,      /* association or DHCP in progress */
    WIFI_LINK_UP,           /* associated and has an IP address */
    WIFI_LINK_FAILED,       /* join failed: wrong password, SSID not found, ... */
} wifi_link_t;

typedef struct {
    wifi_state_t state;
    uint32_t state_since_ms;
    uint32_t connect_timeout_ms;
    uint32_t retry_delay_ms;
    bool connect_now;       /* skip the retry delay for the first attempt */
    uint32_t offline_since_ms;  /* start, or when the link was last lost */
} wifi_monitor_t;

void wifi_monitor_init(wifi_monitor_t *monitor, uint32_t now_ms,
                       uint32_t connect_timeout_ms, uint32_t retry_delay_ms);

/* Returns true when the caller should start a connect attempt now. */
bool wifi_monitor_update(wifi_monitor_t *monitor, uint32_t now_ms, wifi_link_t link);

/* Call when starting the connect attempt failed outright; the next one follows after the retry delay. */
void wifi_monitor_connect_failed(wifi_monitor_t *monitor, uint32_t now_ms);

static inline bool wifi_monitor_is_up(const wifi_monitor_t *monitor) {
    return monitor->state == WIFI_UP;
}

/* How long the link has been down without interruption: since start or since it was lost; 0 while up. */
static inline uint32_t wifi_monitor_offline_ms(const wifi_monitor_t *monitor, uint32_t now_ms) {
    return monitor->state == WIFI_UP ? 0 : now_ms - monitor->offline_since_ms;
}

#endif
