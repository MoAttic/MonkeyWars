/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The parts of CAREER STATS: 14 rows in three groups on the glass, the window on the most played fighter in the upper bay and
 * the words of the lower bay, with the rank. It shows no badge and no count of unlocks. The page that puts them in its console is in
 * honors_screens.c.
 */
#ifndef UI_SCREENS_HONORS_CAREER_H
#define UI_SCREENS_HONORS_CAREER_H

#include "ui/mwui_menu.h"
#include "ui/screens/honors_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What the page shows of a player. */
typedef struct HonorsCareerView {
    const char *name, *rank;
    int kills, deaths, wins; /* the counts of the cartridge */
    HonorsCareer career;
} HonorsCareerView;

/** The rows of the page. */
constexpr int HONORS_CAREER_ROWS = 14;

/**
 * Takes a share as whole percent.
 * @param part The part, which counts as the whole when it is larger.
 * @param whole The whole.
 * @return 0 to 100, and 0 with nothing counted.
 */
int HonorsCareer_Percent(uint32_t part, uint32_t whole);

/**
 * Builds the three groups.
 * @param view The player.
 * @param left The left end of the glass in cells.
 * @param width Its width.
 * @return A page, valid until the next build.
 */
MwuiNode HonorsCareer_Rows(const HonorsCareerView *view, float left, float width);

/**
 * Builds the words of the lower bay: the player and the rank, the fighter and the matches with that fighter.
 * @param view The player.
 * @return A page held to the left side, valid until the next build.
 */
MwuiNode HonorsCareer_Words(const HonorsCareerView *view);

/**
 * Builds the upper bay: the window on the fighter, and the glass of the bay beside a window that is still opening.
 * @param open How far it is open, 0 to 1.
 * @param window Receives the box of the window in cells, for the game to draw the fighter in.
 * @return A page held to the left side, valid until the next build.
 */
MwuiNode HonorsCareer_Bay(float open, MwuiCells *window);

#ifdef __cplusplus
}
#endif

#endif
