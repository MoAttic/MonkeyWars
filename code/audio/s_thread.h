/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_THREAD_H
#define S_THREAD_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The OS audio thread seam. The game posts sound commands (start a voice, set a volume, stop a cue) and never waits:
 * S_ThreadPost pushes a fixed size record onto a lock-free single producer, single consumer ring. The audio thread
 * wakes once a mix period, applies every command posted since its last period in post order, then mixes one period
 * into the device sink. The mixer state lives on the audio thread alone, so neither side ever takes a lock against
 * the other and a slow frame never starves the device.
 *
 * s_threaded turns the OS thread on. With s_threaded 0 the frame loop calls S_ThreadPump once a period and the same
 * ring, apply and mix run on the caller, so both modes share every line of the seam. */

#define S_CVAR_THREADED "s_threaded"
#define S_THREADED_DEFAULT "1"

enum {
    S_COMMAND_PAYLOAD = 48,
    S_THREAD_DEFAULT_COMMANDS = 1024,
    S_CACHE_LINE = 64
};

/* One sound command. kind and the payload's layout belong to the mixer. tick is the simulation tick it was posted on,
 * so a mixer can place it inside its period. */
typedef struct {
    uint32_t kind;
    uint32_t size; /* payload bytes used */
    uint64_t tick;
    unsigned char payload[S_COMMAND_PAYLOAD];
} S_Command;

/* The lock-free ring. The producer alone writes tail, the consumer alone writes head. A cache line of padding after
 * each keeps the two on different lines wherever the ring is allocated, so the sides never share one. Release on the
 * write and acquire on the read order the record before its index. */
typedef struct {
    _Atomic size_t head;
    unsigned char head_line[S_CACHE_LINE];
    _Atomic size_t tail;
    unsigned char tail_line[S_CACHE_LINE];
    size_t mask;
    S_Command *slots;
} S_CommandRing;

/* capacity rounds up to a power of two, at least 2. False when memory ran out. */
bool S_CommandRingInit(S_CommandRing *ring, size_t capacity);
void S_CommandRingFree(S_CommandRing *ring);
/* Producer only. False, with nothing written, when the ring is full. */
bool S_CommandRingPush(S_CommandRing *ring, const S_Command *command);
/* Consumer only. False when the ring is empty. */
bool S_CommandRingPop(S_CommandRing *ring, S_Command *command);
size_t S_CommandRingCount(const S_CommandRing *ring);
size_t S_CommandRingCapacity(const S_CommandRing *ring);

/* Runs on the audio thread for each command, in post order. */
typedef void (*S_ApplyFn)(void *context, const S_Command *command);
/* Runs on the audio thread once a period after the commands: mixes and submits period number `period`. */
typedef void (*S_MixFn)(void *context, uint64_t period);

typedef struct {
    S_ApplyFn apply;
    S_MixFn mix;
    void *context;
    uint64_t period_ns;      /* one mix period, at least 1 ms */
    size_t command_capacity; /* ring records, 0 for S_THREAD_DEFAULT_COMMANDS */
    bool threaded;           /* s_threaded */
} S_ThreadConfig;

typedef struct S_Thread S_Thread;

typedef struct {
    uint64_t posted;  /* commands the ring took */
    uint64_t refused; /* posts a full ring turned away */
    uint64_t applied; /* commands the audio side applied */
    uint64_t periods; /* periods mixed */
    uint64_t late;    /* periods the thread woke so late it skipped ahead instead of catching up */
} S_ThreadStats;

/* Starts the seam, and its OS thread when config->threaded. NULL for a missing mix, a period under 1 ms, no thread or
 * no memory. */
S_Thread *S_ThreadStart(const S_ThreadConfig *config);
/* Stops the thread after it applies what is posted, and frees the seam. NULL is a no-op. */
void S_ThreadStop(S_Thread *thread);
bool S_ThreadIsThreaded(const S_Thread *thread);
/* Producer only, never blocks. False when the ring is full. */
bool S_ThreadPost(S_Thread *thread, const S_Command *command);
/* Posts a command built from its parts. False for a payload over S_COMMAND_PAYLOAD or a full ring. */
bool S_ThreadPostData(S_Thread *thread, uint32_t kind, uint64_t tick, const void *payload, size_t size);
/* Unthreaded: applies what is posted and mixes one period on the caller. Threaded: does nothing. */
void S_ThreadPump(S_Thread *thread);
S_ThreadStats S_ThreadGetStats(const S_Thread *thread);
#endif
