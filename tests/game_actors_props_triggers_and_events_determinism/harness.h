/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ACTOR_WORLD_HARNESS_H
#define ACTOR_WORLD_HARNESS_H
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

enum { POISON_A = 0xA5, POISON_B = 0x5A, RATE_COUNT = 4 };

extern const int g_tickRates[RATE_COUNT];

/** The digest of one run: FNV-1a over the values a suite puts in, never over addresses. */
typedef struct Digest {
    uint64_t value;
} Digest;

void Digest_Start(Digest *digest);
void Digest_Int(Digest *digest, int64_t value);
void Digest_Float(Digest *digest, float value);

/** Game time units one frame passes when the engine ticks at this rate, two ticks to a frame. */
float Harness_FrameStep(int tickRate);

/** Fills the world record with a byte, then lets the real scene loader reset it up to its first
 * pack read. */
void Harness_FreshWorld(unsigned char poison);

/** Runs the real scene loader over the world as it stands, up to its first pack read. */
void Harness_ReloadScene(void);

/** A heap block filled with a byte, so a field no code wrote differs between the two runs. */
void *Harness_Poisoned(size_t size, unsigned char poison);

/** Runs a suite input over both fills, checks the digests agree and returns the digest. */
uint64_t Harness_Deterministic(uint64_t (*run)(int input, unsigned char poison), int input,
                               const char *what);

void Suite_Props(void);
void Suite_Triggers(void);
void Suite_Events(void);
void Suite_Animation(void);

#endif
