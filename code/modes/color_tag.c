/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Color Tag of Turok 3. A fighter that falls returns on the team of the one that caused it. The round ends when one
 * team holds everybody, or without time, and then the team that recruited most wins it. Without chosen teams every fighter
 * starts on a team alone, so the mode has no largest number of players. The team that wins the chosen number of rounds first
 * wins the match. Each round begins with the teams of the first.
 */
#include "modes/mode_hud.h"
#include "modes/modes.h"

static const MoTechGameRule s_rules[] = {
    {MOTECH_GAME_RULE_ROUNDS, 1, 20, 3, 1, "mode_rule_rounds"},
    {MOTECH_GAME_RULE_SECONDS, 0, 600, 180, 30, "mode_rule_round_time"},
};

/**
 * Gives each fighter a team alone when nobody chose teams.
 * @param step The step of the match.
 * @return MOTECH_OK, or the refusal of MoTech when the title has fewer teams than fighters.
 */
static int color_tag_start(MoTechGameStep *step) {
    const MoTechGameMatch *match = step->match;
    uint32_t next = 0;
    for (uint32_t i = 0; i < match->seat_count; i++) {
        if (match->seats[i].team != MOTECH_GAME_TEAM_NONE) {
            return MOTECH_OK;
        }
    }
    for (uint32_t i = 0; i < match->seat_count; i++) {
        if ((match->seats[i].flags & MOTECH_GAME_SEAT_PRESENT) == 0) {
            continue;
        }
        const int status = motech_game_team_set(step, i, next++);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Forgets what the teams recruited in the last round. MoTech does that for the seats.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
static int color_tag_round(MoTechGameStep *step) {
    for (uint32_t i = 0; i < step->match->team_count; i++) {
        step->match->teams[i].objective = 0;
    }
    return MOTECH_OK;
}

/**
 * Moves a fallen seat to the team of a rival that caused the fall. A fall by itself, a teammate or nobody moves nobody.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int color_tag_eliminated(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    MoTechGameSeat *seats = step->match->seats;
    if (credited == MOTECH_GAME_SEAT_NONE || seats[credited].team == seats[victim].team) {
        return MOTECH_OK;
    }
    seats[credited].round_score++;
    const int status = motech_game_score(step, credited, 0, 1);
    return status == MOTECH_OK ? motech_game_team_set(step, victim, seats[credited].team) : status;
}

/**
 * Finds the team with the most recruits of the round.
 * @param match The match.
 * @return The team, or MOTECH_GAME_TEAM_NONE when none has the most.
 */
static uint32_t best_recruiter(const MoTechGameMatch *match) {
    uint32_t best = MOTECH_GAME_TEAM_NONE;
    int32_t most = 0;
    for (uint32_t i = 0; i < match->team_count; i++) {
        const int32_t recruits = match->teams[i].objective;
        if (recruits > most) {
            most = recruits;
            best = i;
        } else if (recruits == most) {
            best = MOTECH_GAME_TEAM_NONE;
        }
    }
    return best;
}

/**
 * Ends the round with one team left or without time, and then adds the recruits of each seat to its score.
 * @param step The step of the match.
 * @return MOTECH_OK or the refusal of MoTech.
 */
static int color_tag_decide(MoTechGameStep *step) {
    MoTechGameMatch *match = step->match;
    int status = motech_game_decide_last(step);
    if (status == MOTECH_OK) {
        status = motech_game_decide_limit(step, MOTECH_GAME_RULE_ROUNDS);
    }
    if (status != MOTECH_OK || match->phase == MOTECH_GAME_PHASE_PLAY) {
        return status;
    }
    if (match->round_result.rule == MOTECH_GAME_RULE_SECONDS) {
        match->round_result.team = best_recruiter(match);
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < match->seat_count; i++) {
        if ((match->seats[i].flags & MOTECH_GAME_SEAT_PRESENT) != 0) {
            status = motech_game_score(step, i, match->seats[i].round_score, 0);
        }
    }
    return status;
}

/**
 * Shows the rounds of the team of the viewer, its recruits in this round, the teams left and the time left. In a round that
 * is the team it fights for, and after it the team it began with.
 * @param match The match.
 * @param viewer The seat that looks.
 * @param out Receives the lines.
 * @param capacity Room in out.
 * @param count Receives how many there are.
 * @return MOTECH_OK, or MOTECH_ERR_FULL without room.
 */
static int color_tag_hud(const MoTechGameMatch *match, uint32_t viewer, MoTechGameHudItem *out, uint32_t capacity,
                         uint32_t *count) {
    if (capacity < 4) {
        return MOTECH_ERR_FULL;
    }
    const MoTechGameSeat *seat = &match->seats[viewer];
    const uint32_t team = match->phase == MOTECH_GAME_PHASE_PLAY ? seat->team : seat->home_team;
    const uint32_t rounds = team < match->team_count ? match->teams[team].rounds : 0;
    out[0] = (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_SCORE,
                                 .value = (int32_t)rounds,
                                 .limit = motech_game_rule(match, MOTECH_GAME_RULE_ROUNDS)};
    out[1] = (MoTechGameHudItem){.kind = MOTECH_GAME_HUD_ROUND_SCORE, .value = seat->round_score};
    out[2] = ModeHud_Remaining(match);
    out[3] = ModeHud_Clock(match);
    *count = 4;
    return MOTECH_OK;
}

const MoTechGameModeDef g_mode_color_tag = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModeDef),
    .id = "color-tag",
    .title = "mode_color_tag",
    .summary = "mode_color_tag_summary",
    .traits = MOTECH_GAME_TRAIT_TEAMS | MOTECH_GAME_TRAIT_ROUNDS | MOTECH_GAME_TRAIT_TEAM_CHANGE,
    .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
    .participants_min = 2,
    .participants_max = MOTECH_GAME_UNCAPPED,
    .teams_max = MOTECH_GAME_UNCAPPED,
    .rules = s_rules,
    .rule_count = sizeof s_rules / sizeof s_rules[0],
    .match_start = color_tag_start,
    .round_start = color_tag_round,
    .eliminated = color_tag_eliminated,
    .decide = color_tag_decide,
    .hud = color_tag_hud,
};
