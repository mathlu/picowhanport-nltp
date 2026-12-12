#include "wifi_monitor.h"

static void enter(wifi_monitor_t *m, wifi_state_t state, uint32_t now_ms) {
    if (m->state == WIFI_UP && state != WIFI_UP) {
        m->offline_since_ms = now_ms;
    }
    m->state = state;
    m->state_since_ms = now_ms;
}

void wifi_monitor_init(wifi_monitor_t *monitor, uint32_t now_ms,
                       uint32_t connect_timeout_ms, uint32_t retry_delay_ms) {
    monitor->connect_timeout_ms = connect_timeout_ms;
    monitor->retry_delay_ms = retry_delay_ms;
    monitor->connect_now = true;
    monitor->offline_since_ms = now_ms;
    monitor->state = WIFI_DOWN;
    monitor->state_since_ms = now_ms;
}

bool wifi_monitor_update(wifi_monitor_t *monitor, uint32_t now_ms, wifi_link_t link) {
    /* Unsigned subtraction stays correct when the millisecond counter wraps. */
    uint32_t elapsed = now_ms - monitor->state_since_ms;

    switch (monitor->state) {
        case WIFI_UP:
            if (link != WIFI_LINK_UP) {
                enter(monitor, WIFI_DOWN, now_ms);
            }
            return false;

        case WIFI_CONNECTING:
            if (link == WIFI_LINK_UP) {
                enter(monitor, WIFI_UP, now_ms);
            } else if (link == WIFI_LINK_FAILED || elapsed >= monitor->connect_timeout_ms) {
                enter(monitor, WIFI_DOWN, now_ms);
            }
            return false;

        case WIFI_DOWN:
            if (link == WIFI_LINK_UP) {
                /* The driver rejoined on its own. */
                enter(monitor, WIFI_UP, now_ms);
                return false;
            }
            if (monitor->connect_now || elapsed >= monitor->retry_delay_ms) {
                monitor->connect_now = false;
                enter(monitor, WIFI_CONNECTING, now_ms);
                return true;
            }
            return false;
    }
    return false;
}

void wifi_monitor_connect_failed(wifi_monitor_t *monitor, uint32_t now_ms) {
    enter(monitor, WIFI_DOWN, now_ms);
}
