/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two arrows beside a grid that scrolls sideways. A page says where they stand, what a press answers and which of them
 * calls the player. How they look is in scroll_arrows.c alone, so every page that uses them changes with it.
 */
#ifndef UI_SCREENS_SCROLL_ARROWS_H
#define UI_SCREENS_SCROLL_ARROWS_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The two arrows. */
typedef enum ScrollArrow { SCROLL_ARROW_LEFT, SCROLL_ARROW_RIGHT, SCROLL_ARROW_COUNT } ScrollArrow;

/** The most nodes the arrows build. */
constexpr int SCROLL_ARROWS_NODES = 6;

/** What a page says about its arrows. */
typedef struct ScrollArrows {
    float left, right;             /* the two ends of the glass in cells. The arrows stand just inside of them */
    float middle;                  /* the row their middle stands on */
    int id[SCROLL_ARROW_COUNT];    /* what a press on them answers */
    bool calls[SCROLL_ARROW_COUNT]; /* it pulses, since something new is out of view on its side */
    double seconds;                /* the clock of the pulse */
    const char *light;             /* the picture of the light behind an arrow that calls */
} ScrollArrows;

/**
 * Builds the arrows.
 * @param arrows What the page says.
 * @param nodes Receives up to SCROLL_ARROWS_NODES nodes.
 * @return How many there are.
 */
int ScrollArrows_Build(const ScrollArrows *arrows, MwuiNode nodes[SCROLL_ARROWS_NODES]);

#ifdef __cplusplus
}
#endif

#endif
