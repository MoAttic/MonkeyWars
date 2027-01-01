/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The record of what a unit asked of its faked collaborators, the digest that compares two runs,
 * and the two poisons a fresh run starts from. Each test is one translation unit that includes this
 * once. */
#ifndef TESTS_GAME_PLAYER_TRACE_H
#define TESTS_GAME_PLAYER_TRACE_H

#include "test_check.h"

#include <stdint.h>
#include <string.h>

enum { TRACE_CAPACITY = 1024, POISON_A = 0xA5, POISON_B = 0x5A };

typedef struct TraceCall {
    int id;
    long first;
    long second;
    long third;
} TraceCall;

static TraceCall g_trace[TRACE_CAPACITY];
static int g_traceCount;
static uint64_t g_digest;

static const int g_tickRates[] = {37, 60, 144, 984};
enum { TICK_RATE_COUNT = sizeof g_tickRates / sizeof g_tickRates[0] };

static inline void Digest_Value(long value) {
    const uint64_t bits = (uint64_t)value;
    for (unsigned shift = 0; shift < 64U; shift += 8U) {
        g_digest = (g_digest ^ ((bits >> shift) & 0xFFU)) * 1099511628211ULL;
    }
}

static inline long Float_Bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return (long)bits;
}

static inline void Trace_Reset(void) {
    memset(g_trace, 0, sizeof g_trace);
    g_traceCount = 0;
}

/* Pointers go in as small identities, never as addresses, so two runs digest alike. */
static inline void Trace(int id, long first, long second, long third) {
    Test_Check(g_traceCount < TRACE_CAPACITY, "the trace has room");
    g_trace[g_traceCount++] = (TraceCall){id, first, second, third};
    Digest_Value(id);
    Digest_Value(first);
    Digest_Value(second);
    Digest_Value(third);
}

static inline int Trace_Count(int id) {
    int count = 0;
    for (int i = 0; i < g_traceCount; ++i) {
        count += g_trace[i].id == id;
    }
    return count;
}

/* The last call of one kind. It must have happened. */
static inline const TraceCall *Trace_Last(int id) {
    for (int i = g_traceCount - 1; i >= 0; --i) {
        if (g_trace[i].id == id) {
            return &g_trace[i];
        }
    }
    Test_Check(0, "the expected call happened");
    return g_trace;
}

/* Runs a suite twice from each poison at every tick rate and requires the digests to agree. */
static inline void Trace_CheckDeterminism(void (*suite)(int poison, int hz)) {
    for (int rate = 0; rate < TICK_RATE_COUNT; ++rate) {
        g_digest = 14695981039346656037ULL;
        suite(POISON_A, g_tickRates[rate]);
        const uint64_t first = g_digest;
        g_digest = 14695981039346656037ULL;
        suite(POISON_B, g_tickRates[rate]);
        Test_Check(first == g_digest, "fresh runs from both poisons digest alike");
    }
}

#endif
