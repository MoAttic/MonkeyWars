/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_thread.h"
#include "sys/sys_thread.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* The ring alone at full speed: one producer thread pushes a million numbered records with a checksum payload while
 * the consumer thread pops, and every record must arrive once, in order, untorn. Then the seam: the game thread posts
 * through a small ring against the 1 ms audio thread, retrying refusals, and every command must apply in order. */

enum { RECORDS = 1000000, SEAM_COMMANDS = 50000 };

typedef struct {
    S_CommandRing *ring;
    uint64_t received, errors;
} Reader;

static uint64_t checksum(uint64_t n) {
    return n * UINT64_C(0x9E3779B97F4A7C15) ^ (n >> 7);
}

static int push_records(void *context) {
    S_CommandRing *ring = context;
    for (uint64_t n = 0; n < RECORDS; ++n) {
        S_Command command = {.kind = (uint32_t)n, .size = 16, .tick = n};
        const uint64_t sum = checksum(n);
        memcpy(command.payload, &sum, sizeof sum);
        memcpy(command.payload + 8, &n, sizeof n);
        while (!S_CommandRingPush(ring, &command)) {
        }
    }
    return 0;
}

static int pop_records(void *context) {
    Reader *reader = context;
    S_Command command;
    while (reader->received < RECORDS) {
        if (!S_CommandRingPop(reader->ring, &command))
            continue;
        uint64_t sum, n;
        memcpy(&sum, command.payload, sizeof sum);
        memcpy(&n, command.payload + 8, sizeof n);
        if (command.tick != reader->received || n != reader->received || sum != checksum(n) ||
            command.kind != (uint32_t)n)
            reader->errors++;
        reader->received++;
    }
    return 0;
}

typedef struct {
    uint64_t next, errors;
} Seam;

static void apply(void *context, const S_Command *command) {
    Seam *seam = context;
    if (command->tick != seam->next)
        seam->errors++;
    seam->next++;
}

static void mix(void *context, uint64_t period) {
    (void)context;
    (void)period;
}

int main(void) {
    S_CommandRing ring;
    Test_Check(S_CommandRingInit(&ring, 256), "ring");
    Reader reader = {&ring, 0, 0};
    Sys_Thread *consumer = Sys_ThreadStart("pop", pop_records, &reader);
    Sys_Thread *producer = Sys_ThreadStart("push", push_records, &ring);
    Test_Check(consumer && producer, "threads");
    (void)Sys_ThreadJoin(producer);
    (void)Sys_ThreadJoin(consumer);
    Test_Check(reader.received == RECORDS && reader.errors == 0, "every record arrives once, in order, untorn");
    Test_Check(S_CommandRingCount(&ring) == 0, "the ring ends empty");
    S_CommandRingFree(&ring);

    Seam seam = {0, 0};
    const S_ThreadConfig config = {apply, mix, &seam, 1000000, 64, true};
    S_Thread *thread = S_ThreadStart(&config);
    Test_Check(thread != NULL, "seam");
    uint64_t refused = 0;
    for (uint64_t n = 0; n < SEAM_COMMANDS; ++n)
        while (!S_ThreadPostData(thread, 1, n, NULL, 0))
            refused++;
    S_ThreadStop(thread);
    Test_Check(seam.next == SEAM_COMMANDS && seam.errors == 0, "every command applies in order across the thread");
    (void)refused;
    return EXIT_SUCCESS;
}
