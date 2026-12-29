/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The life of a match on the real round units: the start transition, the clock at several tick
 * rates, the end by time, by score or by elimination, the wipe, the Frag Tag pick and the clock on
 * screens of odd shapes. The game has no overtime, so a tie at the end of the time ends the match
 * like any other score. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "match_roles.h"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_FIT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "determinism.h"

extern void Playerai_UpdateRoundLimits(CPlayerPool *pool);
extern s32 Frontend_GetMatchEndReason(void);
extern int Playerai_BeginRoundEnd(char *pool);
/* The matches of this test have no boss, so they have no gauge to settle. */
void Nav_SettleBossGauges(const void *pool);
void Nav_SettleBossGauges(const void *pool) {
    (void)pool;
}
extern void Player_UpdateFragTagSelection(s8 *pool);
extern void Match_StartMatchTransition(GameSession *session, s32 key);
extern void Match_ResetGameClockAndSelectSpawn(GameSession *session);
extern void Match_ResetMatchControllerState(char *match);
extern f32 g_frameElapsedTime;
extern u32 g_gameLoopFrameCount;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

enum { SEATS = 8, UNITS_PER_SECOND = 15, MINUTE_UNITS = 60 * UNITS_PER_SECOND, END_STATE = 21 };

static const int k_rates[] = {37, 60, 144, 984};

static SharedPlayer s_players[SEATS];
static ActorHealthDefinition s_body = {.health = 100};
static CPlayerPool s_pool;
static int s_end_states, s_placed;
static float s_square;

s32 Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    Test_Check(state == END_STATE, "a round end puts every player in the round end state");
    return ++s_end_states;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
void Rumble_FreeAllPoolNodes(void *pool) {
    (void)pool;
}
s32 Scene_FindPlacedObjectsByKey(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    (void)world;
    (void)kind;
    (void)key;
    (void)out;
    (void)max;
    return s_placed;
}
s32 Graphu64_NextRandom(void) {
    return 5;
}
bool G_FrontendActive(void) {
    return false;
}
void G_MusicPlay(uint32_t track) {
    (void)track;
}
void Playerai_InitializePlayerHealth(void *player) {
    (void)player;
}
void Player_ResetPlayerWeapons(void *player) {
    (void)player;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    return cue;
}
s32 Actor_RequestActorState(void *actor, void *controller, s32 action) {
    (void)actor;
    (void)controller;
    return action;
}
void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)player;
    (void)model;
    (void)scale;
    (void)reset;
}

/** Seats players in the pool of a new match, as many as named, with no clock and no limit. */
static CGameStatus *seat_match(int players) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(&s_pool, 0, sizeof s_pool);
    s_end_states = 0;
    G_RolesEnd();
    for (int i = 0; i < players; i++) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].playerIndex = i;
        s_players[i].controlKind = 1;
        s_players[i].health = 1;
        s_players[i].actor.definition = &s_body;
        s_players[i].next = i + 1 < players ? &s_players[i + 1] : NULL;
        g_gameSettings.playerSettings[i].enabled = 1;
    }
    s_pool.m_Players = s_players;
    s_pool.m_ActiveList.head = players > 0 ? &s_players[0] : NULL;
    s_pool.m_ActiveList.tail = players > 0 ? &s_players[players - 1] : NULL;
    s_pool.m_ActiveList.count = players;
    s_pool.count = players;
    g_gameSettings.local = 1;
    g_gameSession.simFrozen = 0;
    return &g_gameSettings.counters;
}

/** Runs ticks until the round ends or the tick budget is spent, and returns the ticks run. */
static int run_ticks(int budget) {
    enum { TICKS_PER_POISON = 8192 };
    int ticks = 0;
    while (ticks < budget && g_gameSettings.counters.elapsed == 0) {
        /* Poisoning costs far more than a tick, so only every so often. */
        if (ticks % TICKS_PER_POISON == 0) {
            Poison_Stack();
        }
        Playerai_UpdateRoundLimits(&s_pool);
        ticks++;
    }
    return ticks;
}

/** The start of a match clears the clock and picks the mode that follows, and the wipe clears the
 * mode flags. */
static void check_start_and_wipe(Digest *digest) {
    CGameStatus *rules = seat_match(SEATS);
    for (unsigned variant = 0; variant < 4; variant++) {
        g_gameSettings.local = (u8)(variant % 2U);
        rules->transitionActive = (s32)(variant / 2U);
        rules->m_GameTimeSeconds = 41.0f;
        rules->first = 7;
        s_placed = (int)(variant % 2U);
        Match_StartMatchTransition(&g_gameSession, 33);
        Test_Check(g_gameSession.phase == 2 && g_gameSession.target == (variant == 3 ? 13 : 12),
                   "the start fades to the intro only for a local match with a pending transition");
        Test_Check(g_gameSession.selector == (s_placed ? 33 : 0) &&
                       rules->m_GameTimeSeconds == 0.0f && rules->first == 0,
                   "the start keeps a placed spawn and clears the clock");
        DIGEST_ADD(digest, g_gameSession.selector);
        DIGEST_ADD(digest, g_gameSession.target);
    }
    rules->m_GameTimeHours = 3.0f;
    s_placed = 0;
    Match_ResetGameClockAndSelectSpawn(&g_gameSession);
    Test_Check(rules->m_GameTimeHours == 0.0f && g_gameSession.selector == 0 &&
                   g_gameSession.target == 12,
               "a clock reset with no spawn selects the first");

    rules->teams = rules->first = rules->transitionActive = 1;
    Test_Roles(ROLES_FRAG_TAG);
    rules->scores[2] = 9;
    Match_ResetMatchControllerState((char *)&g_gameSession);
    Test_Check(!rules->teams && !G_FragTagRuns() && !G_CaptureRuns() && !rules->first &&
                   !rules->transitionActive,
               "the wipe clears the mode flags");
    Test_Check(rules->scores[2] == 9 && g_gameSession.target == 1,
               "the wipe keeps the scores for the results");
    DIGEST_ADD(digest, g_gameSettings);
}

/** A one minute match ends once, at the same tick for the same rate, and reports that the time ran
 * out. */
static void check_clock(Digest *digest) {
    for (size_t r = 0; r < sizeof k_rates / sizeof k_rates[0]; r++) {
        for (int teams = 0; teams < 2; teams++) {
            CGameStatus *rules = seat_match(SEATS);
            rules->teams = teams;
            rules->scores[0] = rules->scores[1] = 4; /* a tie */
            g_gameSettings.laps = 1;
            rules->timeLimit = MINUTE_UNITS;
            g_frameElapsedTime = (float)UNITS_PER_SECOND / (float)k_rates[r];
            const int ticks = run_ticks(k_rates[r] * 120);
            const int nominal = k_rates[r] * 60;
            Test_Check(rules->elapsed == 1 && rules->timeLimit == 0.0f,
                       "the time ends the match at zero, tie or not");
            Test_Check(ticks > nominal - nominal / 100 && ticks < nominal + nominal / 100,
                       "after one minute of ticks");
            Test_Check(rules->round == teams && s_end_states == SEATS,
                       "every player ends the round once");
            Test_Check(Frontend_GetMatchEndReason() == MATCH_END_TIME_UP, "the reason is the time");
            Playerai_UpdateRoundLimits(&s_pool);
            Test_Check(s_end_states == SEATS, "an ended match does not end again");
            Test_Check(Playerai_BeginRoundEnd((char *)&s_pool) == 1 && rules->state == 1,
                       "the round end begins");
            DIGEST_ADD(digest, ticks);
            DIGEST_ADD(digest, g_gameSettings);
        }
    }
}

/** A paused clock, an empty match, no limit and hostile times never end a match on their own. */
static void check_clock_stops(Digest *digest) {
    static const float limits[] = {0.0f, -1.0f, -INFINITY, INFINITY, NAN};
    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; i++) {
        CGameStatus *rules = seat_match(SEATS);
        rules->timeLimit = limits[i];
        g_frameElapsedTime = 0.25f;
        Test_Check(run_ticks(100) == 100 && rules->elapsed == 0,
                   "no, negative and non finite limits never expire");
        Digest_Add(digest, &rules->timeLimit, sizeof rules->timeLimit);
    }
    static const float frames[] = {0.0f, -1.0f, NAN};
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        CGameStatus *rules = seat_match(SEATS);
        rules->timeLimit = 1.0f;
        g_frameElapsedTime = frames[i];
        Test_Check(run_ticks(100) == 100 && rules->elapsed == 0,
                   "a frame of no forward time never expires the clock");
        DIGEST_ADD(digest, rules->timeLimit);
    }
    CGameStatus *rules = seat_match(0);
    rules->timeLimit = 1.0f;
    g_frameElapsedTime = 0.25f;
    Test_Check(run_ticks(100) == 100 && rules->timeLimit == 1.0f,
               "a match of no player holds its clock");
    rules = seat_match(SEATS);
    rules->timeLimit = 1.0f;
    g_gameSession.simFrozen = 1;
    Test_Check(run_ticks(100) == 100 && rules->timeLimit == 1.0f, "a paused match holds its clock");
    g_gameSession.simFrozen = 0;
    g_gameSettings.local = 0;
    Test_Check(run_ticks(100) == 100 && rules->timeLimit == 1.0f,
               "a match that is not local holds its clock");
    g_gameSettings.local = 1;
    g_frameElapsedTime = INFINITY;
    Test_Check(run_ticks(100) == 1 && rules->timeLimit == 0.0f,
               "an endless frame expires the clock at zero");
    DIGEST_ADD(digest, g_gameSettings);
}

/** The frag limit and elimination end a match, and the time stands first when both happen. */
static void check_wins(Digest *digest) {
    CGameStatus *rules = seat_match(SEATS);
    rules->mode = 5;
    Test_Roles(ROLES_NONE);
    Test_SeatTotal(6, 4, 0);
    Test_Check(run_ticks(3) == 3 && rules->elapsed == 0, "one point short of the limit plays on");
    Test_SeatTotal(6, 5, 0);
    Test_Check(run_ticks(3) == 1 && rules->elapsed == 1, "the frag limit ends the match");
    DIGEST_ADD(digest, g_gameSettings);

    rules = seat_match(SEATS);
    rules->mode = 5;
    Test_Roles(ROLES_NONE);
    Test_SeatTotal(0, 5, 0);
    g_gameSettings.laps = 1;
    rules->timeLimit = 0.25f;
    g_frameElapsedTime = 0.25f;
    Test_Check(run_ticks(3) == 1 && Frontend_GetMatchEndReason() == MATCH_END_TIME_UP,
               "the time is the reason when the limit and the time end it together");
    DIGEST_ADD(digest, g_gameSettings);

    for (int lives = 2; lives <= 3; lives++) {
        rules = seat_match(SEATS);
        rules->enabled = 1;
        rules->m_nTalsetLives = lives;
        for (int i = 1; i < SEATS; i++) {
            s_players[i].record->controlMode = 1;
            s_players[i].health = 0;
        }
        s_players[1].record->character = 14;
        Test_Check(run_ticks(3) == (lives < 3 ? 3 : 1) && rules->humanWon == (lives >= 3),
                   "the last boss falls on its third life");
        DIGEST_ADD(digest, g_gameSettings);
    }
    rules = seat_match(0);
    rules->enabled = 1;
    Test_Check(run_ticks(3) == 1 && rules->humanWon == 1,
               "an elimination match with no opponent is won at once");
    DIGEST_ADD(digest, g_gameSettings);
}

void Scenario_Lifecycle(Digest *digest) {
    check_start_and_wipe(digest);
    check_clock(digest);
    check_clock_stops(digest);
    check_wins(digest);
}

/** The Frag Tag countdown rotates a fixed number of steps to one player, for two players and for a
 * full match. */
void Scenario_FragTag(Digest *digest) {
    enum { ROUND_ROTATE = 3, ROUND_PLAY = 7, IT_HEALTH = 0xA00 };
    static const int counts[] = {2, SEATS};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        CGameStatus *rules = seat_match(counts[c]);
        Test_Roles(ROLES_FRAG_TAG);
        rules->mask = IT_HEALTH;
        rules->m_FragTagSelectionType = 3;
        int steps = 0;
        while (rules->m_FragTagMode != ROUND_PLAY && steps < 1000) {
            Poison_Stack();
            Player_UpdateFragTagSelection((s8 *)&s_pool);
            steps++;
        }
        int chosen = 0;
        for (int i = 0; i < counts[c]; i++) {
            const bool monkey = G_IsMonkey(s_players[i].record);
            chosen += monkey;
            DIGEST_ADD(digest, monkey);
            DIGEST_ADD(digest, s_players[i].health);
        }
        Test_Check(rules->m_FragTagMode == ROUND_PLAY && chosen == 1,
                   "the rotation lands on one player");
        DIGEST_ADD(digest, steps);
        DIGEST_ADD(digest, g_gameSettings);
    }
}

typedef struct Draw {
    s32 value;
    f32 x, y, scaleX, scaleY;
    u32 tint;
    s32 flags[3];
} Draw;

enum { DRAWS = 3 };
static Draw s_draws[DRAWS];
static int s_draw_count;

float Hud_TextAspectScale(void) {
    return s_square;
}
void Hud_AnchorBegin(int column, int row) {
    (void)column;
    (void)row;
}
void Hud_AnchorEnd(void) {}
void OnScreen_SetupTextRendering(void) {}
void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled,
                               s32 rightAlign, s32 minDigits, u32 rgba) {
    Test_Check(s_draw_count < DRAWS, "the clock draws two numbers and a colon");
    s_draws[s_draw_count++] =
        (Draw){value, x, y, size, scaleY, rgba, {scaled, rightAlign, minDigits}};
}
void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                      f32 scaleY) {
    (void)text;
    Test_Check(s_draw_count < DRAWS, "the clock draws two numbers and a colon");
    s_draws[s_draw_count++] = (Draw){-1, x, y, scaleX, scaleY, (u32)alpha, {centred, shadow, 0}};
}

/** The clock reads the same minutes and seconds on screens of odd shapes, with finite places. */
void Scenario_ClockViews(Digest *digest) {
    static const struct {
        float width, height;
    } screens[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static GameplayCamera camera;
    enum { GRID_WIDTH = 320, GRID_HEIGHT = 240 };

    seat_match(1);
    g_gameSettings.hudFade = 180;
    g_gameLoopFrameCount = 7;
    g_hudReferenceViewportWidth = GRID_WIDTH;
    g_hudReferenceViewportHeight = GRID_HEIGHT;
    memset(&camera, 0, sizeof camera);
    camera.viewWidth = GRID_WIDTH;
    camera.viewHeight = GRID_HEIGHT;
    g_gameSession.players->active.count = 1;
    for (size_t i = 0; i < sizeof screens / sizeof screens[0]; i++) {
        s_square = Hud_FitSquareWidth(screens[i].width / (float)GRID_WIDTH,
                                      screens[i].height / (float)GRID_HEIGHT);
        g_gameSettings.counters.timeLimit = 296.5f * UNITS_PER_SECOND;
        s_draw_count = 0;
        Poison_Stack();
        Playerai_DrawViewMatchCountdown(NULL, &camera);
        Test_Check(s_draw_count == DRAWS && s_draws[0].value == 4 && s_draws[1].value == 56,
                   "the clock reads 4:56");
        for (int draw = 0; draw < DRAWS; draw++) {
            Test_Check(isfinite(s_draws[draw].x) && isfinite(s_draws[draw].y) &&
                           s_draws[draw].scaleX > 0.0f,
                       "the clock stays on a finite place");
            DIGEST_ADD(digest, s_draws[draw]);
        }
    }
    static const float silent[] = {0.0f, -1.0f, -INFINITY};
    for (size_t i = 0; i < sizeof silent / sizeof silent[0]; i++) {
        g_gameSettings.counters.timeLimit = silent[i];
        s_draw_count = 0;
        Playerai_DrawViewMatchCountdown(NULL, &camera);
        Test_Check(s_draw_count == 0, "a match with no time left draws no clock");
        DIGEST_ADD(digest, s_draw_count);
    }
}
