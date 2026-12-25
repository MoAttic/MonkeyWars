/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GAME_MULTI_MATCH_AND_TRIALS_DETERMINISM_H
#define GAME_MULTI_MATCH_AND_TRIALS_DETERMINISM_H
#include <stddef.h>
#include <stdint.h>

#include "test_check.h"

/** What one run of a scenario saw: an FNV-1a hash of every state and output it added. */
typedef struct Digest {
    uint64_t hash;
    size_t bytes;
} Digest;

/** Adds bytes to a digest. */
void Digest_Add(Digest *digest, const void *data, size_t size);

/** Adds an object to a digest. */
#define DIGEST_ADD(digest, object) Digest_Add((digest), &(object), sizeof(object))

/** The byte this run poisons memory with. */
unsigned char Poison_Fill(void);

/** Fills a large stretch of stack below the caller with the poison byte, so an unset local reads
 * it. */
void Poison_Stack(void);

/** Fills an output buffer with the poison byte, so a field the game does not write shows in the
 * digest. */
void Poison_Buffer(void *buffer, size_t size);

void Scenario_Lifecycle(Digest *digest);
void Scenario_FragTag(Digest *digest);
void Scenario_ClockViews(Digest *digest);
void Scenario_Scoring(Digest *digest);
void Scenario_Limits(Digest *digest);
void Scenario_Scoreboard(Digest *digest);
void Scenario_EndReason(Digest *digest);
void Scenario_Awards(Digest *digest);
void Scenario_Trials(Digest *digest);

#endif
