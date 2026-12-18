/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A running hash of the guest scheduler trace. Every trace line ("start 3", "block-recv 1") is folded in with a newline,
 * so one line moved, dropped or added changes the value. The same order of guest thread events gives the same hash on
 * every host and run. FNV-1a, 64 bit. Pure arithmetic, no allocation, no limit on the number of lines. */
#ifndef N64C_TRACE_HASH_H
#define N64C_TRACE_HASH_H
#include <stdint.h>

typedef struct {
    uint64_t value;
    uint64_t lines;
} N64cTraceHash;

#define N64C_TRACE_HASH_SEED 14695981039346656037ull

static inline void n64c_trace_hash_reset(N64cTraceHash *h)
{
    h->value = N64C_TRACE_HASH_SEED;
    h->lines = 0;
}
static inline void n64c_trace_hash_byte(N64cTraceHash *h, unsigned char byte)
{
    h->value ^= byte;
    h->value *= 1099511628211ull;
}
static inline void n64c_trace_hash_line(N64cTraceHash *h, const char *line)
{
    for (; *line; line++) n64c_trace_hash_byte(h, (unsigned char)*line);
    n64c_trace_hash_byte(h, '\n');
    h->lines++;
}
/* The scheduler trace sink: pass an N64cTraceHash as the user pointer of n64c_sched_trace. */
static inline void n64c_trace_hash_sink(const char *line, void *user) { n64c_trace_hash_line((N64cTraceHash *)user, line); }
#endif
