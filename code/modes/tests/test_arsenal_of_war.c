/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Arsenal of War through the host: the score and the weapon step of a fall, who is out and who wins. */
#include "mode_play.h"

/** Counts the loadouts the last frame asked for, and checks that each is the step of its seat. */
static uint32_t loadouts(const ModePlay *play) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < play->host.effect_count; i++) {
        const MoTechGameEffect *effect = &play->host.effects[i];
        if (effect->kind == MOTECH_GAME_EFFECT_LOADOUT) {
            Test_Check(effect->value == (int32_t)play->host.seats[effect->seat].tier, "a loadout is the step of the seat");
            count++;
        }
    }
    return count;
}

/** The fallen one loses a point and gains a better weapon, but only a rival gives that. */
static void check_falls(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_arsenal_of_war, (const int32_t[]){4, 0}, 3, 0);
    Test_Check(loadouts(&play) == 3, "everybody enters with the first weapon");
    for (uint32_t i = 0; i < 3; i++) {
        Test_Check(Play_Show(&play, i).score == 4 && (play.host.seats[i].flags & MOTECH_GAME_SEAT_RESTRICT_PICKUP) != 0,
                   "everybody starts with the score and without pickups");
    }
    Play_Fall(&play, 1, 0);
    Test_Check(Play_Show(&play, 1).score == 3 && play.host.seats[1].tier == 1, "a rival takes a point and gives a weapon");
    Test_Check(Play_Show(&play, 0).score == 4 && play.host.seats[0].tier == 0, "the rival itself gains nothing");
    Play_Return(&play, 1);
    Test_Check(loadouts(&play) == 1, "the next weapon comes with the return");
    Play_Fall(&play, 1, 1);
    Play_Return(&play, 1);
    Play_Fall(&play, 1, MOTECH_GAME_SEAT_NONE);
    Test_Check(Play_Show(&play, 1).score == 1 && play.host.seats[1].tier == 1, "a fall without a rival gives no weapon");
    Play_Return(&play, 1);
    Play_Fall(&play, 1, 2);
    Test_Check(Play_Show(&play, 1).score == 0 && !ModeHost_MayEnter(&play.host, 1), "without points a fighter is out");
    Test_Check(ModeHost_Runs(&play.host), "two fighters are left");
}

/** Teams: the scores count together, a teammate gives no weapon, and the last team wins. */
static void check_teams(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_arsenal_of_war, (const int32_t[]){1, 0}, 4, 2);
    Test_Check(Play_Show(&play, 0).score == 2, "a team shows the points of all its fighters");
    Play_Fall(&play, 0, 2);
    Test_Check(play.host.seats[0].tier == 0 && Play_Show(&play, 2).score == 1, "a teammate gives no weapon");
    Play_Fall(&play, 2, 1);
    Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.team == 1, "the last team wins");
}

/** Without time the highest score wins. */
static void check_time(void) {
    ModePlay play;
    Play_Start(&play, &g_mode_arsenal_of_war, (const int32_t[]){5, 60}, 3, 0);
    Play_Fall(&play, 0, 1);
    Play_Return(&play, 0);
    Play_Fall(&play, 1, 0);
    Play_Return(&play, 1);
    Play_Ticks(&play, 60 * MODE_HOST_TICKS);
    Test_Check(!ModeHost_Runs(&play.host) && play.host.match.result.seat == 2, "the highest score wins");
}

int main(void) {
    Test_Check(motech_game_mode_check(&g_mode_arsenal_of_war) == MOTECH_OK, "MoTech takes the table");
    check_falls();
    check_teams();
    check_time();
    return 0;
}
