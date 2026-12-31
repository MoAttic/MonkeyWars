/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The three parts of a pack as the showcase screen and the pack command show them: its
 * characters, weapons and levels, in the order of their menus. Header only, so a program that shows
 * none links nothing for it.
 */
#ifndef PACK_PARTS_H
#define PACK_PARTS_H

#include <stddef.h>
#include <string.h>

#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The parts, in the order the showcase screen stands them. */
typedef enum Pack_Part {
    PACK_PART_CHARACTERS,
    PACK_PART_WEAPONS,
    PACK_PART_LEVELS,
    PACK_PART_COUNT
} Pack_Part;

/** Names a part as the console types it. */
static inline const char *Pack_PartName(Pack_Part part) {
    static const char *const names[PACK_PART_COUNT] = {"characters", "weapons", "levels"};
    return names[part];
}

/** Gives the list an unlock step names for a part. */
static inline Pack_List Pack_PartList(Pack_Part part) {
    static const Pack_List lists[PACK_PART_COUNT] = {PACK_LIST_CHARACTERS, PACK_LIST_WEAPONS,
                                                     PACK_LIST_ARENAS};
    return lists[part];
}

/** Counts the entries of a part, the ones no page shows among them. */
static inline size_t Pack_PartTotal(const Pack_Additive *pack, Pack_Part part) {
    const size_t totals[PACK_PART_COUNT] = {pack->character_count, pack->weapon_count,
                                            pack->arena_count};
    return totals[part];
}

/** Gives the id of the entry at a place below Pack_PartTotal. */
static inline const char *Pack_PartId(const Pack_Additive *pack, Pack_Part part, size_t at) {
    if (part == PACK_PART_CHARACTERS)
        return pack->characters[at].id;
    return part == PACK_PART_WEAPONS ? pack->weapons[at].id : pack->arenas[at].id;
}

/** Gives the title of the entry at a place below Pack_PartTotal. */
static inline const char *Pack_PartTitle(const Pack_Additive *pack, Pack_Part part, size_t at) {
    if (part == PACK_PART_CHARACTERS)
        return pack->characters[at].title;
    return part == PACK_PART_WEAPONS ? pack->weapons[at].title : pack->arenas[at].title;
}

/**
 * Tells whether the entry at a place stands in the grid and the counts. An entry that did not load
 * and a boss body do not. A pack that is off hides all its entries, so there only the failed ones
 * and the bosses stay out.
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

/** Gives the place of the shown entry nth of a part, or Pack_PartTotal past the last one. */
static inline size_t Pack_PartAt(const Pack_Additive *pack, Pack_Part part, size_t nth) {
    size_t at = 0;
    for (; at < Pack_PartTotal(pack, part); ++at)
        if (Pack_PartShown(pack, part, at) && nth-- == 0)
            break;
    return at;
}

/** Finds which shown entry of a part has an id. -1 for none, also for one that is not shown. */
static inline int Pack_PartFind(const Pack_Additive *pack, Pack_Part part, const char *id) {
    int nth = 0;
    for (size_t i = 0; i < Pack_PartTotal(pack, part); ++i) {
        if (!Pack_PartShown(pack, part, i))
            continue;
        if (strcmp(Pack_PartId(pack, part, i), id) == 0)
            return nth;
        ++nth;
    }
    return -1;
}

/** Tells whether a pack has any entry to show. */
static inline bool Pack_HasShowcase(const Pack_Additive *pack) {
    return Pack_PartCount(pack, PACK_PART_CHARACTERS) + Pack_PartCount(pack, PACK_PART_WEAPONS) +
               Pack_PartCount(pack, PACK_PART_LEVELS) >
           0;
}

#ifdef __cplusplus
}
#endif

#endif
