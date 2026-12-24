/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A Controller Pak card whose four players hold seeded badges (com_badge_seed.h).
 */
#ifndef IN_PAK_SEED_H
#define IN_PAK_SEED_H

#include <stdint.h>

#include "in_cpak.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds a whole card: a formatted image with one player note, players PLAYER1 to PLAYER4. Equal seeds give equal bytes.
 * @param image Receives IN_CPAK_BYTES bytes.
 * @param seed The badge seed, above 0.
 */
void IN_PakSeedCard(uint8_t *image, uint32_t seed);

#ifdef __cplusplus
}
#endif

#endif
