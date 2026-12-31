/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The box over a Trials map: the window on the arena with the name and the goal of the trial beside it.
 *
 * It is one box for the mission tree of two fighters and for the map of a run, whether one plays it or two. The mission tree of one
 * fighter has none, as on the cartridge: its arena stands in the lower bay of the console.
 *
 * The map keeps its full size and the box floats over the end of it the selector is not in: at the top while the selector is in the
 * lower half and at the foot while it is in the upper half. The selector is the pointer while the pointer is in use, else the cursor.
 * Between the halves lies a band of rows where the box stays where it is. No row of the band is ever under the box, so the box leaves
 * before the selector gets to it, and a box that has moved gives no reason to move back.
 *
 * The game draws the arena under the page. The box is aimed first, the game draws the arena there, and the page follows with the next
 * tick.
 */
#ifndef UI_SCREENS_TRIAL_BOX_H
#define UI_SCREENS_TRIAL_BOX_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The end of the map the box floats over. */
typedef enum TrialBoxSide { TRIAL_BOX_TOP = 0, TRIAL_BOX_FOOT } TrialBoxSide;

/** The rows from the middle between the two places of the box to each edge of the band where the box stays. */
constexpr float TRIAL_BOX_BAND = 16.0f;

/**
 * Finds the box.
 * @param side The end of the map.
 * @param run True on the map of a run, whose box at the foot stands over the steel bar of its buttons.
 * @return The box in cells of the menu grid. It widens with the window.
 */
[[nodiscard]] MwuiCells TrialBox_At(TrialBoxSide side, bool run);

/**
 * Finds the window on the arena in a box.
 * @param box The box.
 * @return The window, which keeps its width and stays at the left end of the box.
 */
[[nodiscard]] MwuiCells TrialBox_Arena(MwuiCells box);

/**
 * Finds where the box goes for a selector.
 * @param side Where it is.
 * @param row The row of cells of the selector.
 * @param run True on the map of a run.
 * @return The other end of the map once the selector is past the band on the side of the box, else side.
 */
[[nodiscard]] TrialBoxSide TrialBox_SideFor(TrialBoxSide side, float row, bool run);

/**
 * Finds the row of cells a point of the window is on.
 * @param map The pixels of the columns of the box over the whole height of the page.
 * @param x The point.
 * @param y The point.
 * @param row Receives the row.
 * @return False for a point beside the map, which moves no box and leaves the row as it is.
 */
[[nodiscard]] bool TrialBox_Row(MwuiRect map, float x, float y, float *row);

/**
 * Tells the box which map it floats over.
 * @param run True for the map of a run.
 */
void TrialBox_Open(bool run);

/**
 * Aims the box for a selector.
 * @param row The row of cells of the selector.
 */
void TrialBox_Point(float row);

/** Gives the box where the game draws the arena. */
[[nodiscard]] MwuiCells TrialBox_Aimed(void);

/** Gives the box where the page shows it. */
[[nodiscard]] MwuiCells TrialBox_Shown(void);

/**
 * Moves the box of the page to where the game draws the arena.
 * @return True when it moved, so the page has to be built again.
 */
[[nodiscard]] bool TrialBox_Follow(void);

#ifdef __cplusplus
}
#endif

#endif
