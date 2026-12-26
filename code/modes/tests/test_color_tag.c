/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Color Tag through the host: the teams of a solo match, who recruits whom, and what ends a round and the match. */
#include "mode_play.h"

/** The team of a seat now. */
static uint32_t team(const ModePlay *play, uint32_t seat) {
    return play->host.seats[seat].team;
}

/** A seat falls and the game brings it back. */
static void recruit(ModePlay *play, uint32_t victim, uint32_t credited) {
    Play_Fall(play, victim, credited);
    if (play->host.match.phase == MOTECH_GAME_PHASE_PLAY) {
        Play_Return(play, victim);
    }
}

/** Every seat the host has starts on a team alone, so no count of fighters is too many. */
static void check_solo_teams(void) {
    for (uint32_t count = 2; count <= MODE_HOST_SEATS; count++) {
        ModePlay play;
        Play_Start(&play, &g_mode_color_tag, (const int32_t[]){1, 0}, count, 0);
        for (uint32_t i = 0; i < count; i++) {
            Test_Check(team(&play, i) == i, "a fighter starts on a team alone");
        }
        for (uint32_t i = 1; i < count; i++) {
            Test_Check(ModeHost_Runs(&play.host), "two teams are left");
            recruit(&play, i, 0);
            Test_Check(team(&play, i) == 0, "a fallen fighter joins its rival");
        }
        Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.team == 0, "one team is left");
        Test_Check(play.host.seats[0].score == (int32_t)count - 1, "the recruits of the round are in the score");
    }
}

/** Which falls move a fighter, and that the next round begins with the first teams. */
static void check_recruits(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_color_tag, (const int32_t[]){2, 0}, 4, 2);
    Test_Check(team(&play, 0) == 0 && team(&play, 1) == 1 && team(&play, 2) == 0, "chosen teams stay");
    recruit(&play, 0, 0);
    recruit(&play, 0, MOTECH_GAME_SEAT_NONE);
    recruit(&play, 0, 2);
    Test_Check(team(&play, 0) == 0 && play.host.seats[2].round_score == 0, "itself, nobody and a teammate recruit nobody");
    recruit(&play, 0, 1);
    recruit(&play, 1, 0);
    Test_Check(team(&play, 1) == 1, "a recruit fights for its new team, so this fall moves nobody");
    recruit(&play, 2, 0);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER && play.host.match.round_result.team == 1,
               "a recruit wins the round for its new team");
    Test_Check(Play_Show(&play, 1).score == 1 && Play_Show(&play, 0).score == 0,
               "the round counts for those that began on that team");
    Play_Ticks(&play, MODE_HOST_PAUSE + 1);
    Test_Check(team(&play, 0) == 0 && team(&play, 2) == 0 && play.host.seats[1].round_score == 0,
               "the next round begins with the first teams and no recruits");
}

/** Without time the team with the most recruits wins the round, and equal ones have no winner. */
static void check_time(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_color_tag, (const int32_t[]){5, 30}, 5, 0);
    recruit(&play, 1, 0);
    recruit(&play, 2, 3);
    recruit(&play, 4, 3);
    Play_Ticks(&play, 30 * MODE_HOST_TICKS);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER && play.host.match.round_result.team == 3,
               "most recruits win a round without time");
    Play_Ticks(&play, MODE_HOST_PAUSE + 1);
    recruit(&play, 1, 0);
    recruit(&play, 2, 3);
    Play_Ticks(&play, 30 * MODE_HOST_TICKS);
    Test_Check(play.host.match.phase == MOTECH_GAME_PHASE_ROUND_OVER &&
                   play.host.match.round_result.team == MOTECH_GAME_TEAM_NONE,
               "equal recruits, counted for this round alone, have no winner");
}

int main(void) {
    Test_Check(motech_game_mode_check(&g_mode_color_tag) == MOTECH_OK, "MoTech takes the table");
    check_solo_teams();
    check_recruits();
    check_time();
    return 0;
}
