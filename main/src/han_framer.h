#ifndef HAN_FRAMER_H
#define HAN_FRAMER_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Splits the HAN UART byte stream into telegrams. A telegram is everything up to and including the
 * terminating '!' (the CRC that follows it on the wire ends up at the start of the next telegram,
 * where the JSON formatter ignores it).
 */

#define HAN_TELEGRAM_END '!'

typedef enum {
    HAN_FRAMER_PENDING,     /* byte consumed, no telegram yet */
    HAN_FRAMER_COMPLETE,    /* a telegram is ready in han_framer_telegram() */
    HAN_FRAMER_TOO_LONG,    /* the telegram did not fit; it is dropped up to its '!' */
} han_framer_result_t;

typedef struct {
    char *buf;
    size_t capacity;
    size_t length;
    bool discarding;        /* dropping bytes until the next '!' */
} han_framer_t;

/* `buf` holds a telegram of at most capacity - 1 bytes plus a NUL terminator. */
void han_framer_init(han_framer_t *framer, char *buf, size_t capacity);

/* Drops the telegram in progress and every byte up to and including the next '!'. */
void han_framer_discard(han_framer_t *framer);

han_framer_result_t han_framer_push(han_framer_t *framer, char ch);

/*
 * The NUL-terminated telegram, including its '!', after han_framer_push() returned
 * HAN_FRAMER_COMPLETE. Valid until the next push.
 */
static inline const char *han_framer_telegram(const han_framer_t *framer) {
    return framer->buf;
}

#endif
