/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Capture the Flag of the cartridge. One flag belongs to nobody. Who reaches it while it is free carries it, and it
 * goes home when its carrier reaches a base, falls or leaves. A base gives the carrier and its team a capture, and the team at
 * the flag limit wins. Falls count as in Team Blood Lust, but a suicide costs the player alone.
 */
#include "modes/mode_cartridge.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_OBJECTIVE, 0, INT32_MAX, 10, 1, "mode_rule_flags"},
    {MOTECH_GAME_RULE_SECONDS, 0, CARTRIDGE_SECONDS_MAX, 600, 60, "mode_rule_match_time"},
};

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
 * Puts the flag, the bases and the ground at their places. Every base takes every carrier, so one object stands for all of
 * them.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_round(MoTechGameStep *step) {
    int status = capture_home(step, CAPTURE_FLAG);
    status = status == MOTECH_OK ? capture_home(step, CAPTURE_BASE) : status;
    return status == MOTECH_OK ? capture_home(step, CAPTURE_GROUND) : status;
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
 * Gives a free flag to the seat that reaches it, and takes it from the carrier that reaches a base, for a capture, or the
 * ground. A carried flag stays with its carrier.
 * @param step The step of the match.
 * @param seat The seat.
 * @param object The object.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_touched(MoTechGameStep *step, uint32_t seat, uint32_t object) {
    if (object == CAPTURE_GROUND) {
        return capture_release(step, seat);
    }
    const MoTechGameObject *flag = &step->match->objects[CAPTURE_FLAG];
    if (object == CAPTURE_BASE && flag->carrier == seat) {
        const int status = motech_game_score(step, seat, 0, 1);
        return status == MOTECH_OK ? capture_release(step, seat) : status;
    }
    if (object == CAPTURE_BASE || flag->state == MOTECH_GAME_OBJECT_CARRIED) {
        return MOTECH_OK;
    }
    return motech_game_effect(
        step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_GIVE, .seat = seat, .object = CAPTURE_FLAG});
}

/**
 * Sends the flag of a fallen carrier home and counts the fall. A suicide leaves the score of the team alone, and a carrier that
 * did not lose the flag before is no frag.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int capture_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    const bool carried = step->match->objects[CAPTURE_FLAG].carrier == victim;
    const int status = capture_release(step, victim);
    if (status != MOTECH_OK) {
        return status;
    }
    if (credited == victim) {
        step->match->seats[victim].score--;
        return MOTECH_OK;
    }
    return carried ? MOTECH_OK : Cartridge_FallOfTeams(step, victim, credited);
}

const MoTechGameModeDef g_mode_capture_the_flag = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "capture-the-flag",
    .title = "mode_capture_the_flag",
    .summary = "mode_capture_the_flag",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_CARRY,
    .markers = MOTECH_GAME_MARKER_BASES,
    .participants_min = 1,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = Cartridge_Start,
    .round_start = capture_round,
    .tick = Cartridge_Tick,
    .eliminated = capture_eliminated,
    .touched = capture_touched,
    .left = capture_release,
    .decide = Cartridge_Decide,
};
