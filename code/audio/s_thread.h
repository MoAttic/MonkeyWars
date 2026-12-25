/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lock free command ring that carries every sound command from the simulation thread to the audio side.
 */
#ifndef S_THREAD_H
#define S_THREAD_H

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

constexpr size_t S_COMMAND_PAYLOAD = 48;
constexpr size_t S_COMMAND_RING_DEFAULT = 1024;
constexpr size_t S_CACHE_LINE = 64;

/**
 * One sound command.
 * @behavior Holds a kind chosen by the mixer and a fixed payload that belongs to that kind.
 * @invariant size never exceeds S_COMMAND_PAYLOAD.
 */
typedef struct S_Command {
    uint32_t kind;
    uint32_t size; /* payload bytes used */
    unsigned char payload[S_COMMAND_PAYLOAD];
} S_Command;

/**
 * The single producer, single consumer ring.
 * @behavior The producer alone writes tail and the consumer alone writes head. A cache line of padding after
 * each keeps the two on different lines.
 * @invariant Release on the write and acquire on the read order a record before its index.
 */
typedef struct S_CommandRing {
    _Atomic size_t head;
    unsigned char head_line[S_CACHE_LINE];
    _Atomic size_t tail;
    unsigned char tail_line[S_CACHE_LINE];
    size_t mask;
    S_Command *slots;
} S_CommandRing;

/**
 * Starts an empty ring.
 * @param ring The ring.
 * @param capacity Records held, rounded up to a power of two of at least 2.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null ring or MOTECH_ERR_NOMEM.
 */
int S_CommandRingInit(S_CommandRing *ring, size_t capacity);

/**
 * Releases a ring.
 * @param ring The ring, may be null.
 */
void S_CommandRingFree(S_CommandRing *ring);

/**
 * Pushes a record, producer only, never blocks.
 * @param ring The ring.
 * @param command The record, copied.
 * @return MOTECH_OK or MOTECH_ERR_FULL with nothing written.
 */
int S_CommandRingPush(S_CommandRing *ring, const S_Command *command);

/**
 * Pops a record, consumer only.
 * @param ring The ring.
 * @param command Receives the record.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND when the ring is empty.
 */
int S_CommandRingPop(S_CommandRing *ring, S_Command *command);

/**
 * Counts the records waiting.
 * @param ring The ring.
 * @return Records pushed and not yet popped, 0 for a null or released ring.
 */
size_t S_CommandRingCount(const S_CommandRing *ring);

/**
 * Gives the ring size.
 * @param ring The ring.
 * @return Records the ring holds at once, 0 for a null or released ring.
 */
size_t S_CommandRingCapacity(const S_CommandRing *ring);

#endif
