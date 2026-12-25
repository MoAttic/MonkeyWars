/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A Controller Pak card whose four players hold seeded badges.
 */
#include "in_pak_seed.h"

#include <string.h>

#include "../qcommon/com_badge_seed.h"
#include "in_pakfmt.h"

static_assert(COM_PROFILE_BYTES == IN_PAKFMT_PROFILE_BYTES, "one profile record");

enum {
    NOTE_PAGES = (IN_PAKFMT_PLAYER_BYTES + IN_CPAK_PAGE - 1) / IN_CPAK_PAGE,
    PROFILE_NAME_BYTES = 8
};

/** RAGE WARS in the letters of the card. */
static const uint8_t note_name[] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};

/** Game code NRWE and company 51, the first six bytes of the note. */
static const uint8_t note_codes[] = {'N', 'R', 'W', 'E', '5', '1'};

/** The profile names of the four players, each PROFILE_NAME_BYTES long with its end mark. */
static const char profile_names[IN_PAKFMT_PROFILES][PROFILE_NAME_BYTES] = {"PLAYER1", "PLAYER2", "PLAYER3", "PLAYER4"};

/**
 * Fills one profile: what a new profile holds, then the seeded awards.
 *
 * @param record The profile record in host order.
 * @param slot Zero based player.
 * @param seed The badge seed.
 */
static void fill_profile(uint8_t *record, int slot, uint32_t seed) {
    in_pakfmt_profile_blank(record);
    memcpy(record, profile_names[slot], PROFILE_NAME_BYTES);
    Com_BadgeSeedApply(record, slot, seed);
}

/**
 * Builds a whole card with one player note.
 *
 * @param image Receives IN_CPAK_BYTES bytes. A null image is ignored.
 * @param seed The badge seed, above 0.
 */
void IN_PakSeedCard(uint8_t *image, uint32_t seed) {
    if (!image)
        return;
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    for (int slot = 0; slot < (int)IN_PAKFMT_PROFILES; ++slot)
        fill_profile(packet + (size_t)slot * IN_PAKFMT_PROFILE_BYTES, slot, seed);
    in_pakfmt_players_encode(packet);

    IN_CpakFormat(image);
    uint8_t *index = image + IN_CPAK_PAGE;
    for (size_t i = 0; i < NOTE_PAGES; ++i) {
        const size_t page = IN_CPAK_FIRST_DATA_PAGE + i;
        const uint32_t next = i + 1 < NOTE_PAGES ? (uint32_t)page + 1u : IN_CPAK_INDEX_END;
        index[page * 2] = (uint8_t)(next >> 8u);
        index[page * 2 + 1] = (uint8_t)next;
    }
    IN_CpakIndexSeal(image);
    /* The note: game code NRWE, company 51, first page, the used mark and the name. */
    uint8_t *note = image + (size_t)3 * IN_CPAK_PAGE;
    memcpy(note, note_codes, sizeof note_codes);
    note[7] = IN_CPAK_FIRST_DATA_PAGE;
    note[8] = 2;
    memcpy(note + 0x10, note_name, sizeof note_name);
    memcpy(image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE, packet, sizeof packet);
}
