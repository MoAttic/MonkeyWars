/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_DETERMINISM_HARNESS_H
#define SYS_DETERMINISM_HARNESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** The running digest of one scenario and the facts of the process it runs in. */
typedef struct Run {
    uint64_t digest;
    unsigned char poison; /* The byte every fresh allocation, buffer and dead stack frame holds. */
    bool first; /* The first pass of a process. The second one only proves nothing grows. */
} Run;

/* The tick rates the timing checks sweep. */
enum { RATE_COUNT = 4 };
extern const uint32_t test_rates[RATE_COUNT];

void Digest_Bytes(Run *run, const void *bytes, size_t size);
void Digest_Number(Run *run, uint64_t number);
void Digest_Text(Run *run, const char *text);

/* Sets a variable for the process and for SDL, which keeps its own copy. NULL removes it. */
void Test_Env(const char *name, const char *value);

void Scenario_Files(Run *run);
void Scenario_Core(Run *run);
void Scenario_Ticks(Run *run);
void Scenario_Wake(Run *run);
void Scenario_Crash(Run *run);

/* Runs a scenario in two fresh poisoned processes and checks that their digests are the same. */
void Harness_Run(const char *name, void (*scenario)(Run *run));

#endif
