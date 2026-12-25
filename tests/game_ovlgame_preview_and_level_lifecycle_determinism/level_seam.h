/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the level seam asks of the test and the test of the seam. */
#ifndef LIFECYCLE_LEVEL_SEAM_H
#define LIFECYCLE_LEVEL_SEAM_H

#include <stddef.h>
#include <stdint.h>

void Seam_NoteInt(int64_t value);
/* Starts the random numbers over and sets the pads that are plugged in and the fill of new heap
 * blocks. */
void Seam_Reset(uint32_t seed, int pads, unsigned char fill);
int Seam_LiveBlocks(void);

void Test_InitInput(void *tuning, const void *profile);
void Test_ResetForRound(void *player, int32_t character);
void *Test_PackSection(int32_t section);

#endif
