#include "byte_ring.h"
#include "test_util.h"

static void empty_ring_has_nothing_to_get(void) {
    volatile uint8_t storage[4];
    byte_ring_t r;
    byte_ring_init(&r, storage, sizeof(storage));

    uint8_t b = 0xAA;
    CHECK(!byte_ring_get(&r, &b));
    CHECK(b == 0xAA);
    CHECK(!r.overflow);
}

static void bytes_come_out_in_order(void) {
    volatile uint8_t storage[8];
    byte_ring_t r;
    byte_ring_init(&r, storage, sizeof(storage));

    CHECK(byte_ring_put(&r, 1));
    CHECK(byte_ring_put(&r, 2));
    CHECK(byte_ring_put(&r, 3));

    uint8_t b;
    CHECK(byte_ring_get(&r, &b) && b == 1);
    CHECK(byte_ring_get(&r, &b) && b == 2);
    CHECK(byte_ring_get(&r, &b) && b == 3);
    CHECK(!byte_ring_get(&r, &b));
}

static void full_ring_drops_new_bytes_and_flags_overflow(void) {
    volatile uint8_t storage[4];    /* holds 3 bytes */
    byte_ring_t r;
    byte_ring_init(&r, storage, sizeof(storage));

    CHECK(byte_ring_put(&r, 1));
    CHECK(byte_ring_put(&r, 2));
    CHECK(byte_ring_put(&r, 3));
    CHECK(!r.overflow);
    CHECK(!byte_ring_put(&r, 4));
    CHECK(r.overflow);

    uint8_t b;
    CHECK(byte_ring_get(&r, &b) && b == 1);
    CHECK(byte_ring_get(&r, &b) && b == 2);
    CHECK(byte_ring_get(&r, &b) && b == 3);
    CHECK(!byte_ring_get(&r, &b));

    /* Space is available again once drained. */
    CHECK(byte_ring_put(&r, 5));
    CHECK(byte_ring_get(&r, &b) && b == 5);
}

static void wraps_around_many_times(void) {
    volatile uint8_t storage[5];
    byte_ring_t r;
    byte_ring_init(&r, storage, sizeof(storage));

    uint8_t next_in = 0, next_out = 0;
    for (int round = 0; round < 100; ++round) {
        int n = 1 + round % 4;      /* 1..4 = up to full capacity */
        for (int i = 0; i < n; ++i) {
            CHECK(byte_ring_put(&r, next_in++));
        }
        uint8_t b;
        for (int i = 0; i < n; ++i) {
            CHECK(byte_ring_get(&r, &b) && b == next_out);
            next_out++;
        }
        CHECK(!byte_ring_get(&r, &b));
    }
    CHECK(!r.overflow);
}

int main(void) {
    printf("byte_ring\n");
    RUN_TEST(empty_ring_has_nothing_to_get);
    RUN_TEST(bytes_come_out_in_order);
    RUN_TEST(full_ring_drops_new_bytes_and_flags_overflow);
    RUN_TEST(wraps_around_many_times);
    return TEST_RESULT();
}
