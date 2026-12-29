/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The drawer of the CAREER CONSOLE: a steel console that slides in from the right over the glass. What it says depends on
 * what was pressed. Each kind of content is one function in the table of honors_drawer.c and knows nothing of the others or of the
 * page.
 */
#ifndef UI_SCREENS_HONORS_DRAWER_H
#define UI_SCREENS_HONORS_DRAWER_H

#include "ui/mwui_menu.h"
#include "ui/screens/honors_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What a drawer can say. */
typedef enum HonorsDrawerKind {
    HONORS_DRAWER_MEDAL, /* a medal of the cartridge */
    HONORS_DRAWER_ICONS, /* the minigame icons */
    HONORS_DRAWER_AWARD, /* an award of the port, another game or a mod */
    HONORS_DRAWER_STATS, /* the career of the player */
    HONORS_DRAWER_KINDS
} HonorsDrawerKind;

/** The numbers of a player. */
typedef struct HonorsCareer {
    const char *rank;
    int wins, kills, deaths, medals, icons, costumes;
} HonorsCareer;

/** What a drawer is built from. Each kind reads its own part. */
typedef struct HonorsDrawerView {
    HonorsDrawerKind kind;
    int medal;                /* HONORS_DRAWER_MEDAL */
    const char *medal_name;   /* HONORS_DRAWER_MEDAL: the words of the cartridge */
    const HonorsAward *award; /* HONORS_DRAWER_AWARD */
    HonorsCareer career;
} HonorsDrawerView;

/** The width of the drawer in cells. */
constexpr float HONORS_DRAWER_WIDTH = 102.0f;

/**
 * Builds the drawer.
 * @param view What it says.
 * @param share How far it is in, above 0 to 1.
 * @return A page held to the right side, valid until the next build.
 */
MwuiNode HonorsDrawer_Build(const HonorsDrawerView *view, float share);

/**
 * Cuts words into lines at their spaces.
 * @param words The words.
 * @param width The most characters of a line. A longer word stands alone and is not cut.
 * @param lines Receives the lines.
 * @param most The room of lines. The last one takes the rest.
 * @return How many lines there are.
 */
int HonorsDrawer_Wrap(const char *words, int width, char lines[][HONORS_GOAL_BYTES], int most);

#ifdef __cplusplus
}
#endif

#endif
