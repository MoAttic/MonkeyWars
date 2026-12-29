/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real damage unit scores kills, suicides and team kills in every mode, and the real win checks
 * read those scores at and past their limits. */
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
extern s32 Player_CheckScoreLimit(CPlayerPool *pool);
extern s32 Player_CheckTeamPointWin(CPlayerPool *pool);
extern s32 Player_CheckTotalScoreWin(CPlayerPool *pool);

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

typedef struct Rules {
    s32 teams, frag_tag, flag;
} Rules;

/** Seats a full match under a set of rules with every score at zero. */
static void seat(Rules rules) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(s_controllers, 0, sizeof s_controllers);
    memset(g_playerHitCounts, 0, SEATS * sizeof g_playerHitCounts[0]);
    memset(&s_pool, 0, sizeof s_pool);
    g_gameSettings.counters.teams = rules.teams;
    Test_Roles(rules.flag ? ROLES_CAPTURE_THE_FLAG : rules.frag_tag ? ROLES_FRAG_TAG : ROLES_NONE);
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
    static const Rules modes[] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 0, 1}};
    CGameStatus *counters = &g_gameSettings.counters;
    const Shared_PlayerSettingsRecord *records = g_gameSettings.playerSettings;

    for (size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
        const Rules rules = modes[m];
        seat(rules);
        kill(0, 1); /* another team */
        Test_Check(records[0].score == 1 && records[1].unknown02 == 1,
                   "a kill is a point and a death");
        Test_Check(counters->scores[0] == (rules.teams ? 1 : 0),
                   "a kill of an untagged player of another team scores");
        kill(2, 4); /* the same team */
        Test_Check(records[2].score == (rules.teams ? -1 : 1),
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

        seat(rules);
        g_gameSettings.playerSettings[0].score = INT16_MAX;
        kill(0, 1);
        Test_Check(records[0].score == INT16_MIN, "a player score wraps past its sixteen bits");
        g_gameSettings.playerSettings[0].score = INT16_MIN;
        kill(0, 0);
        Test_Check(records[0].score == INT16_MAX, "and wraps back under them");
        DIGEST_ADD(digest, g_gameSettings);
    }
}

/** The frag, team, point and tag limits at one short, at and past their values, with the humans'
 * side of a trial. */
void Scenario_Limits(Digest *digest) {
    static const s32 limits[] = {1, 100, INT16_MAX, INT_MAX};
    CGameStatus *counters = &g_gameSettings.counters;

    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; i++) {
        seat((Rules){1, 0, 0});
        counters->mode = limits[i];
        counters->scores[4] = limits[i] - 1;
        Test_Check(Player_CheckScoreLimit(&s_pool) == 0, "a team one short has not won");
        counters->scores[4] = limits[i];
        Test_Check(Player_CheckScoreLimit(&s_pool) == 1, "a team at the limit has won");
        counters->otherLimit = limits[i];
        Test_Check(Player_CheckTeamPointWin(&s_pool) == 0, "kill points capture no flag");
        counters->counts[4] = limits[i];
        Test_Check(Player_CheckTeamPointWin(&s_pool) == 1, "a team with the captures of the limit has won");
        counters->scores[4] = counters->counts[4] = INT_MIN;
        Test_Check(Player_CheckScoreLimit(&s_pool) == 0 && Player_CheckTeamPointWin(&s_pool) == 0,
                   "the lowest score wins nothing");
        DIGEST_ADD(digest, g_gameSettings);
    }
    for (int mode = 1; mode <= 2; mode++) {
        for (int team = 0; team < TEAMS; team++) {
            seat((Rules){1, 0, 0});
            g_gameSettings.controllerMode = (u8)mode;
            counters->mode = counters->otherLimit = 3;
            counters->scores[team] = counters->counts[team] = 3;
            const s32 frags = Player_CheckScoreLimit(&s_pool);
            Test_Check(frags == (team == 0 || mode == 2) && counters->humanWon == (team == 0),
                       "a computer team ends a trial only past one player");
            const s32 points = Player_CheckTeamPointWin(&s_pool);
            Test_Check(points == (team == 0) && counters->humanWon == (team == 0),
                       "a computer team takes no flag limit of a trial");
            DIGEST_ADD(digest, g_gameSettings);
        }
    }
    seat((Rules){0, 0, 0});
    counters->mode = INT16_MAX;
    Test_Check(Player_CheckScoreLimit(&s_pool) == 0, "no player is at the frag limit");
    g_gameSettings.playerSettings[SEATS - 1].score = INT16_MAX;
    Test_Check(Player_CheckScoreLimit(&s_pool) == 1, "the last seat reaches the highest score");
    counters->mode = INT_MAX;
    Test_Check(Player_CheckScoreLimit(&s_pool) == 0,
               "a limit past a player score is never reached");
    g_gameSettings.controllerMode = 1;
    counters->mode = 1;
    s_players[SEATS - 1].computerControlled = 1;
    Test_Check(Player_CheckScoreLimit(&s_pool) == 0 && counters->humanWon == 0,
               "a bot alone does not end a trial");
    g_gameSettings.controllerMode = 0;

    Test_Check(Player_CheckTotalScoreWin(&s_pool) == 0, "no tag limit, no tag win");
    counters->m_FragTagLimit = 6;
    g_gameSettings.playerSettings[2].deathsSpecial[2] = UINT16_MAX;
    g_gameSettings.playerSettings[2].deathsSpecial[0] = 5;
    Test_Check(Player_CheckTotalScoreWin(&s_pool) == 0, "a player's own column does not count");
    g_gameSettings.playerSettings[2].deathsSpecial[7] = 1;
    Test_Check(Player_CheckTotalScoreWin(&s_pool) == 1, "six tags over the opponents win");
    DIGEST_ADD(digest, g_gameSettings);
}
