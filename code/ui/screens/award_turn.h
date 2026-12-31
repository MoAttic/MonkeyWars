/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module When the badges of PLAYER AWARDS turn. Each badge makes one full turn like a coin when the awards of the port come in. The
 * left column starts and every column after it starts a little later, so the turn runs over the grid.
 * Pure C: no clock and no renderer. Time is in seconds since the awards were called.
 */
#ifndef UI_SCREENS_AWARD_TURN_H
#define UI_SCREENS_AWARD_TURN_H

#include "qcommon/com_curves.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How long the awards take to slide in or out. */
constexpr double AWARD_FOLD_SECONDS = 0.4;
/** How long one badge turns, and how much later each column starts than the one before. */
constexpr double AWARD_TURN_SECONDS = 0.7, AWARD_TURN_LAG_SECONDS = 0.03;
/** The time of a grid whose badges stand still. */
constexpr double AWARD_TURN_NONE = -1.0;

/**
 * Tells how far through its turn a column is.
 * @param at The time, AWARD_TURN_NONE for no turn.
 * @param column The column, from 0.
 * @return Above 0 and below 1 while it turns, any other number while it stands still.
 */
static inline double award_turn_share(double at, int column) {
    return at < 0.0 ? 0.0 : (at - AWARD_TURN_LAG_SECONDS * (double)column) / AWARD_TURN_SECONDS;
}

/** Tells whether the badges of a column turn. */
static inline bool award_turns(double at, int column) {
    const double share = award_turn_share(at, column);
    return share > 0.0 && share < 1.0;
}

/** The angle of the badges of a column in degrees, 0 while they stand still. The turn starts and ends soft. */
static inline float award_turn_angle(double at, int column) {
    static constexpr float WHOLE_TURN = 360.0f;
    return award_turns(at, column) ? WHOLE_TURN * Com_Smoothstep((float)award_turn_share(at, column)) : 0.0f;
}

/** How long the turn of a grid takes until its last column stands still. */
static inline double award_turn_length(int columns) {
    return AWARD_TURN_SECONDS + AWARD_TURN_LAG_SECONDS * (double)(columns > 1 ? columns - 1 : 0);
}

#ifdef __cplusplus
}
#endif

#endif
