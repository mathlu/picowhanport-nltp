#include "han_framer.h"
#include "han_sample_telegram.h"
#include "test_util.h"

/* Pushes every byte of `s`; returns the result of the last push. */
static han_framer_result_t push_all(han_framer_t *f, const char *s) {
    han_framer_result_t r = HAN_FRAMER_PENDING;
    for (; *s; ++s) {
        r = han_framer_push(f, *s);
    }
    return r;
}

static void pending_until_terminator(void) {
    char buf[16];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(han_framer_push(&f, 'a') == HAN_FRAMER_PENDING);
    CHECK(han_framer_push(&f, 'b') == HAN_FRAMER_PENDING);
    CHECK(han_framer_push(&f, '!') == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "ab!");
}

static void consecutive_telegrams_start_fresh(void) {
    char buf[16];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(push_all(&f, "first!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "first!");
    CHECK(push_all(&f, "2nd!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "2nd!");
    CHECK(push_all(&f, "!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "!");
}

static void sample_telegram_round_trips(void) {
    char buf[2048];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    /* The meter's CRC after '!' lands at the start of the next telegram. */
    CHECK(push_all(&f, "1A2B\r\n" HAN_SAMPLE_TELEGRAM) == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "1A2B\r\n" HAN_SAMPLE_TELEGRAM);
}

static void longest_telegram_that_fits(void) {
    char buf[8];    /* 7 bytes + NUL */
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(push_all(&f, "abcdef!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "abcdef!");
}

static void too_long_telegram_is_dropped_up_to_terminator(void) {
    char buf[8];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(push_all(&f, "abcdefg") == HAN_FRAMER_PENDING);
    CHECK(han_framer_push(&f, 'h') == HAN_FRAMER_TOO_LONG);
    /* The rest of the oversized telegram, including its '!', is swallowed silently. */
    CHECK(push_all(&f, "ijk!") == HAN_FRAMER_PENDING);
    CHECK(push_all(&f, "ok!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "ok!");
}

static void too_long_when_overflowing_byte_is_terminator(void) {
    char buf[8];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(push_all(&f, "abcdefg") == HAN_FRAMER_PENDING);
    CHECK(han_framer_push(&f, '!') == HAN_FRAMER_TOO_LONG);
    /* That '!' ended the telegram, so the next one is not discarded. */
    CHECK(push_all(&f, "ok!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "ok!");
}

static void discard_drops_partial_telegram(void) {
    char buf[16];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    CHECK(push_all(&f, "part") == HAN_FRAMER_PENDING);
    han_framer_discard(&f);
    CHECK(push_all(&f, "ial!") == HAN_FRAMER_PENDING);
    CHECK(push_all(&f, "next!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "next!");
}

static void discard_between_telegrams_drops_the_next_one(void) {
    char buf[16];
    han_framer_t f;
    han_framer_init(&f, buf, sizeof(buf));

    han_framer_discard(&f);
    CHECK(push_all(&f, "lost!") == HAN_FRAMER_PENDING);
    CHECK(push_all(&f, "kept!") == HAN_FRAMER_COMPLETE);
    CHECK_STR_EQ(han_framer_telegram(&f), "kept!");
}

int main(void) {
    printf("han_framer\n");
    RUN_TEST(pending_until_terminator);
    RUN_TEST(consecutive_telegrams_start_fresh);
    RUN_TEST(sample_telegram_round_trips);
    RUN_TEST(longest_telegram_that_fits);
    RUN_TEST(too_long_telegram_is_dropped_up_to_terminator);
    RUN_TEST(too_long_when_overflowing_byte_is_terminator);
    RUN_TEST(discard_drops_partial_telegram);
    RUN_TEST(discard_between_telegrams_drops_the_next_one);
    return TEST_RESULT();
}
