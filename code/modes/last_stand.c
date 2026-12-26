/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Last Stand of Turok 3. Nobody returns in a round. The last fighter or team left wins it, and a round that runs out of
 * time has no winner. The side that wins the chosen number of rounds first wins the match.
 */
#include "modes/mode_hud.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_ROUNDS, 1, 20, 3, 1, "mode_rule_rounds"},
    {MOTECH_GAME_RULE_SECONDS, 0, 600, 180, 30, "mode_rule_round_time"},
};

/**
 * Starts the match. Seats and teams stay as the title set them.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int last_stand_start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/**
 * Takes a fallen seat out of the round, whoever caused the fall.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK.
 */
static int last_stand_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    (void)credited;
    step->match->seats[victim].flags |= MOTECH_GAME_SEAT_OUT;
    return MOTECH_OK;
}

/**
 * Ends the round with one side left or without time. MoTech counts the rounds.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int last_stand_decide(MoTechGameStep *step) {
    const int status = motech_game_decide_last(step);
    return status == MOTECH_OK ? motech_game_decide_limit(step, MOTECH_GAME_RULE_ROUNDS) : status;
}

/**
 * Shows the rounds won by the side of the viewer, the sides left and the time left.
 * @param match The match.
 * @param viewer The seat that looks.
 * @param out Receives the lines.
 * @param capacity Room in out.
 * @param count Receives how many there are.
 * @return MOTECH_OK, or MOTECH_ERR_FULL without room for the three lines.
 */
static int last_stand_hud(const MoTechGameMatch *match, uint32_t viewer, MoTechGameHudItem *out, uint32_t capacity,
                          uint32_t *count) {
    if (capacity < 3) {
        return MOTECH_ERR_FULL;
    }
    const MoTechGameSeat *seat = &match->seats[viewer];
    const uint32_t rounds = seat->team == MOTECH_GAME_TEAM_NONE ? seat->rounds : match->teams[seat->team].rounds;
    out[0] = (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_SCORE,
                                 .value = (int32_t)rounds,
                                 .limit = motech_game_rule(match, MOTECH_GAME_RULE_ROUNDS)};
    out[1] = ModeHud_Remaining(match);
    out[2] = ModeHud_Clock(match);
    *count = 3;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_last_stand = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "last-stand",
    .title = "mode_last_stand",
    .summary = "mode_last_stand_summary",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_ROUNDS | MOTECH_GAME_TRAIT_NO_RESPAWN,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 2,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = last_stand_start,
    .eliminated = last_stand_eliminated,
    .decide = last_stand_decide,
    .hud = last_stand_hud,
};
