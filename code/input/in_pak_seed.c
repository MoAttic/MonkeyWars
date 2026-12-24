/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A Controller Pak card whose four players hold seeded badges.
 */
#include "in_pak_seed.h"

#include <stdio.h>
#include <string.h>

#include "../qcommon/com_badge_seed.h"
#include "in_pakfmt.h"

static_assert(COM_PROFILE_BYTES == IN_PAKFMT_PROFILE_BYTES, "one profile record");

enum {
    NOTE_PAGES = (IN_PAKFMT_PLAYER_BYTES + IN_CPAK_PAGE - 1) / IN_CPAK_PAGE,
    PROFILE_NAME_BYTES = 8,
    PROFILE_PLAYER = 0x0D,
    PROFILE_LEVELS = 0x18,
    PROFILE_LEVEL_COUNT = 13,
    PROFILE_SETTINGS = 0x189
};

/** RAGE WARS in the letters of the card. */
static const uint8_t note_name[] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};
/** The control settings of a new profile. */
static const uint8_t first_settings[] = {0, 1, 134, 132, 0};

/**
 * Fills one profile: what a new profile holds, then the seeded awards.
 *
 * @param record The profile record in host order, zeroed.
 * @param slot Zero based player.
 * @param seed The badge seed.
 */
static void fill_profile(uint8_t *record, int slot, uint32_t seed) {
    char name[16];
    snprintf(name, sizeof name, "PLAYER%d", slot + 1);
    memcpy(record, name, PROFILE_NAME_BYTES);
    record[PROFILE_PLAYER] = 0xFF;
    memset(record + PROFILE_LEVELS, 2, PROFILE_LEVEL_COUNT);
    memcpy(record + PROFILE_SETTINGS, first_settings, sizeof first_settings);
    Com_BadgeSeedApply(record, slot, seed);
}

/**
 * Builds a whole card with one player note.
 *
 * @param image Receives IN_CPAK_BYTES bytes.
 * @param seed The badge seed, above 0.
 */
void IN_PakSeedCard(uint8_t *image, uint32_t seed) {
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    for (int slot = 0; slot < (int)IN_PAKFMT_PROFILES; ++slot)
        fill_profile(packet + (size_t)slot * IN_PAKFMT_PROFILE_BYTES, slot, seed);
    in_pakfmt_players_encode(packet);

    IN_CpakFormat(image);
    uint8_t *index = image + IN_CPAK_PAGE;
    for (unsigned i = 0; i < NOTE_PAGES; ++i) {
        const unsigned page = IN_CPAK_FIRST_DATA_PAGE + i;
        const unsigned next = i + 1 < NOTE_PAGES ? page + 1 : IN_CPAK_INDEX_END;
        index[page * 2] = (uint8_t)(next >> 8);
        index[page * 2 + 1] = (uint8_t)next;
    }
    IN_CpakIndexSeal(image);
    /* The note: game code NRWE, company 51, first page, the used mark and the name. */
    uint8_t *note = image + (size_t)3 * IN_CPAK_PAGE;
    memcpy(note, "NRWE51", 6);
    note[7] = IN_CPAK_FIRST_DATA_PAGE;
    note[8] = 2;
    memcpy(note + 0x10, note_name, sizeof note_name);
    memcpy(image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE, packet, sizeof packet);
}
