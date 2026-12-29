/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real damage unit scores kills, suicides and team kills in every mode, and the real match judges
 * those scores at and past their limits. */
#include <limits.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "match_roles.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "TYPES.H"
#include "determinism.h"
#include "motech/engine.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);

enum { SEATS = 8, TEAMS = 5, PLAYER_ACTOR = 0x300000 };

static SharedPlayer s_players[SEATS];
static AiController s_controllers[SEATS];
static NavigationSearchNode s_node;
static CPlayerPool s_pool;

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return NULL;
}
void Playerai_ApplyStun(struct SharedPlayer *player, f32 amount) {
    (void)player;
    (void)amount;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return 0;
}
void Playerai_CreditDamageSource(void *player, void *packet) {
    (void)player;
    (void)packet;
}
/** Every hit of the test kills. */
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    (void)attacker;
    (void)amount;
    (void)damageFlags;
    (void)kind;
    ((SharedPlayer *)player)->health = 0;
}
int Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
}
s32 Graphu64_NextEventRandom(void) {
    return 0;
}
void *Portal_FindSearchNode(void *graph, s32 current) {
    (void)graph;
    (void)current;
    return &s_node;
}
void Particle_RetireOwnedActors(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Particle_ReleaseOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Gsky_PostScaledScreenMessage(void *owner, void *view, char *text, f32 size) {
    (void)owner;
    (void)view;
    (void)text;
    (void)size;
}

/* The win checks read one option, which no engine registered here: the Frag Tag bug is off. */
MoTechEngine *Sys_Engine(void) {
    return NULL;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return NULL;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
    return 0;
}

/** Tells whether the teams of a match type score. */
static bool in_teams(int kind) {
    return kind == ROLES_TEAM || kind == ROLES_CAPTURE_THE_FLAG;
}

/** Seats a full match of a type, with every score at zero and one number for every limit. */
static void seat(int kind, s32 limit) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(s_controllers, 0, sizeof s_controllers);
    memset(g_playerHitCounts, 0, SEATS * sizeof g_playerHitCounts[0]);
    memset(&s_pool, 0, sizeof s_pool);
    g_gameSettings.counters.teams = in_teams(kind);
    g_gameSettings.counters.mode = g_gameSettings.counters.m_FragTagLimit = g_gameSettings.counters.otherLimit = limit;
    Test_Roles(kind);
    for (int i = 0; i < SEATS; i++) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].record->enabled = 1;
        s_players[i].record->rank = (u8)(i % 2);
        s_players[i].aiController = &s_controllers[i];
        s_players[i].playerIndex = i;
        s_players[i].actor.behavior.animation = &s_players[i];
        s_players[i].actor.kind = 1;
        s_players[i].actor.flags = PLAYER_ACTOR;
        s_players[i].next = i + 1 < SEATS ? &s_players[i + 1] : NULL;
    }
    s_pool.m_Players = s_players;
    s_pool.m_ActiveList.head = &s_players[0];
    s_pool.m_ActiveList.tail = &s_players[SEATS - 1];
    s_pool.m_ActiveList.count = SEATS;
    s_pool.count = SEATS;
    /* The damage unit numbers the killer and the victim by their place in the session's pool. */
    g_gameSession.menu[0].m_Players = s_players;
}

/** One lethal hit. A victim that is the killer hits itself. */
static void kill(int killer, int victim) {
    s_players[victim].health = 1;
    struct Shared_ReactionInteraction packet = {.sourceObject = &s_players[killer].actor,
                                                .damage = 1};
    Poison_Stack();
    Playerai_ApplyDamagePacket(&s_players[victim].actor, NULL, (struct CDamageInfo_t *)&packet);
}

/** The same volley of kills, suicides and team kills in every mode. */
void Scenario_Scoring(Digest *digest) {
    static const int kinds[] = {ROLES_NONE, ROLES_TEAM, ROLES_FRAG_TAG, ROLES_CAPTURE_THE_FLAG};
    CGameStatus *counters = &g_gameSettings.counters;
    const Shared_PlayerSettingsRecord *records = g_gameSettings.playerSettings;

    for (size_t m = 0; m < sizeof kinds / sizeof kinds[0]; m++) {
        const bool teams = in_teams(kinds[m]);
        seat(kinds[m], 0);
        kill(0, 1); /* another team */
        Test_Check(records[0].score == 1 && records[1].unknown02 == 1,
                   "a kill is a point and a death");
        Test_Check(counters->scores[0] == (teams ? 1 : 0),
                   "a kill of an untagged player of another team scores");
        kill(2, 4); /* the same team */
        Test_Check(records[2].score == (teams ? -1 : 1),
                   "a team kill costs a point where there are teams");
        kill(3, 3);
        Test_Check(records[3].score == -1 && records[3].total == 1,
                   "a suicide costs a point and counts apart");
        for (int i = 0; i < SEATS; i++) {
            kill(i, (i + 1) % SEATS);
            kill((i + 3) % SEATS, i);
        }
        DIGEST_ADD(digest, g_gameSettings);
        DIGEST_ADD(digest, g_playerHitCounts[0]);
    }
}

/** Every limit at one short, at and past its value, then who may end a trial. */
void Scenario_Limits(Digest *digest) {
    static const s32 limits[] = {1, 100, INT16_MAX, INT_MAX};
    enum { WINNER = SEATS - 1, WINNING_TEAM = WINNER % 2 };
    const CGameStatus *counters = &g_gameSettings.counters;
    const MoTechGameResult *result = &g_cartridge_host.match.result;

    for (int kind = ROLES_CAPTURE_THE_FLAG; kind <= ROLES_TEAM; kind++) {
        for (size_t i = 0; i < sizeof limits / sizeof limits[0]; i++) {
            Poison_Stack();
            seat(kind, limits[i]);
            Test_SeatTotal(WINNER, limits[i] - 1, limits[i] - 1);
            Test_TeamTotal(WINNING_TEAM, limits[i] - 1, limits[i] - 1);
            Test_Check(!G_MatchReached(0), "a side one short has not won");
            Test_SeatTotal(WINNER, limits[i], limits[i]);
            Test_TeamTotal(WINNING_TEAM, limits[i], limits[i]);
            Test_Check(G_MatchReached(0) && G_MatchReached(0), "a side at the limit has won, and stays the winner");
            Test_Check(in_teams(kind) ? result->team == WINNING_TEAM : result->seat == WINNER, "the match names it");
            Test_Check(counters->humanWon == 0, "outside a trial nobody asks for people");
            seat(kind, limits[i]);
            Test_SeatTotal(WINNER, INT_MIN, INT_MIN);
            Test_TeamTotal(WINNING_TEAM, INT_MIN, INT_MIN);
            Test_Check(!G_MatchReached(0), "the lowest score wins nothing");
            DIGEST_ADD(digest, g_gameSettings);
        }
        seat(kind, 0);
        Test_SeatTotal(WINNER, INT_MAX, INT_MAX);
        Test_TeamTotal(WINNING_TEAM, INT_MAX, INT_MAX);
        Test_Check(!G_MatchReached(0), "a limit of zero is none");
    }
    for (int mode = 1; mode <= 3; mode++) {
        for (int kind = ROLES_CAPTURE_THE_FLAG; kind <= ROLES_TEAM; kind++) {
            for (int side = 0; side < 2; side++) {
                seat(kind, 3);
                g_gameSettings.controllerMode = (u8)mode;
                Test_SeatTotal(side, 3, 3);
                Test_TeamTotal(side, 3, 3);
                /* The first seat is a person, and names the team of the people. */
                const bool ends = side == 0 || (mode != 1 && kind != ROLES_CAPTURE_THE_FLAG);
                Test_Check(G_MatchReached(1) == ends, "opponents end no trial of one player, and none by its flags");
                Test_Check(counters->humanWon == (side == 0), "a trial knows whether the people won");
                DIGEST_ADD(digest, g_gameSettings);
            }
        }
    }
}
