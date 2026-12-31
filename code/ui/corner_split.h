/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_CORNER_SPLIT_H
#define UI_CORNER_SPLIT_H
/* How the two fighters of a corner of character select share its bay. The one somebody chooses for has the whole bay. Once it is locked
 * in, its window shrinks while it blinks, to nothing for the next one who chooses there or to half of the bay beside another one who is
 * ready. Time is in seconds.
 * Pure C: nothing reads a clock or a screen. */
#include <stdbool.h>

#include "qcommon/com_curves.h"
#include "ui/preview_blink.h"

/* The share of the bay the first fighter has: the one it moves from, the one it moves to and how far it is. */
typedef struct CornerSplit {
    float from, to;
    double at;
    bool known; /* somebody stood in the corner before */
} CornerSplit;

/* The share now, 1 for the first fighter alone and 0 for the second one alone. */
static inline float corner_split_at(const CornerSplit *split)
{
    if (split->at >= PREVIEW_BLINK_SECONDS)
        return split->to;
    return split->from + (split->to - split->from) * Com_Smoothstep((float)(split->at / PREVIEW_BLINK_SECONDS));
}

/* Aims the share. One under way goes on from where it is, and an empty corner or one that snaps stands there at once. */
static inline void corner_split_aim(CornerSplit *split, float to, bool snap)
{
    if (!split->known || snap)
        *split = (CornerSplit){.from = to, .to = to, .at = PREVIEW_BLINK_SECONDS, .known = true};
    else if (to != split->to)
        *split = (CornerSplit){.from = corner_split_at(split), .to = to, .known = true};
}

/* Moves the share by a time. True while it changes. */
static inline bool corner_split_step(CornerSplit *split, double seconds)
{
    if (split->at >= PREVIEW_BLINK_SECONDS)
        return false;
    split->at += seconds;
    return true;
}

#endif
