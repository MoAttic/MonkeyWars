/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player_InitializePlayerPool: one to eight humans and full bot rosters, the single player match,
 * and that a second round starts like the first. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "ITEMMENU/ITEMMENU.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "PORT/GAME_FAIL.H"
#include "SYSTEM/LIST.H"
#include "trace.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>

void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 forceActive);

enum { CALL_INPUT = 1, CALL_RESET, CALL_STATE, CALL_MOVEMENT, CALL_ITEMS, CALL_RELEASE };
enum { SEATS = COM_SEAT_MAX, HUMANS = IN_PLAYERS, DROP_ROWS = 16 };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct ControllerProfile g_controllerProfiles[IN_PLAYERS];
char g_botControllerProfile[64];
struct ActionState g_playerActionStateHandlers[1];

static CPlayerPool g_pool;
static AiController *g_brains;
static jmp_buf g_fatal;
static int g_fatalArmed;

static long Seat(const void *player) {
    return (long)((const SharedPlayer *)player - (const SharedPlayer *)g_pool.m_Players);
}

_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    Test_Check(g_fatalArmed, "no unexpected fatal error");
    longjmp(g_fatal, 1);
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
void Cache_DrainAndCompactResources(s32 heap) {
    (void)heap;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    Trace(CALL_RELEASE, 1, 0, 0);
    free(resource);
    free(g_brains);
    g_brains = 0;
}
/* The real allocation hands out cleared players, each with its own cleared controller. */
void Player_AllocPlayerList(CPlayerPool *pool, s32 count) {
    SharedPlayer *players = calloc((size_t)count, sizeof *players);
    g_brains = calloc((size_t)count, sizeof *g_brains);
    Test_Check(players && g_brains, "the players fit in memory");
    pool->m_pmePlayers = players;
    pool->m_Players = players;
    pool->count = count;
    for (int i = 0; i < count; ++i) {
        players[i].aiController = &g_brains[i];
    }
}
void ContPad_InitControllerInput(void *input, void *profile) {
    long source = -1;
    for (int i = 0; i < IN_PLAYERS; ++i) {
        if (profile == &g_controllerProfiles[i]) {
            source = i;
        }
    }
    Test_Check(source >= 0 || profile == (void *)g_botControllerProfile, "a known profile");
    (void)input;
    Trace(CALL_INPUT, source, 0, 0);
}
void Scaled_InitPlayerState(int *state, void *player) {
    Trace(CALL_STATE, Seat(player), (void *)state == (void *)&g_brains[Seat(player)], 0);
}
void Playerai_InitializeMovementAndAim(void *player) {
    Trace(CALL_MOVEMENT, Seat(player), 0, 0);
}
void ItemMenu_ResetEntries(CItemMenu *menu) {
    (void)menu;
    Trace(CALL_ITEMS, 0, 0, 0);
}
void Player_ResetPlayerForRound(void *player, s32 character) {
    Trace(CALL_RESET, Seat(player), character, 0);
}

static CPlayerOptions *Options(int seat) {
    return (CPlayerOptions *)&g_gameSettings.playerSettings[seat];
}

/* Fills every setting the initialization reads: humans first, then bots. */
static void Settings(int poison, int humans, int local) {
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    g_gameSettings.local = (u8)local;
    for (int seat = -1; seat < SEATS; ++seat) {
        CPlayerOptions *options =
            seat < 0 ? (CPlayerOptions *)&g_gameSettings.defaults : Options(seat);
        options->talsetPosse = 0;
        options->active = 1;
        options->locked = seat >= humans;
        options->controller = (s8)(seat < 0 ? 0 : seat);
        options->characterSkin = (s8)(seat < 0 ? 0 : seat % 3);
        options->character = (s8)(seat < 0 ? 1 : seat + 1);
    }
}

static void Initialize(int count) {
    Trace_Reset();
    Player_InitializePlayerPool(&g_pool, count, 0);
}

static void Release(void) {
    Initialize(0);
    Test_Check(!g_pool.m_Players && !g_pool.m_pmePlayers && g_pool.count == 0,
               "an empty pool holds no players");
}

static void Fresh(int poison) {
    memset(&g_pool, poison, sizeof g_pool);
    g_pool.m_pmePlayers = 0;
    g_pool.m_Players = 0;
}

/* The arena behind the menus: a free seat, and one a bot holds, put nobody in play, and a person when they are forced to. */
static void ViewerTest(void) {
    for (int locked = 0; locked < 2; ++locked) {
        Fresh(0);
        Settings(0, locked ? 0 : HUMANS, 1);
        Options(0)->active = 0;
        Initialize(1);
        Test_Check(!g_pool.m_ActiveList.head && g_pool.count == 1, "a free seat puts nobody in play");
        Trace_Reset();
        Player_InitializePlayerPool(&g_pool, 1, 1);
        const SharedPlayer *viewer = g_pool.m_ActiveList.head;
        Test_Check(viewer && Seat(viewer) == 0 && !viewer->next && !g_pool.m_FreeList.head, "a forced seat puts one in play");
        Test_Check(viewer->computerControlled == 0, "who is a person, so the round gives a camera");
        Test_Check(Options(0)->active == 0 && Options(0)->locked == locked, "and the seat stays as it was");
        Release();
    }
}

static uint64_t PlayerDigest(void) {
    const uint64_t before = g_digest;
    g_digest = 14695981039346656037ULL;
    const SharedPlayer *players = g_pool.m_Players;
    for (int i = 0; i < g_pool.count; ++i) {
        const SharedPlayer *player = &players[i];
        const long values[] = {
            player->computerControlled,
            player->controlKind,
            player->playerIndex,
            (const char *)player->record - (const char *)&g_gameSettings,
            (long)player->firstHandle,
            (long)player->startupSoundNode,
            player->currentItem,
            player->pendingItem,
            player->actor.behavior.animation == player,
            player->actor.renderPass,
            player->roundResetWordB,
            player->projectileBase,
            player->projectileIndex,
            (long)player->fxFlags,
            player->scoreFrame,
            player->impactTwistPending,
            player->killHistoryIndex,
            player->killHistoryTail,
            player->lastCountRuleVictim != 0,
            player->lastSquadVictim != 0,
            player->character == g_playerActionStateHandlers,
            player->score,
            player->forceMarkerCounter,
        };
        for (size_t j = 0; j < sizeof values / sizeof values[0]; ++j) {
            Digest_Value(values[j]);
        }
        for (int j = 0; j < 8; ++j) {
            Digest_Value(player->killHistory[j] != 0);
            Digest_Value(player->killHistoryTimers[j]);
        }
    }
    for (const SharedPlayer *p = g_pool.m_ActiveList.head; p; p = p->next) {
        Digest_Value(Seat(p));
    }
    Digest_Value(-1);
    for (const SharedPlayer *p = g_pool.m_FreeList.head; p; p = p->next) {
        Digest_Value(Seat(p));
    }
    Digest_Value(g_gameSettings.counters.m_FragTagMode);
    Digest_Value(g_gameSettings.counters.m_CTFMode);
    const uint64_t result = g_digest;
    g_digest = before;
    Digest_Value((long)result);
    return result;
}

static void CheckMatch(int humans, int count) {
    const SharedPlayer *players = g_pool.m_Players;
    Test_Check(g_pool.count == count && g_pool.m_ActiveList.count == count &&
                   g_pool.m_FreeList.count == 0,
               "every seat plays");
    Test_Check(Trace_Count(CALL_RESET) == count && Trace_Count(CALL_MOVEMENT) == count &&
                   Trace_Count(CALL_ITEMS) == count,
               "each player is set up once");
    Test_Check(g_pool.m_ActiveList.head == &players[count - 1], "players join at the head");
    for (int i = 0; i < count; ++i) {
        const SharedPlayer *player = &players[i];
        const int bot = i >= humans;
        Test_Check(player->computerControlled == bot, "bots are computer controlled");
        Test_Check(player->playerIndex == i, "a seat keeps its number");
        Test_Check(player->record == &g_gameSettings.playerSettings[i], "a seat owns its record");
        Test_Check(player->projectileBase == i * 2 % DROP_ROWS && player->projectileBase + 1 < DROP_ROWS,
                   "both drop rows of a seat lie inside the sixteen, shared past the eighth seat");
        Test_Check(player->killHistoryIndex == -1 && player->score == 0 && player->fxFlags == 0,
                   "a player starts clean");
    }
    Test_Check(g_gameSettings.counters.m_FragTagMode == 1 && g_gameSettings.counters.m_CTFMode == 3,
               "the round modes restart");
    for (int i = 0, seen = 0; i < g_traceCount; ++i) {
        if (g_trace[i].id == CALL_INPUT) {
            Test_Check(g_trace[i].first == (seen < humans ? seen : -1),
                       "humans read their pad, bots the bot profile");
            ++seen;
        }
    }
}

/* What a played round leaves behind in the players. */
static void Dirty(void) {
    SharedPlayer *players = g_pool.m_Players;
    for (int i = 0; i < g_pool.count; ++i) {
        AiController *brain = players[i].aiController;
        SharedPlayer *previous = players[i].previousPlayer;
        SharedPlayer *next = players[i].next;
        memset(&players[i], 0xEE, sizeof players[i]);
        players[i].aiController = brain;
        players[i].previousPlayer = previous;
        players[i].next = next;
    }
    g_gameSettings.counters.m_FragTagMode = 6;
    g_gameSettings.counters.m_CTFMode = 1;
}

static void RunRosters(int poison) {
    for (int humans = 1; humans <= HUMANS; ++humans) {
        for (int count = humans; count <= SEATS; ++count) {
            Fresh(poison);
            Settings(poison, humans, 1);
            Initialize(count);
            CheckMatch(humans, count);
            const uint64_t first = PlayerDigest();
            Dirty();
            Initialize(count);
            Test_Check(Trace_Count(CALL_RELEASE) == 1, "the last round's players are released");
            CheckMatch(humans, count);
            Test_Check(PlayerDigest() == first, "a second round starts like the first");
            /* A smaller, then the same roster again. */
            Dirty();
            Initialize(1);
            CheckMatch(1, 1);
            Initialize(count);
            Test_Check(PlayerDigest() == first, "a smaller round leaves nothing behind");
            Release();
        }
    }
}

static void RunSeatsThatSitOut(int poison) {
    Fresh(poison);
    Settings(poison, 1, 1);
    Options(1)->active = 0;
    Options(2)->talsetPosse = 1;
    Initialize(4);
    Test_Check(g_pool.m_ActiveList.count == 2 && g_pool.m_FreeList.count == 2,
               "idle seats and the posse wait in the free list");
    Test_Check(Options(2)->active == 0 && Options(2)->talsetPosse == 1,
               "a posse member is switched off until revived");
    PlayerDigest();
    Release();
}

/* A match without the multiplayer flag has one player, taken from the default settings. */
static void RunSinglePlayer(int poison) {
    for (int controller = 0; controller < IN_PLAYERS + 2; ++controller) {
        Fresh(poison);
        Settings(poison, 1, 0);
        CPlayerOptions *defaults = (CPlayerOptions *)&g_gameSettings.defaults;
        defaults->controller = (s8)controller;
        Initialize(1);
        const SharedPlayer *player = g_pool.m_Players;
        Test_Check(g_pool.m_ActiveList.count == 1 && player->record == &g_gameSettings.defaults,
                   "the single player uses the default record");
        Test_Check(player->playerIndex == controller && player->projectileBase == controller * 2 % DROP_ROWS,
                   "the controller picks the seat");
        Test_Check(Trace_Last(CALL_INPUT)->first == (controller < IN_PLAYERS ? controller : -1),
                   "a controller past the last player gets the bot profile");
        PlayerDigest();
        Release();
    }
}

static void RunBounds(int poison) {
    static const int counts[] = {-1, SEATS + 1};
    for (int i = 0; i < 2; ++i) {
        Fresh(poison);
        Settings(poison, 1, 1);
        g_fatalArmed = 1;
        if (setjmp(g_fatal) == 0) {
            Initialize(counts[i]);
            Test_Check(0, "a pool outside the settings records is fatal");
        }
        g_fatalArmed = 0;
        Test_Check(!g_pool.m_Players, "nothing was allocated");
    }
}

static uint64_t Suite(int poison) {
    g_digest = 14695981039346656037ULL;
    RunRosters(poison);
    RunSeatsThatSitOut(poison);
    RunSinglePlayer(poison);
    RunBounds(poison);
    return g_digest;
}

int main(void) {
    ViewerTest();
    /* Initialization reads no clock, so one run from each poison serves every tick rate. */
    const uint64_t first = Suite(POISON_A);
    Test_Check(Suite(POISON_B) == first, "fresh runs from both poisons digest alike");
    puts("game_player_pool: ok");
    return 0;
}
