/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Seeded player badges: one number fills the awards, the statistics and the unlocks of a player profile.
 *
 * The record is the 400 byte profile the cartridge keeps, in host order. Equal seeds and slots give equal records on
 * every build and platform. The generator is SplitMix64, written out here so the bytes depend on this file alone.
 */
#ifndef COM_BADGE_SEED_H
#define COM_BADGE_SEED_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The profile record and the offsets the seed writes. */
enum {
    COM_PROFILE_BYTES = 400,
    COM_PROFILE_PLAYS = 0x26,      /* 36 bytes, matches played by character */
    COM_PROFILE_AWARDS = 0x4A,     /* 36 badge bits, then 14 medal bits */
    COM_PROFILE_CHARACTERS = 0x51, /* 19 character bits */
    COM_PROFILE_TRIALS = 0x54,     /* 36 trial bits */
    COM_PROFILE_TOTALS = 0x6C,     /* three 32 bit totals: kills, wins and deaths */
    COM_PROFILE_UNLOCKS = 0x79,    /* 16 unlock bits */
    COM_SEED_TOTALS = 3,
    COM_SEED_BADGES = 36,
    COM_SEED_MEDALS = 14,
    COM_SEED_CHARACTERS = 19,
    COM_SEED_UNLOCKS = 16
};

/**
 * Writes the awards, statistics and unlocks of one player over a profile. The other fields stay as they are, and what a
 * new profile already has unlocked stays unlocked.
 * @param record COM_PROFILE_BYTES bytes in host order.
 * @param slot Zero based player. Each slot draws its own values.
 * @param seed The seed, above 0.
 */
void Com_BadgeSeedApply(uint8_t *record, int slot, uint32_t seed);

#ifdef __cplusplus
}
#endif

#endif
