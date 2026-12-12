#include "wifi_monitor.h"
#include "test_util.h"

#define TIMEOUT 30000u
#define RETRY   5000u

static void first_update_connects_immediately(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 1000, TIMEOUT, RETRY);

    CHECK(m.state == WIFI_DOWN);
    CHECK(wifi_monitor_update(&m, 1000, WIFI_LINK_DOWN));
    CHECK(m.state == WIFI_CONNECTING);
}

static void connecting_becomes_up_when_link_is_up(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));

    CHECK(!wifi_monitor_update(&m, 100, WIFI_LINK_JOINING));
    CHECK(m.state == WIFI_CONNECTING);
    CHECK(!wifi_monitor_is_up(&m));
    CHECK(!wifi_monitor_update(&m, 200, WIFI_LINK_UP));
    CHECK(wifi_monitor_is_up(&m));
}

static void failed_attempt_retries_after_delay(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));

    CHECK(!wifi_monitor_update(&m, 500, WIFI_LINK_FAILED));
    CHECK(m.state == WIFI_DOWN);
    CHECK(!wifi_monitor_update(&m, 500 + RETRY - 1, WIFI_LINK_FAILED));
    CHECK(wifi_monitor_update(&m, 500 + RETRY, WIFI_LINK_FAILED));
    CHECK(m.state == WIFI_CONNECTING);
}

static void attempt_times_out(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));

    CHECK(!wifi_monitor_update(&m, TIMEOUT - 1, WIFI_LINK_JOINING));
    CHECK(m.state == WIFI_CONNECTING);
    CHECK(!wifi_monitor_update(&m, TIMEOUT, WIFI_LINK_JOINING));
    CHECK(m.state == WIFI_DOWN);
    CHECK(wifi_monitor_update(&m, TIMEOUT + RETRY, WIFI_LINK_DOWN));
}

static void lost_link_reconnects_after_delay(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 100, WIFI_LINK_UP));

    /* Staying up never triggers a connect. */
    CHECK(!wifi_monitor_update(&m, 100000, WIFI_LINK_UP));
    CHECK(wifi_monitor_is_up(&m));

    CHECK(!wifi_monitor_update(&m, 200000, WIFI_LINK_DOWN));
    CHECK(m.state == WIFI_DOWN);
    CHECK(!wifi_monitor_update(&m, 200000 + RETRY - 1, WIFI_LINK_DOWN));
    CHECK(wifi_monitor_update(&m, 200000 + RETRY, WIFI_LINK_DOWN));
}

static void joining_or_failed_link_counts_as_lost(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 1, WIFI_LINK_UP));
    CHECK(!wifi_monitor_update(&m, 2, WIFI_LINK_JOINING));    /* e.g. lost its IP address */
    CHECK(m.state == WIFI_DOWN);

    CHECK(wifi_monitor_update(&m, 2 + RETRY, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 3 + RETRY, WIFI_LINK_UP));
    CHECK(!wifi_monitor_update(&m, 4 + RETRY, WIFI_LINK_FAILED));
    CHECK(m.state == WIFI_DOWN);
}

static void spontaneous_rejoin_while_down_is_accepted(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 1, WIFI_LINK_UP));
    CHECK(!wifi_monitor_update(&m, 2, WIFI_LINK_DOWN));

    CHECK(!wifi_monitor_update(&m, 3, WIFI_LINK_UP));
    CHECK(wifi_monitor_is_up(&m));
}

static void connect_start_failure_waits_for_retry(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    wifi_monitor_connect_failed(&m, 0);

    CHECK(m.state == WIFI_DOWN);
    CHECK(!wifi_monitor_update(&m, RETRY - 1, WIFI_LINK_DOWN));
    CHECK(wifi_monitor_update(&m, RETRY, WIFI_LINK_DOWN));
}

static void survives_millisecond_counter_wrap(void) {
    wifi_monitor_t m;
    uint32_t start = UINT32_MAX - 1000;
    wifi_monitor_init(&m, start, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, start, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, start, WIFI_LINK_FAILED));

    CHECK(!wifi_monitor_update(&m, start + RETRY - 1, WIFI_LINK_DOWN));   /* wraps past 0 */
    CHECK(wifi_monitor_update(&m, start + RETRY, WIFI_LINK_DOWN));
}

static void offline_time_counts_from_start(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 1000, TIMEOUT, RETRY);

    CHECK(wifi_monitor_offline_ms(&m, 1000) == 0);
    /* Failed attempts and retries do not reset it. */
    CHECK(wifi_monitor_update(&m, 1000, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 2000, WIFI_LINK_FAILED));
    CHECK(wifi_monitor_update(&m, 2000 + RETRY, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 2000 + RETRY + TIMEOUT, WIFI_LINK_JOINING));
    CHECK(wifi_monitor_offline_ms(&m, 300000) == 299000);
}

static void offline_time_is_zero_while_up(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 100, WIFI_LINK_UP));

    CHECK(wifi_monitor_offline_ms(&m, 100) == 0);
    CHECK(wifi_monitor_offline_ms(&m, 1000000) == 0);
}

static void offline_time_restarts_when_link_is_lost(void) {
    wifi_monitor_t m;
    wifi_monitor_init(&m, 0, TIMEOUT, RETRY);
    CHECK(wifi_monitor_update(&m, 0, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 100, WIFI_LINK_UP));
    CHECK(!wifi_monitor_update(&m, 500000, WIFI_LINK_DOWN));

    CHECK(wifi_monitor_offline_ms(&m, 500000) == 0);
    CHECK(wifi_monitor_offline_ms(&m, 560000) == 60000);
    /* Reconnecting and losing it again restarts the count once more. */
    CHECK(wifi_monitor_update(&m, 500000 + RETRY, WIFI_LINK_DOWN));
    CHECK(!wifi_monitor_update(&m, 510000, WIFI_LINK_UP));
    CHECK(!wifi_monitor_update(&m, 520000, WIFI_LINK_DOWN));
    CHECK(wifi_monitor_offline_ms(&m, 530000) == 10000);
}

int main(void) {
    printf("wifi_monitor\n");
    RUN_TEST(first_update_connects_immediately);
    RUN_TEST(connecting_becomes_up_when_link_is_up);
    RUN_TEST(failed_attempt_retries_after_delay);
    RUN_TEST(attempt_times_out);
    RUN_TEST(lost_link_reconnects_after_delay);
    RUN_TEST(joining_or_failed_link_counts_as_lost);
    RUN_TEST(spontaneous_rejoin_while_down_is_accepted);
    RUN_TEST(connect_start_failure_waits_for_retry);
    RUN_TEST(survives_millisecond_counter_wrap);
    RUN_TEST(offline_time_counts_from_start);
    RUN_TEST(offline_time_is_zero_while_up);
    RUN_TEST(offline_time_restarts_when_link_is_lost);
    return TEST_RESULT();
}
