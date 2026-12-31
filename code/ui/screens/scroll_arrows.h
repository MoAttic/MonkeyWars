/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two tabs beside a grid that scrolls sideways. A page says where its steel ends, what a press answers and which of
 * them calls the player. How they look and how large they are is in scroll_arrows.c and ui_shade.c alone, so every page that uses
 * them shows the same ones.
 *
 * A page draws them over its grid and under its steel, which covers their outer edge. A grid that fits has none. Where the steel
 * stands close to the grid they are narrower, and no part of them lies on a whole picture or takes its click.
 */
#ifndef UI_SCREENS_SCROLL_ARROWS_H
#define UI_SCREENS_SCROLL_ARROWS_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The two tabs. */
typedef enum ScrollArrow { SCROLL_ARROW_LEFT, SCROLL_ARROW_RIGHT, SCROLL_ARROW_COUNT } ScrollArrow;

/** The nodes the tabs build. */
constexpr int SCROLL_ARROWS_NODES = 6;

/** The cells the steel of the left console, the right console and the bar of a page end at beside the middle of the glass, each held
 * to its side. */
constexpr float SCROLL_ARROWS_CONSOLE_LEFT = 94.0f, SCROLL_ARROWS_CONSOLE_RIGHT = 190.0f, SCROLL_ARROWS_BAR = 272.0f;

/** The cells between the steel and the grid that a tab takes with its shadow. A page with less gets the narrow tabs. */
constexpr float SCROLL_ARROWS_ROOM = 14.0f;

/** What a page says about its tabs. */
typedef struct ScrollArrows {
    float steel[SCROLL_ARROW_COUNT];   /* the cell the steel of each side ends at */
    MwuiGrow grow[SCROLL_ARROW_COUNT]; /* how that steel moves with the bays */
    float room;                        /* the cells from that steel to the first whole picture of the grid, alike on both sides */
    int id[SCROLL_ARROW_COUNT];        /* what a press on them answers */
    bool calls[SCROLL_ARROW_COUNT];    /* it pulses, since something new is out of view on its side */
    MwuiSay say;                       /* what a press counts as for the sound of the page */
} ScrollArrows;

/**
 * Builds the tabs.
 * @param arrows What the page says.
 * @param nodes Receives SCROLL_ARROWS_NODES nodes.
 * @return How many there are.
 */
int ScrollArrows_Build(const ScrollArrows *arrows, MwuiNode nodes[SCROLL_ARROWS_NODES]);

/** The nodes a tab beside a grid that scrolls up and down builds. */
constexpr int SCROLL_UPRIGHT_NODES = 3;

/** The tab at the right beside some rows that have more above or below them. */
typedef struct ScrollUpright {
    float steel;  /* the cell the steel of the right side ends at */
    float middle; /* the cell row the middle of the tab stands on */
    bool up;      /* the arrow points to rows above, not below */
    int id;       /* what a press or a wheel on it answers */
} ScrollUpright;

/**
 * Builds such a tab.
 * @param tab What the page says.
 * @param nodes Receives SCROLL_UPRIGHT_NODES nodes.
 * @return How many there are.
 */
int ScrollArrows_Upright(const ScrollUpright *tab, MwuiNode nodes[SCROLL_UPRIGHT_NODES]);

#ifdef __cplusplus
}
#endif

#endif
