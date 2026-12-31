/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who stands on character select of a Trial. It needs nothing else of the Trials, so every header of the menus may ask it.
 */
#ifndef TRIALS_ROSTER_H
#define TRIALS_ROSTER_H

#include <stdbool.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Whose fighters a campaign is played with. */
typedef enum TrialsRoster {
    TRIALS_ROSTER_CARTRIDGE, /* the fighters of the cartridge */
    TRIALS_ROSTER_PACK,      /* the fighters of the pack of the campaign */
    TRIALS_ROSTER_ANY        /* every fighter */
} TrialsRoster;

/** How character select shows a fighter. */
typedef enum TrialsShow {
    TRIALS_SHOW_OPEN,  /* it may be chosen */
    TRIALS_SHOW_FADED, /* it is there, faded, and may not be chosen */
    TRIALS_SHOW_HIDDEN /* its square is empty */
} TrialsShow;

/**
 * The one rule of who stands on character select of a Trial:
 * the campaign of the cartridge fades every fighter of a pack, the campaign of a pack shows its own fighters alone, and The Netherscape
 * show everyone who is unlocked.
 * @param roster Whose fighters the campaign is played with.
 * @param own The pack of the campaign, empty for none.
 * @param pack The pack of the fighter, empty for one of the cartridge.
 * @param unlocked The player has the fighter. A campaign of a pack fades an own fighter that is locked.
 * @return How the fighter shows.
 */
static inline TrialsShow TrialsRoster_Show(TrialsRoster roster, const char *own, const char *pack, bool unlocked) {
    switch (roster) {
    case TRIALS_ROSTER_CARTRIDGE:
        if (pack[0] != '\0') {
            return TRIALS_SHOW_FADED;
        }
        break;
    case TRIALS_ROSTER_PACK:
        if (strcmp(pack, own) != 0) {
            return TRIALS_SHOW_HIDDEN;
        }
        return unlocked ? TRIALS_SHOW_OPEN : TRIALS_SHOW_FADED;
    case TRIALS_ROSTER_ANY:
        break;
    }
    return unlocked ? TRIALS_SHOW_OPEN : TRIALS_SHOW_HIDDEN;
}

#ifdef __cplusplus
}
#endif

#endif
