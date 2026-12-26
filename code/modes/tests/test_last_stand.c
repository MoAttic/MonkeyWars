/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Last Stand through the host: who may return, who wins a round, what ends the match, and what the display shows. */
#include "mode_play.h"

enum { NOBODY = -1 };

/** The rounds a side has, read as the viewer sees them. */
static void check_rounds(const ModePlay *play, uint32_t seat, int32_t rounds, const char *what) {
    Test_Check(Play_Show(play, seat).score == rounds, what);
}

/** The winner seat and team of the match, NOBODY for none. */
static bool won_by(const ModePlay *play, int seat, int team) {
    return play->host.match.phase == MOTECH_GAME_PHASE_MATCH_OVER && (int32_t)play->host.match.result.seat == seat &&
           (int32_t)play->host.match.result.team == team;
}

/** Solo: a fallen fighter stays out, the last one wins the round, and the next round brings everybody back. */
static void check_solo(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_last_stand, (const int32_t[]){2, 0}, 4, 0);
    Test_Check(!ModeHost_MayEnter(&play.host, 0), "a standing seat is not placed again");
    Play_Fall(&play, 1, 0);
    Test_Check(!ModeHost_MayEnter(&play.host, 1), "a fallen seat stays out");
    Play_Ticks(&play, 100);
    Test_Check(!play.seats[1].standing, "time brings nobody back in a round");
    Play_Fall(&play, 2, 2);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_PLAY, "two fighters are left after a suicide");
    Play_Fall(&play, 3, MOTECH_GAME_SEAT_NONE);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER, "a fall that nobody caused can end the round");
    check_rounds(&play, 0, 1, "the last one has the round");
    check_rounds(&play, 1, 0, "a fallen one has none");
    Play_Ticks(&play, MODE_HOST_PAUSE - 2);
    Test_Check(!play.seats[1].standing && !ModeHost_MayEnter(&play.host, 1), "nobody returns before the next round");
    Play_Ticks(&play, 3);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_PLAY && play.host.match.round == 2, "the second round runs");
    for (uint32_t i = 0; i < 4; i++) {
        Test_Check(play.seats[i].standing && (play.host.seats[i].flags & MOTECH_GAME_SEAT_ALIVE) != 0,
                   "the next round brings every fighter back");
    }
    Play_Fall(&play, 1, 0);
    Play_Fall(&play, 2, 0);
    Play_Fall(&play, 3, 0);
    Test_Check(won_by(&play, 0, NOBODY) && !ModeHost_Runs(&play.host), "two rounds win the match");
}

/** Teams: a round lasts until one team is left, and it belongs to the team. */
static void check_teams(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_last_stand, (const int32_t[]){1, 0}, 5, 2);
    Play_Fall(&play, 0, 1);
    Play_Fall(&play, 1, 2);
    Play_Fall(&play, 2, 3);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_PLAY, "a team with one fighter left is still in");
    Play_Fall(&play, 4, 3);
    Test_Check(won_by(&play, NOBODY, 1), "the team with the last fighter wins");
    check_rounds(&play, 1, 1, "a fallen fighter of that team shows its round");
    check_rounds(&play, 0, 0, "the other team has none");
}

/** The clock counts one round, and a round that runs out of time has no winner. */
static void check_time(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_last_stand, (const int32_t[]){1, 30}, 2, 0);
    Test_Check(Play_Show(&play, 0).time == 30.0f * MODE_HOST_TICKS, "the clock starts full");
    Play_Ticks(&play, 10);
    Test_Check(Play_Show(&play, 1).time == 30.0f * MODE_HOST_TICKS - 10.0f, "the clock runs down");
    Play_Ticks(&play, 30 * MODE_HOST_TICKS - 10);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER, "the time ends the round");
    check_rounds(&play, 0, 0, "a round without time gives nobody a round");
    check_rounds(&play, 1, 0, "a round without time gives nobody a round");
    Play_Ticks(&play, MODE_HOST_PAUSE);
    Test_Check(play.host.match.round == 2 && Play_Show(&play, 0).time > 29.0f * MODE_HOST_TICKS,
               "the next round has its own time");
    Play_Start(&play, &g_mode_last_stand, (const int32_t[]){1, 0}, 2, 0);
    Test_Check(Play_Show(&play, 0).time == -1.0f, "a match without a limit shows no clock");
}

/** A seat that leaves is out for good, in a round and between two. */
static void check_leaving(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_last_stand, (const int32_t[]){5, 0}, 3, 0);
    play.seats[2] = (ModeHostSeat){.reaches = MODE_HOST_NOTHING, .credited = MOTECH_GAME_SEAT_NONE};
    Play_Frame(&play, 0.5f);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_PLAY, "two are left");
    play.seats[0].credited = 2;
    Play_Fall(&play, 0, 2);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER, "a fall caused by one that left counts");
    Play_Ticks(&play, MODE_HOST_PAUSE);
    Test_Check(!play.seats[2].standing && play.host.match.phase == MOTECH_GAME_PHASE_PLAY, "the one that left stays away");
    Play_Fall(&play, 1, 0);
    play.seats[1].seated = false;
    Play_Ticks(&play, MODE_HOST_PAUSE);
    Test_Check(play.host.match.phase != MOTECH_GAME_PHASE_PLAY && play.host.seats[1].flags == 0,
               "one that leaves between rounds is stated in the next, which its rival then wins");
}

/** Seats that fall in the same frame: some tick has the first seat win and some tick another one. */
static void check_same_frame(void) {
    bool won[2] = {false, false};
    for (int32_t tick = 0; tick < MODE_HOST_SEATS; tick++) {
        ModePlay play;
        Play_Start(&play, &g_mode_last_stand, (const int32_t[]){1, 0}, 2, 0);
        Play_Ticks(&play, tick);
        play.seats[0].standing = play.seats[1].standing = false;
        play.seats[0].credited = 1;
        play.seats[1].credited = 0;
        Play_Frame(&play, 0.5f);
        Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_MATCH_OVER, "the match ends in that frame");
        won[play.host.match.result.seat] = true;
    }
    Test_Check(won[0] && won[1], "no seat always wins a fall in the same frame");
}

/** What cannot start: one fighter alone, and more teams than the host has room for. */
static void check_refusals(void) {
    ModeHost host;
    ModeHostSetup setup = {.mode = &g_mode_last_stand,
                           .values = (const int32_t[]){1, 0},
                           .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
                           .seated = {true},
                           .team = {MOTECH_GAME_TEAM_NONE}};
    Test_Check(ModeHost_Start(&host, &setup) == MOTECH_ERR_UNSUPPORTED && !ModeHost_Runs(&host), "one fighter is no match");
    setup.teams = MODE_HOST_SEATS + 1;
    Test_Check(ModeHost_Start(&host, &setup) == MOTECH_ERR_INVALID && !ModeHost_Runs(&host), "too many teams are refused");
}

int main(void) {
    check_solo();
    check_teams();
    check_time();
    check_leaving();
    check_same_frame();
    check_refusals();
    return 0;
}
