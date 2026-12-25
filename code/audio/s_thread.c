/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_thread.h"

#include <stdlib.h>

#include "motech/status.h"

/**
 * Starts an empty ring.
 *
 * @param ring The ring.
 * @param capacity Records held, rounded up to a power of two of at least 2.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null ring or an overflowing size, or MOTECH_ERR_NOMEM.
 */
int S_CommandRingInit(S_CommandRing *ring, size_t capacity)
{
    if (!ring)
        return MOTECH_ERR_INVALID;
    size_t size = 2;
    while (size < capacity) {
        if (size > SIZE_MAX / 2 / sizeof(S_Command))
            return MOTECH_ERR_INVALID;
        size *= 2;
    }
    ring->slots = calloc(size, sizeof *ring->slots);
    if (!ring->slots)
        return MOTECH_ERR_NOMEM;
    ring->mask = size - 1;
    atomic_init(&ring->head, 0);
    atomic_init(&ring->tail, 0);
    return MOTECH_OK;
}

/**
 * Releases a ring.
 *
 * @param ring The ring, may be null.
 */
void S_CommandRingFree(S_CommandRing *ring)
{
    if (!ring)
        return;
    free(ring->slots);
    ring->slots = nullptr;
    ring->mask = 0;
}

/**
 * Pushes a record from the producer without blocking.
 *
 * @param ring The ring.
 * @param command The record, copied.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for bad input or MOTECH_ERR_FULL with nothing written.
 */
int S_CommandRingPush(S_CommandRing *ring, const S_Command *command)
{
    if (!ring || !ring->slots || !command || command->size > S_COMMAND_PAYLOAD)
        return MOTECH_ERR_INVALID;
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    const size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    if (tail - head > ring->mask)
        return MOTECH_ERR_FULL;
    ring->slots[tail & ring->mask] = *command;
    atomic_store_explicit(&ring->tail, tail + 1, memory_order_release);
    return MOTECH_OK;
}

/**
 * Pops a record on the consumer.
 *
 * @param ring The ring.
 * @param command Receives the record.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for bad input or MOTECH_ERR_NOT_FOUND when the ring is empty.
 */
int S_CommandRingPop(S_CommandRing *ring, S_Command *command)
{
    if (!ring || !ring->slots || !command)
        return MOTECH_ERR_INVALID;
    const size_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    if (head == tail)
        return MOTECH_ERR_NOT_FOUND;
    *command = ring->slots[head & ring->mask];
    atomic_store_explicit(&ring->head, head + 1, memory_order_release);
    return MOTECH_OK;
}

/**
 * Counts the records waiting.
 *
 * @param ring The ring.
 * @return Records pushed and not yet popped, 0 for a null or released ring.
 */
size_t S_CommandRingCount(const S_CommandRing *ring)
{
    if (!ring || !ring->slots)
        return 0;
    /* head first: a tail read after it is never behind it, so the difference cannot wrap for a third thread */
    const size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    const size_t waiting = tail - head;
    return waiting > ring->mask ? ring->mask + 1 : waiting;
}

/**
 * Gives the ring size.
 *
 * @param ring The ring.
 * @return Records the ring holds at once, 0 for a null or released ring.
 */
size_t S_CommandRingCapacity(const S_CommandRing *ring)
{
    return ring && ring->slots ? ring->mask + 1 : 0;
}
