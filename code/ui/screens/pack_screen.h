/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The showcase of one mod pack: its characters, weapons and levels on one screen, with the
 * chosen one turning or pictured in the upper bay. It shows and changes nothing. A part the pack
 * lacks takes no room. The lists are those of Pack_AdditiveAt, read at every build.
 */
#ifndef UI_SCREENS_PACK_SCREEN_H
#define UI_SCREENS_PACK_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/pack_parts.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner id registered in screens.h. */
#define PACK_SCREEN_OWNER 20052

/** The rows that take the cursor: GO BACK, the scroll tab of a part and the squares,
 * PACK_ROW_STRIDE to a part. */
enum { PACK_ROW_BACK = 1, PACK_ROW_TAB = 2, PACK_ROW_CELL = 100, PACK_ROW_STRIDE = 4096 };

/** The most levels whose plans a build may ask for: the squares of two rows and the one in the bay.
 */
enum { PACK_SCREEN_PLANS = 9 };

/** Gives the row of the square of the shown entry nth of a part. */
static inline int PackScreen_Cell(Pack_Part part, int nth) {
    return PACK_ROW_CELL + (int)part * PACK_ROW_STRIDE + nth;
}

/** What the game draws for the screen. */
typedef struct PackScreenShown {
    Pack_Part part;                    /* the part of the chosen entry */
    int number;                        /* the pack character or weapon number, -1 for a level */
    uint32_t plans[PACK_SCREEN_PLANS]; /* the levels on show that bring no picture and so show their
                                          plan */
    int plan_count;
} PackScreenShown;

/**
 * Opens the showcase of a pack, or turns the open one to it.
 * @param id The id of the pack.
 * @param part The part whose entry takes the cursor, PACK_PART_COUNT for the first part the pack
 * has.
 * @param entry The id of that entry, nullptr for the first one.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a pack that is unknown, off or without an entry to
 * show and for a part or an entry it has not, or the refusal of the screen. A refusal leaves the
 * open showcase as it was.
 */
int PackScreen_Open(const char *id, Pack_Part part, const char *entry);

/**
 * Takes one menu action of the screen.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or the status of the screen.
 */
int PackScreen_Action(const MwuiAction *action);

/**
 * Tells what the screen shows while it is on top of the menu.
 * @param out Receives it.
 * @return False when the screen is not on top or its pack is gone.
 */
bool PackScreen_Shown(PackScreenShown *out);

/**
 * Says whether the picture of a level's plan stands under the key "plan/<level>", so a build may
 * name it.
 * @param level The level number.
 * @param stands True once it is added to the screen's pictures, false before it leaves them.
 * @return True when this changed what the screen may show.
 */
bool PackScreen_PlanStands(uint32_t level, bool stands);

/**
 * Finds the picture of the menu camera that stands a pack weapon in the middle of the upper bay.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a target with no pixels.
 */
int PackScreen_WeaponPicture(float target_w, float target_h, MwuiRect *out);

/** Registers the screen. */
void UI_ScreensPack(void);

#ifdef __cplusplus
}
#endif

#endif
