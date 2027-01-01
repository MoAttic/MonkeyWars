/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The scores and the end of a match type of the cartridge. See PORT/MATCH_SCORE.H. The unit calls nothing of the game,
 * so every part of the game may ask.
 */
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "PORT/TRIAL_PARTNER.H"
#include "modes/mode_cartridge.h"
#include "modes/mode_state.h"

enum { SCORE_TEAM_ROWS = sizeof g_gameSettings.counters.scores / sizeof g_gameSettings.counters.scores[0] };
static_assert(SCORE_TEAM_ROWS <= MODE_HOST_SEATS, "every row of the counters is a team of the match");

/** The rule that ended the last match, 0 for none. It outlives the match, which ends before the results open. */
static uint32_t s_ended_by;

/**
 * Tells whether the match takes facts.
 * @return True while it is in play.
 */
static bool in_play(void) {
    return g_cartridge_host.match.phase == MOTECH_GAME_PHASE_PLAY;
}

/** Forgets how the last match ended. */
void Cartridge_ForgetEnd(void) {
    s_ended_by = 0;
}

/** Reads the teams from the records of the game. A match without teams leaves every seat alone. */
void Cartridge_ReadTeams(void) {
    const bool teams = (g_cartridge_host.match.mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        const uint32_t team = g_gameSettings.playerSettings[i].rank;
        g_cartridge_host.seats[i].team = teams && team < SCORE_TEAM_ROWS ? team : MOTECH_GAME_TEAM_NONE;
    }
}

/** Reads from the records of the game who counts together, which is nobody outside a run. */
static void read_together(void) {
    Com_SeatMask seats = 0;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        seats |= Seat_CountsTogether(&g_gameSettings.playerSettings[i]) ? Com_SeatBit((int)i) : 0;
    }
    Cartridge_SetTogether(&g_cartridge_host.match, seats);
}

/**
 * Copies the score of a seat and those of the teams.
 * @param seat The seat.
 */
void Cartridge_ShowScore(uint32_t seat) {
    const MoTechGameSeat *from = &g_cartridge_host.seats[seat];
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
    CGameStatus *status = &g_gameSettings.counters;
    record->score = (s16)from->score;
    record->resultScore = (s16)(G_FragTagRuns() ? from->objective : 0);
    record->resultAlternate = (s16)(G_CaptureRuns() ? from->objective : 0);
    for (int i = 0; i < SCORE_TEAM_ROWS; i++) {
        status->scores[i] = g_cartridge_host.teams[i].score;
        status->counts[i] = g_cartridge_host.teams[i].objective;
    }
}

/**
 * Counts a fall.
 * @param victim The record of the player that fell.
 * @param killer The record of the player that caused it.
 */
void G_MatchFall(const Shared_PlayerSettingsRecord *victim, const Shared_PlayerSettingsRecord *killer) {
    if (!in_play()) {
        return;
    }
    const uint32_t credited = Cartridge_SeatOf(killer);
    Cartridge_ReadTeams();
    read_together();
    Cartridge_Require(ModeHost_Fall(&g_cartridge_host, Cartridge_SeatOf(victim), credited), "a fall");
    Cartridge_ShowScore(credited);
}

/**
 * Takes the score and every role from a player.
 * @param record The record of the player.
 */
void G_MatchResetSeat(const Shared_PlayerSettingsRecord *record) {
    G_RolesClear(record);
    const uint32_t seat = Cartridge_SeatOf(record);
    if (seat != MOTECH_GAME_SEAT_NONE) {
        g_cartridge_host.seats[seat].score = 0;
        g_cartridge_host.seats[seat].objective = 0;
    }
}

/**
 * Tells the match who sits where and who may end it. Outside a trial anyone may. Opponents end the first kind of trial never,
 * and no trial by its flags.
 * @param people The seats of the people.
 */
static void prepare(Com_SeatMask people) {
    const int trial = g_gameSettings.controllerMode;
    CartridgeSides sides = trial == 1 || G_CaptureRuns() ? CARTRIDGE_PEOPLE_ALONE : CARTRIDGE_FIRST_SIDE;
    if (trial == 0) {
        sides = CARTRIDGE_ANYONE;
    }
    Cartridge_ReadTeams();
    read_together();
    Cartridge_SetSides(&g_cartridge_host.match, sides, people);
}

/** Notes the end of a match that was just judged, and in a trial whether the people reached the goal. */
static void note_end(void) {
    const MoTechGameMatch *match = &g_cartridge_host.match;
    if (match->phase != MOTECH_GAME_PHASE_MATCH_OVER) {
        return;
    }
    s_ended_by = match->result.rule;
    if (g_gameSettings.controllerMode != 0 && G_MatchEndedAtGoal()) {
        g_gameSettings.counters.humanWon = Cartridge_PeopleWon(match);
    }
}

/**
 * Moves the match to the clock of the counters.
 * @param people The seats of the people.
 * @return True when the match is over.
 */
bool G_MatchClock(Com_SeatMask people) {
    if (in_play()) {
        prepare(people);
        Cartridge_Require(ModeHost_FollowClock(&g_cartridge_host, g_gameSettings.counters.timeLimit), "the clock");
        note_end();
    }
    return g_cartridge_host.match.phase == MOTECH_GAME_PHASE_MATCH_OVER;
}

/**
 * Judges the match now.
 * @param people The seats of the people.
 * @return True when a side reached the goal. A match that is gone reached none.
 */
bool G_MatchReached(Com_SeatMask people) {
    if (in_play()) {
        prepare(people);
        if (Cartridge_Reached(&g_cartridge_host.match)) {
            Cartridge_Require(ModeHost_Tick(&g_cartridge_host), "the end");
            note_end();
        }
    }
    return g_cartridge_host.match.phase == MOTECH_GAME_PHASE_MATCH_OVER && G_MatchEndedAtGoal();
}

/**
 * Tells whether the last match ended at its goal.
 * @return True for any end but the time.
 */
bool G_MatchEndedAtGoal(void) {
    return s_ended_by != 0 && s_ended_by != MOTECH_GAME_RULE_SECONDS;
}
