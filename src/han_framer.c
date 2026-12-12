#include "han_framer.h"

void han_framer_init(han_framer_t *framer, char *buf, size_t capacity) {
    framer->buf = buf;
    framer->capacity = capacity;
    framer->length = 0;
    framer->discarding = false;
    if (capacity > 0) {
        buf[0] = '\0';
    }
}

void han_framer_discard(han_framer_t *framer) {
    framer->length = 0;
    framer->discarding = true;
}

han_framer_result_t han_framer_push(han_framer_t *framer, char ch) {
    if (framer->discarding) {
        if (ch == HAN_TELEGRAM_END) {
            framer->discarding = false;
        }
        return HAN_FRAMER_PENDING;
    }

    /* Keep room for `ch` and the NUL terminator. */
    if (framer->length + 1 >= framer->capacity) {
        framer->length = 0;
        framer->discarding = (ch != HAN_TELEGRAM_END);
        return HAN_FRAMER_TOO_LONG;
    }

    framer->buf[framer->length++] = ch;
    if (ch != HAN_TELEGRAM_END) {
        return HAN_FRAMER_PENDING;
    }

    framer->buf[framer->length] = '\0';
    framer->length = 0;
    return HAN_FRAMER_COMPLETE;
}
