/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shape of a way of The Netherscape: a root that winds from one place to the next with thin shoots around it. One that leads
 * into the fog gives out on its way, and a broken one has a gap with splinters at both of its ends.
 *
 * It is geometry alone. A seed draws the bends, so a way looks the same each time its page is built.
 */
#ifndef UI_SCREENS_VINE_WAY_H
#define UI_SCREENS_VINE_WAY_H

#include <stdint.h>

#include "ui/mwui_menu.h"
#include "ui/screens/wire_line.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How a way grows. */
typedef enum VineForm {
    VINE_WHOLE, /* from place to place */
    VINE_LOOSE, /* it gives out before its end, which lies in the fog */
    VINE_TORN   /* the link is broken: both ends stand and the middle is gone */
} VineForm;

/** The most points of a way. */
enum { VINE_POINTS = 128 };

/** How far the root and its shoots stray from the straight line, in cells. */
static constexpr float VINE_SWAY = 1.5f, VINE_REACH = 5.0f;
/** The share of its length a loose way runs, and the shares between which a torn one is gone. */
static constexpr float VINE_LOOSE_END = 0.72f, VINE_TEAR_FROM = 0.34f, VINE_TEAR_TO = 0.66f;

/** A way to grow. */
typedef struct VineWay {
    WirePoint from, to;
    uint32_t seed;
    VineForm form;
    float light_from, light_to; /* the light at its two ends, 0 to 1 */
} VineWay;

/** What grew: the points, in cells from the upper left corner of the box. */
typedef struct Vine {
    MwuiTrailPoint point[VINE_POINTS];
    MwuiTrail trail; /* names the points above, so a vine stays where it grew */
    MwuiCells box;
} Vine;

/**
 * Grows a way. Its shoots come first, so the root lies over them.
 * @param way The way.
 * @param vine Receives it.
 */
void Vine_Grow(const VineWay *way, Vine *vine);

#ifdef __cplusplus
}
#endif

#endif
