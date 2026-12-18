/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scheduler trace hash (core/n64c_trace_hash.h): known FNV-1a vectors, line order and line framing, and the real
 * scheduler trace of two guest threads hashing to the same value on two runs. This is the correctness check under the
 * determinism oracle that holds the guest thread order fixed while the workers are replaced one by one. */
#include "../core/n64c_internal.h"
#include "../core/n64c_trace_hash.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "trace_hash:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

static OSMesgQueue q;
static OSMesg slots[4];
static OSThread sender, receiver;
static unsigned got;

static void receiver_entry(void *arg)
{
    OSMesg m;
    (void)arg;
    for (;;) {
        osRecvMesg(&q, &m, OS_MESG_BLOCK);
        got++;
    }
}
static void sender_entry(void *arg)
{
    (void)arg;
    for (int i = 0; i < 6; i++) osSendMesg(&q, (OSMesg){.data32 = (u32)i}, OS_MESG_BLOCK);
}
static uint64_t run_once(uint64_t *lines)
{
    N64cConfig cfg = {0};
    N64cTraceHash h;
    n64c_init(&cfg);
    n64c_trace_hash_reset(&h);
    n64c_sched_trace(n64c_trace_hash_sink, &h);
    got = 0;
    osCreateMesgQueue(&q, slots, 4);
    osCreateThread(&receiver, 1, receiver_entry, NULL, NULL, 20);
    osCreateThread(&sender, 2, sender_entry, NULL, NULL, 10);
    osStartThread(&receiver);
    osStartThread(&sender);
    n64c_run_idle();
    CHECK(got == 6);
    n64c_sched_trace(NULL, NULL);
    n64c_shutdown();
    *lines = h.lines;
    return h.value;
}
int main(void)
{
    N64cTraceHash h;
    /* FNV-1a 64: the empty input is the seed and "a" is af63dc4c8601ec8c. A line adds a newline byte. */
    n64c_trace_hash_reset(&h);
    CHECK(h.value == 0xcbf29ce484222325ull && h.lines == 0);
    n64c_trace_hash_byte(&h, 'a');
    CHECK(h.value == 0xaf63dc4c8601ec8cull);
    /* the same lines in another order, or split in another place, hash differently */
    N64cTraceHash a, b, c;
    n64c_trace_hash_reset(&a); n64c_trace_hash_line(&a, "start 1"); n64c_trace_hash_line(&a, "idle 2");
    n64c_trace_hash_reset(&b); n64c_trace_hash_line(&b, "idle 2"); n64c_trace_hash_line(&b, "start 1");
    n64c_trace_hash_reset(&c); n64c_trace_hash_line(&c, "start 1idle 2");
    CHECK(a.value != b.value && a.value != c.value && a.lines == 2 && c.lines == 1);
    /* the real trace of a small guest program is the same on two runs */
    uint64_t lines_one, lines_two;
    const uint64_t one = run_once(&lines_one);
    const uint64_t two = run_once(&lines_two);
    CHECK(lines_one > 6 && lines_one == lines_two && one == two && one != N64C_TRACE_HASH_SEED);
    printf("trace_hash: ok (%llu lines)\n", (unsigned long long)lines_one);
    return 0;
}
