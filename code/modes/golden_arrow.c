/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Golden Arrow of Turok 3. One arrow lies in the arena. Who holds it cannot shoot, and its side gathers time. The
 * arrow falls where its holder falls and returns to its place when nobody takes it. The side that holds it for the chosen
 * time first wins, or the one that held it longest when the match runs out of time.
 */
#include "modes/mode_hud.h"
#include "modes/modes.h"

enum { ARROW = 0, ARROW_RETURN_SECONDS = 10 };

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_HOLD_SECONDS, 10, 600, 60, 10, "mode_rule_hold_time"},
    {MOTECH_GAME_RULE_SECONDS, 0, 3600, 600, 60, "mode_rule_match_time"},
};

/**
 * Starts the match. Seats and teams stay as the title set them.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int golden_arrow_start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/**
 * Lays the arrow at its place.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_home(MoTechGameStep *step) {
    return motech_game_effect(step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_HOME, .object = ARROW});
}

/**
 * Gives the arrow to a seat that reaches it. The holder may not shoot.
 * @param step The step of the match.
 * @param seat The seat.
 * @param object The object.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_touched(MoTechGameStep *step, uint32_t seat, uint32_t object) {
    if (object != ARROW || step->match->objects[ARROW].state == MOTECH_GAME_OBJECT_CARRIED) {
        return MOTECH_OK;
    }
    step->match->seats[seat].flags |= MOTECH_GAME_SEAT_RESTRICT_ATTACK;
    return motech_game_effect(
        step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_GIVE, .seat = seat, .object = ARROW});
}

/**
 * Drops the arrow where a seat falls or leaves with it.
 * @param step The step of the match.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_drop(MoTechGameStep *step, uint32_t seat) {
    if (step->match->objects[ARROW].carrier != seat) {
        return MOTECH_OK;
    }
    step->match->seats[seat].flags &= ~(uint32_t)MOTECH_GAME_SEAT_RESTRICT_ATTACK;
    return motech_game_effect(
        step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_OBJECT_DROP, .seat = seat, .object = ARROW});
}

/**
 * Drops the arrow of a fallen holder, whoever caused the fall.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    (void)credited;
    return golden_arrow_drop(step, victim);
}

/**
 * Returns an arrow to its place that nobody took for a while.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_tick(MoTechGameStep *step) {
    const MoTechGameObject *arrow = &step->match->objects[ARROW];
    if (arrow->state != MOTECH_GAME_OBJECT_DROPPED || arrow->since < ARROW_RETURN_SECONDS * step->match->ticks_per_second) {
        return MOTECH_OK;
    }
    return golden_arrow_home(step);
}

/**
 * Ends the match when a side held the arrow long enough, or without time.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int golden_arrow_decide(MoTechGameStep *step) {
    return motech_game_decide_limit(step, MOTECH_GAME_RULE_HOLD_SECONDS);
}

/**
 * Shows the whole seconds that the side of the viewer held the arrow, and the time left.
 * @param match The match.
 * @param viewer The seat that looks.
 * @param out Receives the lines.
 * @param capacity Room in out.
 * @param count Receives how many there are.
 * @return MOTECH_OK, or MOTECH_ERR_FULL without room.
 */
static int golden_arrow_hud(const MoTechGameMatch *match, uint32_t viewer, MoTechGameHudItem *out, uint32_t capacity,
                            uint32_t *count) {
    if (capacity < 2) {
        return MOTECH_ERR_FULL;
    }
    const MoTechGameSeat *seat = &match->seats[viewer];
    const uint32_t held = seat->team == MOTECH_GAME_TEAM_NONE ? seat->hold_ticks : match->teams[seat->team].hold_ticks;
    const int32_t second = (int32_t)match->ticks_per_second;
    out[0] = (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_SCORE,
                                 .value = (int32_t)held / second,
                                 .limit = motech_game_rule(match, MOTECH_GAME_RULE_HOLD_SECONDS) / second};
    out[1] = ModeHud_Clock(match);
    *count = 2;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_golden_arrow = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "golden-arrow",
    .title = "mode_golden_arrow",
    .summary = "mode_golden_arrow_summary",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_CARRY,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 2,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = golden_arrow_start,
    .round_start = golden_arrow_home,
    .tick = golden_arrow_tick,
    .eliminated = golden_arrow_eliminated,
    .touched = golden_arrow_touched,
    .left = golden_arrow_drop,
    .decide = golden_arrow_decide,
    .hud = golden_arrow_hud,
};
