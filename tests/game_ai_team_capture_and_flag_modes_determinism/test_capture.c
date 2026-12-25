/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Capture the flag: the claim, the drop on death, the capture at a base, the release of the player
 * who waits and the limits of the match. The flag has no return timer: a dropped flag goes back at
 * once. */
#include "test_world.h"

extern void Playerai_UpdateTeamScore(SharedPlayer *a, SharedPlayer *b, s32 mode);
extern s32 Player_CheckTeamPointWin(CPlayerPool *pool);

enum { STEP_REVIVE = 0, STEP_POINT = 1, STEP_OVER = 2, STEP_HELD = 3 };
enum { FIRST_BASE = 1619, BASES = 4 };

static void boot_flag(void) {
    World_Boot(0xA5, MODE_FLAG, 1);
    World_Teams(0, 1, 2, 3);
}

static void check_start(void) {
    boot_flag();
    const CGameStatus *rules = World_Rules();
    Test_Check(rules->m_bCTFOn == 1 && rules->teams == 1 && rules->m_bFragTagOn == 0,
               "a flag match is a team match");
    Test_Check(rules->otherLimit == 10 && rules->timeLimit == 900.0f,
               "the match takes its limits from the settings");
    Test_Check(rules->m_CTFPlayerWithFlag == 0 && rules->elapsed == 0 && rules->round == 0,
               "the match starts clean");
    for (int team = 0; team < 5; ++team) {
        Test_Check(rules->scores[team] == 0 && rules->counts[team] == 0,
                   "no team has points or captures");
    }
}

static void check_claim(void) {
    boot_flag();
    g_w.players[2].health = 0;
    World_ClaimFlag(2, 0);
    Test_Check(World_OnlyIt() == -1 && World_Rules()->m_CTFPlayerWithFlag == 0,
               "a dead player takes no flag");

    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 1, "the spawner offers a flag that nobody holds");

    World_ForgetEvents();
    World_ClaimFlag(1, 1);
    Test_Check(World_OnlyIt() == 1 && World_Rules()->m_CTFPlayerWithFlag == 1,
               "the claim makes one carrier");
    Test_Check(World_Events(EVENT_MESSAGE) == SEATS - 1, "every other player is told");
    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 0,
               "the spawner holds back while a player has the flag");

    World_Release();
    Test_Check(World_Rules()->m_CTFMode == STEP_HELD && World_OnlyIt() == 1 &&
                   World_Record(1)->score == 0,
               "the frame after a claim leaves the carrier and scores nothing");
}

static void check_drop(void) {
    boot_flag();
    World_ClaimFlag(1, 1);
    World_Release();

    World_ForgetEvents();
    World_Kill(3);
    Test_Check(World_OnlyIt() == 1 && World_Rules()->m_CTFPlayerWithFlag == 1,
               "the death of another player leaves the flag");
    Test_Check(World_Events(EVENT_ACTOR_STATE) == 0, "and leaves the flag actor alone");

    World_ForgetEvents();
    World_Kill(1);
    Test_Check(World_OnlyIt() == -1 && World_Record(1)->assigned == 0,
               "a dead carrier drops the flag");
    Test_Check(World_Rules()->m_CTFPlayerWithFlag == 0, "the flag is free at once");
    Test_Check(World_Events(EVENT_ACTOR_STATE) == 1 && World_Last(EVENT_ACTOR_STATE) == 1,
               "the flag actor returns");
    Test_Check(World_Events(EVENT_MESSAGE) == SEATS &&
                   World_Last(EVENT_MESSAGE) == World_TextKey("Flag returned"),
               "every player is told that the flag returned");
    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 1, "the spawner offers the flag again");
    Test_Check(World_Rules()->counts[1] == 0 && World_Record(1)->resultAlternate == 0,
               "a drop is no capture");
}

static void check_capture_touch(void) {
    static const uint32_t cues[] = {742, 740, 744, 748};
    for (int team = 0; team < 4; ++team) {
        /* The unit does not ask whose base it is: each of the four counts for the team of the
         * carrier. */
        const u16 base = (u16)(FIRST_BASE + (team + 1) % BASES);
        boot_flag();
        World_ClaimFlag(team, 1);
        World_Release();

        World_TouchBase(base, team, 123.0f);
        Test_Check(World_OnlyIt() == team && World_Rules()->counts[team] == 0,
                   "123 units away is no capture");

        World_ForgetEvents();
        /* The distance is cut to whole units before the limit of 122.88. */
        World_TouchBase(base, team, 122.9f);
        const CGameStatus *rules = World_Rules();
        Test_Check(rules->counts[team] == 1 && World_Record(team)->resultAlternate == 1,
                   "a touch is one capture");
        Test_Check(World_OnlyIt() == -1 && World_Record(team)->assigned == 1,
                   "the captor gives up the flag and waits");
        Test_Check(rules->m_CTFPlayerWithFlag == 0 && rules->m_CTFMode == STEP_REVIVE,
                   "the flag round starts over");
        Test_Check(World_Last(EVENT_SOUND) == cues[team], "the capture plays the cue of the team");
        Test_Check(World_Events(EVENT_MESSAGE) == SEATS, "every player is told of the capture");
        Test_Check(rules->scores[team] == 0, "a capture gives no kill points");

        World_TouchBase(base, team, 0.0f);
        Test_Check(rules->counts[team] == 1, "a player without the flag captures nothing");

        g_cinema_active = 1;
        World_Release();
        Test_Check(World_Record(team)->assigned == 1, "nothing is released during a cutscene");
        g_cinema_active = 0;
        World_Release();
        Test_Check(World_Record(team)->assigned == 0 && rules->m_CTFMode == STEP_HELD,
                   "then the captor is released");
    }
}

static void check_release_steps(void) {
    boot_flag();
    World_Record(2)->assigned = 1;
    World_Rules()->m_CTFMode = STEP_POINT;
    World_Release();
    Test_Check(World_Record(2)->assigned == 0 && World_Record(2)->score == 1 &&
                   World_Rules()->m_CTFMode == STEP_OVER,
               "the point step releases the waiting player with a point");

    for (int step = STEP_OVER; step <= STEP_HELD; ++step) {
        World_Record(2)->assigned = 1;
        World_Rules()->m_CTFMode = step;
        World_Release();
        Test_Check(World_Record(2)->assigned == 1 && World_Rules()->m_CTFMode == step,
                   "a closed step releases nobody");
    }

    for (int i = 0; i < SEATS; ++i) {
        World_Record(i)->assigned = 1;
    }
    World_Rules()->m_CTFMode = STEP_REVIVE;
    World_Release();
    Test_Check(World_Rules()->m_CTFMode == STEP_REVIVE && World_Record(0)->assigned == 1,
               "with nobody left in the round nothing moves");

    boot_flag();
    World_Rules()->m_bCTFOn = 0;
    World_Record(2)->assigned = 1;
    World_Release();
    Test_Check(World_Record(2)->assigned == 1, "a match without the flag rule releases nobody");
}

/* The menu calls the flag limit "Flags" and the match keeps it in otherLimit, but the only reader
 * of otherLimit compares the kill points of the teams with it, not their captures. These checks
 * hold what the units do today. */
static void check_limits(void) {
    boot_flag();
    CGameStatus *rules = World_Rules();
    rules->otherLimit = 2;
    rules->counts[1] = 2;
    World_Release();
    Test_Check(rules->elapsed == 0, "captures at the limit do not end the match");

    rules->scores[1] = 1;
    World_Release();
    Test_Check(rules->elapsed == 0, "a team below the limit plays on");
    rules->scores[1] = 2;
    World_ForgetEvents();
    World_Release();
    Test_Check(rules->elapsed == 1 && rules->round == 1, "kill points at the limit end the match");
    Test_Check(World_Events(EVENT_PLAYER_STATE) == SEATS && World_Last(EVENT_PLAYER_STATE) == 21,
               "every player leaves play");

    boot_flag();
    rules = World_Rules();
    rules->otherLimit = 0;
    rules->scores[1] = 99;
    Test_Check(Player_CheckTeamPointWin(World_Pool()) == 0, "a limit of 0 is no limit");

    rules->otherLimit = 2;
    g_gameSettings.controllerMode = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    Test_Check(Player_CheckTeamPointWin(World_Pool()) == 0 && rules->humanWon == 0,
               "in a trial a computer team does not end the round");
    rules->scores[0] = 2;
    Test_Check(Player_CheckTeamPointWin(World_Pool()) == 1 && rules->humanWon == 1,
               "the human team does");
}

static void check_team_score(void) {
    /* Mode, team of the other player, points and captures the team of the first player gets. */
    static const int rows[][4] = {{0, 1, -1, 0}, {1, 2, 1, 0}, {1, 1, 0, 0}, {2, 2, 1, 0},
                                  {2, 1, -1, 0}, {3, 1, 0, 1}, {4, 2, 0, 0}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        World_Boot(0x5A, MODE_TEAM, 1);
        World_Teams(1, (u8)rows[i][1], 0, 0);
        Playerai_UpdateTeamScore(&g_w.players[0], &g_w.players[1], rows[i][0]);
        Test_Check(World_Rules()->scores[1] == rows[i][2] && World_Rules()->counts[1] == rows[i][3],
                   "each scoring mode moves its own column");
    }
    World_Boot(0x5A, MODE_FLAG, 1);
    World_Teams(1, 2, 0, 0);
    Playerai_UpdateTeamScore(&g_w.players[0], &g_w.players[1], 0);
    Test_Check(World_Rules()->scores[1] == 0, "a flag match takes no point for a loss");

    World_Teams(5, 2, 0, 0);
    Playerai_UpdateTeamScore(&g_w.players[0], &g_w.players[1], 3);
    World_Teams(1, 2, 0, 0);
    World_Rules()->teams = 0;
    Playerai_UpdateTeamScore(&g_w.players[0], &g_w.players[1], 3);
    for (int team = 0; team < 5; ++team) {
        Test_Check(World_Rules()->counts[team] == 0,
                   "no row moves for a team out of range or without teams");
    }
}

void Test_Capture(void) {
    check_start();
    check_claim();
    check_drop();
    check_capture_touch();
    check_release_steps();
    check_limits();
    check_team_score();
}
