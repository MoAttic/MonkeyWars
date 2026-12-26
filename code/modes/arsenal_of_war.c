/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arsenal of War of Turok 3. Every fighter starts with a score and the first weapon. A fall takes a point, and a fall
 * by a rival gives the fallen one the next better weapon. Without points a fighter is out. The last side left wins, or the one
 * with the highest score when the match runs out of time. Nobody picks weapons up.
 */
#include "modes/mode_hud.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_LIVES, 1, 20, 5, 1, "mode_rule_start_score"},
    {MOTECH_GAME_RULE_SECONDS, 0, 3600, 600, 60, "mode_rule_match_time"},
};

/**
 * Gives every fighter its first score and stops the pickups.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int arsenal_start(MoTechGameStep *step) {
    MoTechGameMatch *match = step->match;
    const int32_t score = motech_game_rule(match, MOTECH_GAME_RULE_LIVES);
    int status = MOTECH_OK;
    for (uint32_t i = 0; status == MOTECH_OK && i < match->seat_count; i++) {
        if ((match->seats[i].flags & MOTECH_GAME_SEAT_PRESENT) != 0) {
            match->seats[i].flags |= MOTECH_GAME_SEAT_RESTRICT_PICKUP;
            status = motech_game_score(step, i, score, 0);
        }
    }
    return status;
}

/**
 * Hands a seat that enters the world the weapon of its step.
 * @param step The step of the match.
 * @param seat The seat.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int arsenal_spawned(MoTechGameStep *step, uint32_t seat) {
    return motech_game_effect(step, (MoTechGameEffect){.kind = MOTECH_GAME_EFFECT_LOADOUT,
                                                       .seat = seat,
                                                       .value = (int32_t)step->match->seats[seat].tier});
}

/**
 * Takes a point from a fallen seat, and moves it one weapon up when a rival caused the fall.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int arsenal_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    MoTechGameSeat *seat = &step->match->seats[victim];
    const int status = motech_game_score(step, victim, -1, 0);
    if (status != MOTECH_OK) {
        return status;
    }
    seat->lives--;
    if (seat->lives == 0) {
        seat->flags |= MOTECH_GAME_SEAT_OUT;
    }
    if (credited == MOTECH_GAME_SEAT_NONE || credited == victim) {
        return MOTECH_OK;
    }
    const bool mates = seat->team != MOTECH_GAME_TEAM_NONE && step->match->seats[credited].team == seat->team;
    seat->tier += mates ? 0u : 1u;
    return MOTECH_OK;
}

/**
 * Ends the match with one side left, or without time by the highest score.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int arsenal_decide(MoTechGameStep *step) {
    const int status = motech_game_decide_last(step);
    return status == MOTECH_OK ? motech_game_decide_limit(step, MOTECH_GAME_RULE_SCORE) : status;
}

/**
 * Shows the score of the side of the viewer, the sides left and the time left.
 * @param match The match.
 * @param viewer The seat that looks.
 * @param out Receives the lines.
 * @param capacity Room in out.
 * @param count Receives how many there are.
 * @return MOTECH_OK, or MOTECH_ERR_FULL without room.
 */
static int arsenal_hud(const MoTechGameMatch *match, uint32_t viewer, MoTechGameHudItem *out, uint32_t capacity,
                       uint32_t *count) {
    if (capacity < 3) {
        return MOTECH_ERR_FULL;
    }
    const MoTechGameSeat *seat = &match->seats[viewer];
    out[0] = (MoTechGameHudItem){
        .kind = MOTECH_GAME_HUD_SCORE,
        .value = seat->team == MOTECH_GAME_TEAM_NONE ? seat->score : match->teams[seat->team].score};
    out[1] = ModeHud_Remaining(match);
    out[2] = ModeHud_Clock(match);
    *count = 3;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_arsenal_of_war = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "arsenal-of-war",
    .title = "mode_arsenal_of_war",
    .summary = "mode_arsenal_of_war_summary",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_LOADOUT_TIERS,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 2,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = arsenal_start,
    .spawned = arsenal_spawned,
    .eliminated = arsenal_eliminated,
    .decide = arsenal_decide,
    .hud = arsenal_hud,
};
