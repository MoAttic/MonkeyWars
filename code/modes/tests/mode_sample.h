/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small mode with rounds, for the tests of the registry, of the host and of what the game asks of a mode. A fallen seat stays
 * out until the next round, and the last side left wins the round. The game itself registers no mode. */
#ifndef MODE_SAMPLE_H
#define MODE_SAMPLE_H

#include "motech/gamemode.h"

/** Starts the match with the seats and teams as they are. */
static int sample_start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/** Takes a fallen seat out of the round, whoever caused the fall. */
static int sample_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    (void)credited;
    step->match->seats[victim].flags |= MOTECH_GAME_SEAT_OUT;
    return MOTECH_OK;
}

/** Ends the round with one side left or without time, and the match at the chosen number of rounds. */
static int sample_decide(MoTechGameStep *step) {
    const int status = motech_game_decide_last(step);
    return status == MOTECH_OK ? motech_game_decide_limit(step, MOTECH_GAME_RULE_ROUNDS) : status;
}

/** Shows the rounds won by the side of the viewer and the time left of the round. */
static int sample_hud(const MoTechGameMatch *match, uint32_t viewer, MoTechGameHudItem *out, uint32_t capacity, uint32_t *count) {
    if (capacity < 2) {
        return MOTECH_ERR_FULL;
    }
    const MoTechGameSeat *seat = &match->seats[viewer];
    const int32_t time = motech_game_rule(match, MOTECH_GAME_RULE_SECONDS);
    out[0] = (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_SCORE,
                                 .value = (int32_t)(seat->team == MOTECH_GAME_TEAM_NONE ? seat->rounds : match->teams[seat->team].rounds),
                                 .limit = motech_game_rule(match, MOTECH_GAME_RULE_ROUNDS)};
    out[1] = (MoTechGameHudItem){
        .kind = MOTECH_GAME_HUD_CLOCK, .value = time > 0 ? time - (int32_t)match->round_ticks : 0, .limit = time};
    *count = 2;
    return MOTECH_OK;
}

/** The rounds to win and the seconds of a round. Their labels are words that the menus have. */
static const MoTechGameRule k_sample_rules[] = {
    {MOTECH_GAME_RULE_ROUNDS, 1, 20, 3, 1, "mode_rule_frags"},
    {MOTECH_GAME_RULE_SECONDS, 0, 600, 180, 30, "mode_rule_match_time"},
};

static const MoTechGameModeDef k_mode_sample = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "sample",
    .title = "mode_sample",
    .summary = "mode_sample_summary",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_ROUNDS | MOTECH_GAME_TRAIT_NO_RESPAWN,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 2,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = k_sample_rules,
    .rule_count = sizeof k_sample_rules / sizeof k_sample_rules[0],
    .match_start = sample_start,
    .eliminated = sample_eliminated,
    .decide = sample_decide,
    .hud = sample_hud,
};

#endif
