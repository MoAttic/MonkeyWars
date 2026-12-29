/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Capture the Flag of the cartridge. One flag belongs to nobody. Who reaches it while it is free carries it, and it
 * goes home when its carrier reaches a base, falls or leaves. The game counts the captures and ends the match, so the table
 * has no rule and decides nothing.
 */
#include "modes/modes.h"

/**
 * Starts the match. The game knows the teams, which the people choose after the start.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int capture_start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/**
 * Puts one object at its place.
 * @param step The step of the match.
 * @param object The object.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_home(MoTechGameStep *step, uint32_t object) {
    return motech_game_effect(step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_HOME, .object = object});
}

/**
 * Puts the flag and the bases at their places. Every base takes every carrier, so one object stands for all of them.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_round(MoTechGameStep *step) {
    const int status = capture_home(step, CAPTURE_FLAG);
    return status == MOTECH_OK ? capture_home(step, CAPTURE_BASE) : status;
}

/**
 * Sends the flag home when a seat has it.
 * @param step The step of the match.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_release(MoTechGameStep *step, uint32_t seat) {
    return step->match->objects[CAPTURE_FLAG].carrier == seat ? capture_home(step, CAPTURE_FLAG) : MOTECH_OK;
}

/**
 * Gives a free flag to the seat that reaches it, and takes it from the carrier that reaches a base. A carried flag stays with
 * its carrier.
 * @param step The step of the match.
 * @param seat The seat.
 * @param object The object.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_touched(MoTechGameStep *step, uint32_t seat, uint32_t object) {
    if (object == CAPTURE_BASE) {
        return capture_release(step, seat);
    }
    if (step->match->objects[CAPTURE_FLAG].state == MOTECH_GAME_OBJECT_CARRIED) {
        return MOTECH_OK;
    }
    return motech_game_effect(
        step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_GIVE, .seat = seat, .object = CAPTURE_FLAG});
}

/**
 * Sends the flag of a fallen carrier home, whoever caused the fall.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    (void)credited;
    return capture_release(step, victim);
}

/**
 * Leaves the match in play. The game ends it at its limit or without time.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int capture_decide(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_capture_the_flag = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "capture-the-flag",
    .title = "mode_capture_the_flag",
    .summary = "mode_capture_the_flag",
    .traits = MOTECH_GAME_TRAIT_CARRY,
    .markers = MOTECH_GAME_MARKER_BASES,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .match_start = capture_start,
    .round_start = capture_round,
    .eliminated = capture_eliminated,
    .touched = capture_touched,
    .left = capture_release,
    .decide = capture_decide,
};
