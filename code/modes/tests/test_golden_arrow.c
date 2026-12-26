/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Golden Arrow through the host: who takes the arrow, what binds its holder, where it goes and what ends the match. */
#include "mode_play.h"

enum { ARROW = 0, RETURN_TICKS = 10 * MODE_HOST_TICKS };

/** The state of the arrow. */
static uint32_t arrow(const ModePlay *play) {
    return play->host.match.objects[ARROW].state;
}

/** Tells whether a seat may not shoot. */
static bool bound(const ModePlay *play, uint32_t seat) {
    return (play->host.seats[seat].flags & MOTECH_GAME_SEAT_RESTRICT_ATTACK) != 0;
}

/** A seat walks to the arrow for one frame. */
static void reach(ModePlay *play, uint32_t seat) {
    play->seats[seat].reaches = ARROW;
    Play_Frame(play, 0.5f);
    play->seats[seat].reaches = MODE_HOST_NOTHING;
}

/** The arrow changes hands by falls alone, and its holder cannot shoot. */
static void check_arrow(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_golden_arrow, (const int32_t[]){60, 0}, 3, 0);
    Test_Check(arrow(&play) == MOTECH_GAME_OBJECT_HOME, "the arrow starts at its place");
    reach(&play, 1);
    Test_Check(play.host.match.objects[ARROW].carrier == 1 && bound(&play, 1), "a seat takes the arrow and cannot shoot");
    reach(&play, 2);
    Test_Check(play.host.match.objects[ARROW].carrier == 1 && !bound(&play, 2), "a held arrow is not taken");
    Play_Ticks(&play, 2 * MODE_HOST_TICKS);
    Test_Check(Play_Show(&play, 1).score == 2 && Play_Show(&play, 0).score == 0, "the holder gathers seconds");
    Play_Fall(&play, 1, 0);
    Test_Check(arrow(&play) == MOTECH_GAME_OBJECT_DROPPED && !bound(&play, 1), "a fall drops the arrow");
    Play_Return(&play, 1);
    Test_Check(!bound(&play, 1), "a returned seat may shoot");
    Play_Ticks(&play, RETURN_TICKS - 3);
    Test_Check(arrow(&play) == MOTECH_GAME_OBJECT_DROPPED, "the arrow waits");
    Play_Ticks(&play, 3);
    Test_Check(arrow(&play) == MOTECH_GAME_OBJECT_HOME, "an arrow that nobody takes goes back");
    reach(&play, 2);
    play.seats[2].seated = play.seats[2].standing = false;
    Play_Frame(&play, 0.5f);
    Test_Check(arrow(&play) == MOTECH_GAME_OBJECT_DROPPED && ModeHost_Runs(&play.host), "a seat that leaves drops it");
}

/** The time a team held the arrow counts together, and enough of it wins. */
static void check_win(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_golden_arrow, (const int32_t[]){10, 0}, 4, 2);
    reach(&play, 1);
    Play_Ticks(&play, 6 * MODE_HOST_TICKS);
    Play_Fall(&play, 1, 0);
    reach(&play, 3);
    Play_Ticks(&play, 3 * MODE_HOST_TICKS);
    Test_Check(ModeHost_Runs(&play.host), "ten seconds are not full");
    Play_Ticks(&play, 2 * MODE_HOST_TICKS);
    Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.team == 1, "the team that held it ten seconds wins");
    Test_Check(Play_Show(&play, 1).score == 10 && Play_Show(&play, 2).score == 0, "each fighter shows the time of its team");
}

/** Without time the longest hold wins, and without any hold nobody does. */
static void check_time(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_golden_arrow, (const int32_t[]){600, 60}, 2, 0);
    reach(&play, 0);
    Play_Ticks(&play, 60 * MODE_HOST_TICKS);
    Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.seat == 0, "the longest hold wins");
    Play_Start(&play, &g_mode_golden_arrow, (const int32_t[]){600, 60}, 2, 0);
    Play_Ticks(&play, 60 * MODE_HOST_TICKS);
    Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.seat == MOTECH_GAME_SEAT_NONE, "no hold is a draw");
}

int main(void) {
    Test_Check(motech_game_mode_check(&g_mode_golden_arrow) == MOTECH_OK, "MoTech takes the table");
    check_arrow();
    check_win();
    check_time();
    return 0;
}
