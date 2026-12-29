/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Seeded player badges.
 */
#include "com_badge_seed.h"

#include <string.h>

/** What a new profile has unlocked: characters 0, 5 and 7, and unlocks 0, 2, 3 and 4. */
#define FIRST_CHARACTERS 0xA1u
#define FIRST_UNLOCKS 0x1Du

/**
 * Draws the next number of the sequence.
 *
 * @param state The generator.
 * @return 64 random bits.
 */
static uint64_t draw(uint64_t *state) {
    uint64_t z = *state += UINT64_C(0x9E3779B97F4A7C15);
    z = (z ^ (z >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27U)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31U);
}

/**
 * Writes a run of bits, bit 0 of the run in the lowest bit of the first byte.
 *
 * @param bytes First byte of the bank.
 * @param first Number of the first bit in the bank.
 * @param count Bits to write.
 * @param bits The values.
 */
static void put_bits(uint8_t *bytes, int first, int count, uint64_t bits) {
    for (int i = 0; i < count; ++i) {
        const int at = first + i;
        const unsigned mask = 1u << (unsigned)(at % 8);
        const unsigned kept = bytes[at / 8] & ~mask;
        bytes[at / 8] = (uint8_t)((bits >> (unsigned)i & 1u) ? kept | mask : kept);
    }
}

/**
 * Writes a total in host order.
 *
 * @param at First byte of the field.
 * @param value The total.
 */
static void put_total(uint8_t *at, uint64_t value) {
    const int32_t total = (int32_t)value;
    memcpy(at, &total, sizeof total);
}

/**
 * Writes the awards, statistics and unlocks of one player over a profile.
 *
 * @param record COM_PROFILE_BYTES bytes in host order.
 * @param slot Zero based player.
 * @param seed The seed, above 0.
 */
void Com_BadgeSeedApply(uint8_t *record, int slot, uint32_t seed) {
    uint64_t state = (uint64_t)seed << 32U | (uint32_t)(slot + 1);
    const uint64_t badges = draw(&state) | UINT64_C(1) << (unsigned)(slot % COM_SEED_BADGES);
    put_bits(record + COM_PROFILE_AWARDS, 0, COM_SEED_BADGES, badges);
    put_bits(record + COM_PROFILE_AWARDS, COM_SEED_BADGES, COM_SEED_MEDALS, draw(&state));
    put_bits(record + COM_PROFILE_CHARACTERS, 0, COM_SEED_CHARACTERS, draw(&state) | FIRST_CHARACTERS);
    put_bits(record + COM_PROFILE_TRIALS, 0, COM_SEED_BADGES, draw(&state));
    put_bits(record + COM_PROFILE_UNLOCKS, 0, COM_SEED_UNLOCKS, draw(&state) | FIRST_UNLOCKS);
    for (int i = 0; i < COM_SEED_TOTALS; ++i)
        put_total(record + COM_PROFILE_TOTALS + sizeof(int32_t) * (size_t)i, 1 + draw(&state) % 999);
    /* The badge of a map is earned by winning on it twice, so the counts of the maps agree with the badges. */
    for (int i = 0; i < COM_SEED_BADGES; ++i) {
        const uint64_t plays = draw(&state);
        record[COM_PROFILE_PLAYS + i] = (uint8_t)((badges >> (unsigned)i & 1u) ? 2 + plays % 8 : plays % 2);
    }
}
