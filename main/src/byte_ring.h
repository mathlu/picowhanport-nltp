#ifndef BYTE_RING_H
#define BYTE_RING_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Single-producer / single-consumer byte FIFO for handing bytes from an interrupt handler to the main
 * loop on a single core. The producer only writes `head`, the consumer only writes `tail`, so neither
 * side needs to disable interrupts. Holds at most size - 1 bytes.
 */
typedef struct {
    volatile uint8_t *data;
    uint32_t size;
    volatile uint32_t head;     /* next slot to write; producer only */
    volatile uint32_t tail;     /* next slot to read; consumer only */
    volatile bool overflow;     /* set by the producer when a byte was dropped */
} byte_ring_t;

static inline void byte_ring_init(byte_ring_t *ring, volatile uint8_t *data, uint32_t size) {
    ring->data = data;
    ring->size = size;
    ring->head = 0;
    ring->tail = 0;
    ring->overflow = false;
}

/* Producer side. Drops the byte and sets `overflow` when the ring is full. */
static inline bool byte_ring_put(byte_ring_t *ring, uint8_t byte) {
    uint32_t next = (ring->head + 1) % ring->size;
    if (next == ring->tail) {
        ring->overflow = true;
        return false;
    }
    ring->data[ring->head] = byte;
    ring->head = next;
    return true;
}

/* Consumer side. */
static inline bool byte_ring_get(byte_ring_t *ring, uint8_t *byte) {
    if (ring->tail == ring->head) {
        return false;
    }
    *byte = ring->data[ring->tail];
    ring->tail = (ring->tail + 1) % ring->size;
    return true;
}

#endif
