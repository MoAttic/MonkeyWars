/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How the badges of PLAYER AWARDS turn. Each badge makes one full turn like a coin while the awards of the port slide in, and
 * turns back while they slide out. The turn is as far as the slide, so both start and end together, also when the slide turns around
 * on its way.
 * Pure C: no clock and no renderer.
 */
#ifndef UI_SCREENS_AWARD_TURN_H
#define UI_SCREENS_AWARD_TURN_H

#ifdef __cplusplus
extern "C" {
#endif

/** How long the awards take to slide in or out, and so how long a badge turns. */
constexpr double AWARD_FOLD_SECONDS = 0.4;

/**
 * Tells whether the badges turn.
 * @param open How far the awards have come, from 0 behind the steel to 1 in their places.
 * @return True on the way.
 */
static inline bool award_turns(float open) {
    return open > 0.0f && open < 1.0f;
}

/** The angle of the badges in degrees, 0 while they stand still. */
static inline float award_turn_angle(float open) {
    static constexpr float WHOLE_TURN = 360.0f;
    return award_turns(open) ? WHOLE_TURN * open : 0.0f;
}

#ifdef __cplusplus
}
#endif

#endif
