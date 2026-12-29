/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Playerai_UpdateRoundLimits over the match of each cartridge type: the clock, a reached limit, the trial eliminations and
 * the times a round may not end. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_CALLS.H"
#include "match_roles.h"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "trace.h"

#include <stdlib.h>

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }
void Playerai_UpdateRoundLimits(CPlayerPool *world);

enum { CALL_END = 1 };
enum { SEATS = 8, LIMIT = 10, SECONDS = 15, CHARACTER_TALSET = 14, BOT_SEAT = 5, HUMANS = 4 };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
float g_frameElapsedTime;

static SharedPlayer g_players[SEATS];
static Shared_PlayerSettingsRecord *const g_records = g_gameSettings.playerSettings;
static int g_cinema;
static int g_cinemaWindow;
static int g_menuNodes;
static int g_activePlayers;
static int g_runnerRequest;
static int g_fragTagToggle;

s32 Cinema_IsSequenceActive(void) {
    return g_cinema;
}
s32 Cinema_IsSequenceInWindow(void) {
    return g_cinemaWindow;
}
s32 Menu_CountLiveNodes(void *head) {
    (void)head;
    return g_menuNodes;
}
s32 Playerai_CountActivePlayers(CPlayerPool *pool) {
    (void)pool;
    return g_activePlayers;
}
/* The game's own end: nothing happens once a round has ended. */
void Playerai_EndRound(void *round) {
    (void)round;
    CGameStatus *rules = &g_gameSettings.counters;
    if (rules->elapsed != 0 || rules->state != 0) {
        return;
    }
    rules->elapsed = 1;
    Trace(CALL_END, rules->humanWon, Float_Bits(rules->timeLimit), 0);
}
/* No mode runs here, so the limits of the cartridge count. */
bool G_GameModeFrame(CPlayerPool *world);
bool G_GameModeFrame(CPlayerPool *world) {
    (void)world;
    return false;
}
int Runner_TakeRoundEnd(int kind) {
    if (g_runnerRequest != kind) {
        return 0;
    }
    g_runnerRequest = RUNNER_END_NONE;
    return 1;
}
MoTechEngine *Sys_Engine(void) {
    return 0;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return 0;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = g_fragTagToggle;
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    abort();
}
s32 Player_GetPlayerIndex(CPlayerPool *pool, SharedPlayer *player) {
    (void)pool;
    return (s32)(player - g_players);
}

static CPlayerPool *Pool(void) {
    return &g_gameSession.menu[0];
}

/* Links the first count seats in seat order. */
static void Seat(int count) {
    Pool()->m_ActiveList.head = count ? &g_players[0] : 0;
    for (int i = 0; i < count; ++i) {
        g_players[i].next = i + 1 < count ? &g_players[i + 1] : 0;
    }
}

/* Seats 0 to 3 are humans on team 1, 4 to 7 bots on team 2. No match runs yet. */
static void Prepare(int poison, int hz) {
    Trace_Reset();
    memset(g_players, poison, sizeof g_players);
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_gameSession, poison, sizeof g_gameSession);
    memset(&g_gameSettings.counters, 0, sizeof g_gameSettings.counters);
    G_RolesEnd();
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        g_records[i].enabled = 0;
    }
    g_gameSettings.local = 1;
    g_gameSettings.controllerMode = 0;
    g_gameSession.simFrozen = 0;
    g_frameElapsedTime = 1.0f / (float)hz;
    g_cinema = g_cinemaWindow = g_menuNodes = g_fragTagToggle = 0;
    g_activePlayers = 1;
    g_runnerRequest = RUNNER_END_NONE;
    for (int i = 0; i < SEATS; ++i) {
        g_players[i].record = &g_records[i];
        g_players[i].playerIndex = i;
        g_players[i].computerControlled = i >= HUMANS;
        g_players[i].health = 100;
        g_records[i].score = 0;
        g_records[i].controlMode = 0;
        g_records[i].character = 0;
        memset(g_records[i].deathsSpecial, 0, sizeof g_records[i].deathsSpecial);
        g_records[i].enabled = 1;
        g_records[i].locked = i >= HUMANS;
        g_records[i].partner = 0;
        g_records[i].rank = i < HUMANS ? 1 : 2;
    }
    Seat(SEATS);
}

/* Prepares a match of a type in a trial kind, 0 for none, with one limit for each goal. */
static void Begin(int poison, int hz, int kind, int trial, int limit) {
    CGameStatus *rules = &g_gameSettings.counters;
    Prepare(poison, hz);
    g_gameSettings.controllerMode = (u8)trial;
    rules->teams = kind == ROLES_TEAM || kind == ROLES_CAPTURE_THE_FLAG;
    rules->mode = kind == ROLES_NONE || kind == ROLES_TEAM ? limit : 0;
    rules->m_FragTagLimit = rules->otherLimit = limit;
    G_RolesStart(kind);
}

static void Observe(void) {
    const CGameStatus *rules = &g_gameSettings.counters;
    Digest_Value(rules->elapsed);
    Digest_Value(rules->humanWon);
    Digest_Value(Float_Bits(rules->timeLimit));
}

/* One update ends the round or not, and records the winning side of a trial. -1 is not asked. */
static void Expect(s32 ends, s32 humanWon) {
    g_gameSettings.counters.humanWon = -1;
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(g_gameSettings.counters.elapsed == ends, "the limit answers");
    Test_Check(g_gameSettings.counters.humanWon == humanWon, "the winning side is recorded");
    Observe();
}

static void RunSoloLimit(int poison, int hz, int kind) {
    Begin(poison, hz, kind, 0, LIMIT);
    Test_SeatTotal(2, LIMIT - 1, LIMIT - 1);
    Expect(0, -1);
    Test_SeatTotal(2, LIMIT, LIMIT);
    Expect(1, -1);

    for (int trial = 1; trial <= 3; ++trial) {
        Begin(poison, hz, kind, trial, LIMIT);
        Test_SeatTotal(2, LIMIT, LIMIT);
        Expect(1, 1);

        /* Only in trial kind 1 does a bot's win not end the round. */
        Begin(poison, hz, kind, trial, LIMIT);
        Test_SeatTotal(BOT_SEAT, LIMIT, LIMIT);
        Expect(trial != 1, trial == 1 ? -1 : 0);
    }

    /* Who holds the seat decides whose win it is, not its number. */
    Begin(poison, hz, kind, 1, LIMIT);
    g_players[1].computerControlled = 1;
    Test_SeatTotal(1, LIMIT, LIMIT);
    Expect(0, -1);
    Begin(poison, hz, kind, 1, LIMIT);
    g_players[BOT_SEAT].computerControlled = 0;
    Test_SeatTotal(BOT_SEAT, LIMIT, LIMIT);
    Expect(1, 1);

    /* A tie in a trial goes to the first seat. */
    for (int trial = 1; trial <= 2; ++trial) {
        Begin(poison, hz, kind, trial, LIMIT);
        Test_SeatTotal(0, LIMIT, LIMIT);
        Test_SeatTotal(BOT_SEAT, LIMIT, LIMIT);
        Expect(1, 1);
    }

    Begin(poison, hz, kind, 0, LIMIT);
    Test_SeatTotal(0, LIMIT, LIMIT);
    g_cinema = 1;
    Expect(0, -1);
    g_cinema = 0;
    g_cinemaWindow = 1;
    Expect(0, -1);

    Begin(poison, hz, kind, 0, 0);
    Test_SeatTotal(0, LIMIT, LIMIT);
    Expect(0, -1);

    Begin(poison, hz, kind, 0, LIMIT);
    g_runnerRequest = RUNNER_END_WIN;
    Expect(1, 1);
}

/* The original counts a score of zero as one at a limit of zero. The option brings that back, and it still ends no match. */
static void RunZeroLimit(int poison, int hz) {
    for (int trial = 0; trial <= 2; ++trial) {
        Begin(poison, hz, ROLES_NONE, trial, 0);
        Test_Check(!Playerai_ZeroLimitWins(Pool()), "the option is off");
        g_fragTagToggle = 1;
        Expect(0, trial == 0 ? -1 : 1);
        Test_Check(Playerai_ZeroLimitWins(Pool()), "a player with no points reaches a limit of zero");
        for (int i = 0; i < HUMANS; ++i) {
            g_records[i].score = -1;
        }
        Expect(0, trial == 0 ? -1 : 0);
        Test_Check(Playerai_ZeroLimitWins(Pool()) == (trial != 1), "a bot does, but not for a trial of one player");
        g_gameSettings.counters.teams = 1;
        Test_Check(!Playerai_ZeroLimitWins(Pool()), "a team never does");
    }
}

static void RunTeamLimit(int poison, int hz, int kind) {
    for (int trial = 0; trial <= 2; ++trial) {
        for (int winner = 1; winner <= 2; ++winner) {
            Begin(poison, hz, kind, trial, LIMIT);
            Test_TeamTotal(winner, LIMIT, LIMIT);
            const bool people = winner == 1;
            /* Opponents end no trial of one player, and none by its flags. */
            const bool ends = people || trial == 0 || (trial == 2 && kind == ROLES_TEAM);
            Expect(ends, trial == 0 || !ends ? -1 : people);
        }
    }
    Begin(poison, hz, kind, 1, LIMIT);
    Test_TeamTotal(1, LIMIT, LIMIT);
    Test_TeamTotal(2, LIMIT, LIMIT);
    Expect(1, 1);

    Begin(poison, hz, kind, 0, 0);
    Test_TeamTotal(1, LIMIT, LIMIT);
    Expect(0, -1);

    /* The match counts frags or captures, never one for the other. */
    Begin(poison, hz, kind, 0, LIMIT);
    Test_TeamTotal(1, kind == ROLES_TEAM ? 0 : LIMIT, kind == ROLES_TEAM ? LIMIT : 0);
    Expect(0, -1);
}

static void RunClock(int poison, int hz) {
    for (int trial = 0; trial <= 3; trial += 3) {
        Begin(poison, hz, ROLES_NONE, trial, 0);
        g_gameSettings.counters.timeLimit = (float)SECONDS;
        G_RolesStart(ROLES_NONE);
        g_gameSettings.counters.humanWon = 1;
        int ticks = 0;
        while (!g_gameSettings.counters.elapsed && ticks < SECONDS * hz + 3) {
            Playerai_UpdateRoundLimits(Pool());
            ++ticks;
        }
        Test_Check(ticks >= SECONDS * hz - 2 && ticks <= SECONDS * hz + 2,
                   "the clock runs out after its seconds at every tick rate");
        Test_Check(Trace_Count(CALL_END) == 1 && g_gameSettings.counters.timeLimit == 0.0f,
                   "an expired clock ends the round once and stays at zero");
        Test_Check(g_gameSettings.counters.humanWon == (trial != 3),
                   "running out of time loses trial kind 3");
        Test_Check(g_cartridge_host.match.phase == MOTECH_GAME_PHASE_MATCH_OVER && !G_MatchEndedAtGoal(),
                   "the match is over by time");
        Playerai_UpdateRoundLimits(Pool());
        Test_Check(Trace_Count(CALL_END) == 1, "an ended round is left alone");
        Digest_Value(ticks);
        Observe();
    }

    /* Each of these holds the clock. */
    for (int hold = 0; hold < 6; ++hold) {
        Prepare(poison, hz);
        g_gameSettings.counters.timeLimit = (float)SECONDS;
        g_cinema = hold == 0;
        g_cinemaWindow = hold == 1;
        g_menuNodes = hold == 2;
        g_gameSession.simFrozen = hold == 3;
        g_activePlayers = hold != 4;
        g_gameSettings.local = hold != 5;
        Playerai_UpdateRoundLimits(Pool());
        Test_Check(g_gameSettings.counters.timeLimit == (float)SECONDS &&
                       !g_gameSettings.counters.elapsed,
                   "the clock holds");
        Observe();
    }

    Prepare(poison, hz);
    g_gameSettings.counters.timeLimit = 0.0f;
    g_runnerRequest = RUNNER_END_TIME_UP;
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 1, "a requested time up ends a match with no clock");
    Observe();
}

static void RunScoreEnds(int poison, int hz) {
    Begin(poison, hz, ROLES_NONE, 0, LIMIT);
    Test_SeatTotal(BOT_SEAT, LIMIT, 0);
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 1, "a reached limit ends the round");
    Observe();

    for (int hold = 0; hold < 4; ++hold) {
        Begin(poison, hz, hold == 2 ? ROLES_FRAG_TAG : ROLES_NONE, 0, LIMIT);
        Test_SeatTotal(0, LIMIT, 0);
        g_menuNodes = hold == 0;
        g_gameSession.simFrozen = hold == 1;
        g_cinema = hold == 3;
        Playerai_UpdateRoundLimits(Pool());
        Test_Check(Trace_Count(CALL_END) == 0, "the score waits");
        Observe();
    }

    /* A boss trial has no score limit: a requested win ends it. */
    Prepare(poison, hz);
    g_runnerRequest = RUNNER_END_WIN;
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 1 && g_gameSettings.counters.humanWon == 1,
               "a requested win ends a match without a limit");
    Observe();
}

/* The trial eliminations: every opponent (controlMode set) out of health. */
static void RunElimination(int poison, int hz) {
    Prepare(poison, hz);
    g_gameSettings.counters.enabled = 1;
    g_records[4].controlMode = g_records[5].controlMode = 1;
    g_players[4].health = 0;
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 0, "one opponent still stands");
    g_players[5].health = 0;
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 1 && g_gameSettings.counters.humanWon == 1,
               "the last opponent ends the trial");
    Observe();

    for (int lives = 2; lives <= 3; ++lives) {
        Prepare(poison, hz);
        g_gameSettings.counters.enabled = 1;
        g_gameSettings.counters.m_nTalsetLives = lives;
        g_records[4].controlMode = 1;
        g_records[4].character = CHARACTER_TALSET;
        g_players[4].health = 0;
        Playerai_UpdateRoundLimits(Pool());
        Test_Check(Trace_Count(CALL_END) == (lives == 3), "the Tal Set ends at the third life");
        Observe();
    }

    /* With nobody marked as an opponent the count of the fallen equals the count of opponents. */
    Prepare(poison, hz);
    g_gameSettings.counters.enabled = 1;
    Seat(0);
    Playerai_UpdateRoundLimits(Pool());
    Test_Check(Trace_Count(CALL_END) == 1, "an empty trial is won at once");
    Observe();
}

static void Suite(int poison, int hz) {
    RunSoloLimit(poison, hz, ROLES_NONE);
    RunSoloLimit(poison, hz, ROLES_FRAG_TAG);
    RunZeroLimit(poison, hz);
    RunTeamLimit(poison, hz, ROLES_TEAM);
    RunTeamLimit(poison, hz, ROLES_CAPTURE_THE_FLAG);
    RunClock(poison, hz);
    RunScoreEnds(poison, hz);
    RunElimination(poison, hz);
}

int main(void) {
    Trace_CheckDeterminism(Suite);
    puts("game_player_limit: ok");
    return 0;
}
