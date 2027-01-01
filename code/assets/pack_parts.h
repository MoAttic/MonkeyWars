/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The three parts of a content pack as its page and the pack command count them: its characters, weapons and levels.
 * Header only, so a program that counts none links nothing for it.
 */
#ifndef PACK_PARTS_H
#define PACK_PARTS_H

#include <stddef.h>

#include "assets/pack_additive.h"
#include "qcommon/com_game.h"
#include "qcommon/com_matchspec.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The parts, in the order the page lists them. */
typedef enum Pack_Part {
    PACK_PART_CHARACTERS,
    PACK_PART_WEAPONS,
    PACK_PART_LEVELS,
    PACK_PART_COUNT
} Pack_Part;

/** Rage Wars among the content packs. It is the game itself, so it is no additive pack and is always on. */
#define PACK_RAGE_WARS_ID COM_GAME_RAGEWARS
#define PACK_RAGE_WARS_TITLE "Turok Rage Wars"

/** What the cartridge holds. Two of its character ids, 15 and 16, have no row in the roster. */
enum {
    PACK_RAGE_WARS_CHARACTERS = COM_MATCH_CHARACTERS - 2,
    PACK_RAGE_WARS_WEAPONS = COM_MATCH_WEAPONS,
    PACK_RAGE_WARS_LEVELS = COM_MATCH_LEVELS
};

/** Counts the entries of a part, the ones no page counts among them. */
static inline size_t Pack_PartTotal(const Pack_Additive *pack, Pack_Part part) {
    if (part == PACK_PART_CHARACTERS)
        return pack->character_count;
    return part == PACK_PART_WEAPONS ? pack->weapon_count : pack->arena_count;
}

/**
 * Tells whether the entry at a place counts. An entry that did not load and a boss body do not. A pack
 * that is off hides all its entries, so there only the failed ones and the bosses stay out.
 */
static inline bool Pack_PartShown(const Pack_Additive *pack, Pack_Part part, size_t at) {
    bool failed, hidden, boss = false;
    if (part == PACK_PART_CHARACTERS) {
        failed = pack->characters[at].failed;
        hidden = pack->characters[at].hidden;
        boss = pack->characters[at].boss;
    } else if (part == PACK_PART_WEAPONS) {
        failed = pack->weapons[at].failed;
        hidden = pack->weapons[at].hidden;
    } else {
        failed = pack->arenas[at].failed;
        hidden = pack->arenas[at].hidden;
    }
    const bool listed = pack->off || !hidden;
    return !failed && !boss && listed;
}

/** Counts the entries of a part that are shown. */
static inline size_t Pack_PartCount(const Pack_Additive *pack, Pack_Part part) {
    size_t count = 0;
    for (size_t i = 0; i < Pack_PartTotal(pack, part); ++i)
        count += Pack_PartShown(pack, part, i);
    return count;
}

#ifdef __cplusplus
}
#endif

#endif
