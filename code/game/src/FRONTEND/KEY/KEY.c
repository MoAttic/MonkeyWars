/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character key lookups over the seventeen entry character roster table.
 */
#include "TYPES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RUNTIME_GLOBALS.H"

/** Number of characters in the roster table. */
static constexpr s32 KEY_ROSTER_COUNT = 17;

/** Roster table: each row holds the character key and its preview model. */

/** Declared here because the shared selection state header is far heavier than this unit needs. */
s32 Key_FindCharacterPreviewRow(s32 key);

/**
 * Finds the roster row of a key.
 * @param key Character key to look up.
 * @return Row of the first roster entry holding the key, or -1 when the key is not in the roster.
 */
static s32 key_find_row(s32 key) {
    for (s32 i = 0; i < KEY_ROSTER_COUNT; i++) {
        if (g_frontendKeyEntries[i].key == key) {
            return i;
        }
    }
    return -1;
}

/**
 * Looks up the roster index of a character number, the number the match settings and the name tables go by.
 * @param character Character number, never a character key.
 * @return Roster index of the character, 0 when the roster has no such character.
 */
s32 Key_FindKeyIndex(s32 character) {
    for (s32 i = 0; i < KEY_ROSTER_COUNT; i++) {
        if (g_frontendKeyEntries[i].characterIndex == character) {
            return i;
        }
    }
    return 0;
}

/**
 * Looks up the preview row of a character key.
 * @param key Character key.
 * @return Roster row of the key, 0 when the key is not in the roster.
 */
s32 Key_FindCharacterPreviewRow(s32 key) {
    const s32 row = key_find_row(key);

    return row < 0 ? 0 : row;
}

/**
 * Looks up the preview model of a character key.
 * @param key Character key.
 * @return Preview model word of the key, 0 when the key is not in the roster.
 */
s32 Key_GetCharacterPreviewModel(s32 key) {
    const s32 row = key_find_row(key);

    return row < 0 ? 0 : g_frontendKeyEntries[row].characterIndex;
}
