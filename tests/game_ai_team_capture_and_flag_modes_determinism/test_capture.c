/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Capture the flag: the claim, the drop on death, the capture at a base, the release of the player
 * who waits and the limits of the match. The flag has no return timer: a dropped flag goes back at
 * once. */
#include "test_world.h"

enum { STEP_REVIVE = 0, STEP_OVER = 2, STEP_HELD = 3 };
enum { FIRST_BASE = 1619, BASES = 4 };

static void boot_flag(void) {
    World_Boot(0xA5, MODE_FLAG, 1);
    World_Teams(0, 1, 2, 3);
}

static void check_start(void) {
    boot_flag();
    const CGameStatus *rules = World_Rules();
    Test_Check(G_CaptureRuns() && rules->teams == 1 && !G_FragTagRuns(),
               "a flag match is a team match");
    Test_Check(rules->otherLimit == 10 && rules->timeLimit == 900.0f,
               "the match takes its limits from the settings");
    Test_Check(!G_FlagIsCarried() && rules->elapsed == 0 && rules->round == 0,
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
    Test_Check(World_OnlyIt() == -1 && !G_FlagIsCarried(),
               "a dead player takes no flag");

    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 1, "the spawner offers a flag that nobody holds");

    World_ForgetEvents();
    World_ClaimFlag(1, 1);
    Test_Check(World_OnlyIt() == 1 && G_FlagIsCarried(),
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
    Test_Check(World_OnlyIt() == 1 && G_FlagIsCarried(),
               "the death of another player leaves the flag");
    Test_Check(World_Events(EVENT_ACTOR_STATE) == 0, "and leaves the flag actor alone");

    World_ForgetEvents();
    World_Kill(1);
    Test_Check(World_OnlyIt() == -1 && World_Record(1)->assigned == 0,
               "a dead carrier drops the flag");
    Test_Check(!G_FlagIsCarried(), "the flag is free at once");
    Test_Check(World_Events(EVENT_ACTOR_STATE) == 1 && World_Last(EVENT_ACTOR_STATE) == 1,
               "the flag actor returns");
    Test_Check(World_Events(EVENT_MESSAGE) == SEATS &&
                   World_Last(EVENT_MESSAGE) == World_TextKey("Flag returned"),
               "every player is told that the flag returned");
    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 1, "the spawner offers the flag again");
    Test_Check(World_Rules()->counts[1] == 0 && World_Record(1)->resultAlternate == 0,
               "a drop is no capture");

    G_RolesEnd();
    World_ForgetEvents();
    World_SpawnFlag();
    Test_Check(World_Events(EVENT_SPAWN) == 0, "a match without a flag offers none, where bots would wait for it");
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
        Test_Check(!G_FlagIsCarried() && rules->m_CTFMode == STEP_REVIVE,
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
    G_RolesEnd();
    World_Record(2)->assigned = 1;
    World_Release();
    Test_Check(World_Record(2)->assigned == 1, "a match without the flag rule releases nobody");
}

/** A seat takes the flag to a base, and the round of the flag goes on. */
static void capture(int seat) {
    World_ClaimFlag(seat, 1);
    World_Release();
    World_TouchBase(FIRST_BASE, seat, 0.0f);
    World_Release();
}

/** Starts a flag match over with another flag limit. */
static void limit_flags(int flags) {
    boot_flag();
    World_Rules()->otherLimit = flags;
    G_RolesStart(ROLES_CAPTURE_THE_FLAG);
}

/* The menu calls the flag limit "Flags" and the match keeps it in otherLimit. The captures of a team
 * reach it, as the score on the screen counts them. Kill points never do. */
static void check_limits(void) {
    limit_flags(2);
    const CGameStatus *rules = World_Rules();
    for (int i = 0; i < 5; ++i) {
        G_MatchFall(World_Record(2), World_Record(1));
    }
    World_Release();
    Test_Check(rules->scores[1] == 5 && rules->elapsed == 0, "kill points do not end the match");
    capture(1);
    Test_Check(rules->counts[1] == 1 && rules->elapsed == 0, "a team below the limit plays on");
    World_ForgetEvents();
    capture(1);
    Test_Check(rules->elapsed == 1 && rules->round == 1, "captures at the limit end the match");
    Test_Check(G_MatchEndedAtGoal() && g_cartridge_host.match.result.team == 1, "and the team wins it");
    Test_Check(World_Events(EVENT_PLAYER_STATE) == SEATS && World_Last(EVENT_PLAYER_STATE) == 21,
               "every player leaves play");
    G_MatchFall(World_Record(2), World_Record(1));
    Test_Check(rules->scores[1] == 5 && !G_FlagClaim(World_Record(0)), "a match that is over counts nothing more");

    limit_flags(0);
    for (int i = 0; i < 20; ++i) {
        capture(1);
    }
    Test_Check(rules->counts[1] == 20 && rules->elapsed == 0, "a limit of 0 is no limit");

    limit_flags(2);
    g_gameSettings.controllerMode = 1;
    capture(1);
    capture(1);
    Test_Check(rules->counts[1] == 2 && rules->elapsed == 0 && rules->humanWon == 0,
               "in a trial a computer team does not end the round");
    capture(0);
    capture(0);
    Test_Check(rules->elapsed == 1 && rules->humanWon == 1, "the human team does");
}

static void check_team_score(void) {
    /* Match type, victim, team of the victim, then the points of the team and of the killer, who is seat 0 on team 1. */
    static const int rows[][5] = {{MODE_TEAM, 1, 2, 1, 1}, {MODE_TEAM, 1, 1, -1, -1}, {MODE_TEAM, 0, 1, -1, -1},
                                  {MODE_FLAG, 1, 2, 1, 1}, {MODE_FLAG, 1, 1, -1, -1}, {MODE_FLAG, 0, 1, 0, -1},
                                  {MODE_SOLO, 1, 1, 0, 1}, {MODE_SOLO, 0, 1, 0, -1}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        World_Boot(0x5A, (MatchMode)rows[i][0], 1);
        World_Teams(1, 1, 0, 0);
        World_Record(rows[i][1])->rank = (u8)rows[i][2];
        G_MatchFall(World_Record(rows[i][1]), World_Record(0));
        Test_Check(World_Rules()->scores[1] == rows[i][3] && World_Record(0)->score == rows[i][4],
                   "each match type counts a fall its own way");
        Test_Check(World_Rules()->counts[1] == 0, "and no fall is a capture");
    }
    World_Boot(0x5A, MODE_FLAG, 1);
    World_Teams(5, NO_TEAM, 0, 0);
    capture(0);
    G_MatchFall(World_Record(1), World_Record(0));
    for (int team = 0; team < 5; ++team) {
        Test_Check(World_Rules()->counts[team] == 0 && World_Rules()->scores[team] == 0,
                   "no row moves for a team out of range");
    }
    Test_Check(World_Record(0)->resultAlternate == 1, "the player keeps its own capture");
    World_Boot(0x5A, MODE_TEAM, 1);
    G_MatchFall(World_Record(1), World_Record(0));
    Test_Check(World_Record(0)->score == -1, "two people who chose no team yet count as teammates");
}

/* The bases of an arena show in a match for the flag alone. Every other object shows in every match. */
static void check_bases_show(void) {
    static const MatchMode modes[] = {MODE_FLAG, MODE_TAG, MODE_TEAM, MODE_SOLO};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        World_Boot(0x5A, modes[i], 1);
        for (u16 base = 1619; base <= 1622; ++base) {
            Test_Check(World_StartObject(base) == (modes[i] == MODE_FLAG ? OBJECT_SHOWN : 0U),
                       "a base is there in Capture the Flag and gone in any other match");
            Test_Check(World_LinkObject(base) == (modes[i] == MODE_FLAG ? 2 : 0),
                       "a link of the arena wakes a base in Capture the Flag alone");
            Test_Check(World_ObjectTakesTouch(base) == (modes[i] == MODE_FLAG),
                       "a fighter who walks past wakes a base in Capture the Flag alone");
        }
        Test_Check(World_LinkObject(1614) == 2 && World_ObjectTakesTouch(1614),
                   "the links and a touch still reach a tag platform");
        Test_Check(World_StartObject(1618) == OBJECT_SHOWN && World_StartObject(1623) == OBJECT_SHOWN &&
                       World_StartObject(1614) == OBJECT_SHOWN,
                   "the objects beside them in number and a tag platform stay");
    }
}

void Test_Capture(void) {
    check_bases_show();
    check_start();
    check_claim();
    check_drop();
    check_capture_touch();
    check_release_steps();
    check_limits();
    check_team_score();
}
