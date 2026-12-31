/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Whole matches of the four match types of the cartridge, from the real stage start to the end, with fixed seeds. The
 * real damage unit scores the falls, the real base takes the captures and the real round units end the match. The table holds
 * the tick each match ends on, its reason, its winner and every score. A change of any of them is a change of the game.
 */
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/MATCH_ROLES.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "TYPES.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *behavior, struct CDamageInfo_t *damageInfo);
extern void Playerai_UpdateRoundLimits(CPlayerPool *pool);
extern void Player_UpdateFragTagSelection(CPlayerPool *pool);
extern void Player_ReleaseWaitingPlayer(CPlayerPool *pool);
extern void Action_UpdateBreakableProximity(LevelActor *self, struct Dest *hit);
extern f32 g_frameElapsedTime;

enum { KIND_FLAGS, KIND_FRAG_TAG, KIND_BLOOD_LUST, KIND_TEAM, KINDS };
enum { SEATS = 8, TEAMS = 2, PLAYER_ACTOR = 0x300000, FIRST_BASE = 1619, NO_WINNER = -1 };
/** A match of one minute. Each kind has its own limit, and in the second half of the table none, so the time ends it. */
enum { MINUTES = 1, FRAGS = 12, TAGS = 3, FLAGS = 3, FRAMES_MAX = 984 * 61 };

/** How a match ended. The winner is a seat, or a team in a team match, and NO_WINNER for a tie. */
typedef struct Pin {
    int kind, rate, limited;
    uint32_t seed;
    int ticks, by_time, winner;
    int score[SEATS], goal[SEATS]; /* the frags, and the tags or captures of each seat */
    int team_score[TEAMS], team_goal[TEAMS];
} Pin;

static SharedPlayer s_players[SEATS];
static AiController s_brains[SEATS];
static NavigationSearchNode s_node;
static ActorHealthDefinition s_body = {.health = 100};
static CPlayerPool *const s_pool = &g_gameSession.menu[0];
static uint32_t s_game_draw, s_script_draw;

/** Steps one of the two number rows. */
static int next_draw(uint32_t *row) {
    *row = *row * 1103515245u + 12345u;
    return (int)(*row / 0x10000u % 0x8000u);
}

/* ---- the game around the rules ---- */

int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    return MOTECH_OK;
}
void G_FrontendRequestClose(void) {
}
void Frontend_RequestScreenMode(s32 value) {
    (void)value;
}
int G_MusicArena(uint32_t track) {
    (void)track;
    return MOTECH_OK;
}
void G_MusicPlay(uint32_t track) {
    (void)track;
}
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) {
    (void)level;
    (void)draw;
    return 0;
}
void PackArms_Reset(void) {
}
s32 Random_GetStageTransitionResource(void) {
    return 0;
}
void Match_StartMatchTransition(GameSession *session, s32 key) {
    (void)session;
    (void)key;
}
s32 Graphu64_NextRandom(void) {
    return next_draw(&s_game_draw);
}
s32 Graphu64_NextEventRandom(void) {
    return 0;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    return state;
}
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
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
/** Every hit kills, and the death takes the flag from a carrier before the damage unit counts the fall, as in the game. */
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    (void)attacker;
    (void)amount;
    (void)damageFlags;
    (void)kind;
    SharedPlayer *fallen = player;
    fallen->health = 0;
    if (G_HasFlag(fallen->record)) {
        G_RolesClear(fallen->record);
    }
}
int Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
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
uint32_t G_SoundFlat(uint32_t cue) {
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

/* ---- one match ---- */

/** Seats eight bots, dealt to two teams, over memory of one byte and starts the match through the stage start. */
static void start(const Pin *pin, unsigned char fill) {
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_gameSettings.counters.scores, fill, sizeof g_gameSettings.counters.scores);
    memset(g_gameSettings.counters.counts, fill, sizeof g_gameSettings.counters.counts);
    memset(s_players, 0, sizeof s_players);
    memset(s_brains, 0, sizeof s_brains);
    s_game_draw = pin->seed * 2654435761u + 1u;
    s_script_draw = pin->seed * 40503u + 7u;
    Com_RngReseed(pin->seed);
    g_gameSettings.local = 1;
    g_gameSettings.laps = MINUTES;
    g_gameSettings.players = pin->limited ? FRAGS : 0;
    g_gameSettings.trialScore = pin->limited ? TAGS : 0;
    g_gameSettings.trialOther = pin->limited ? FLAGS : 0;
    for (int i = 0; i < SEATS; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].locked = 1;
        g_gameSettings.playerSettings[i].rank = (u8)(i % TEAMS);
    }
    Random_SetSelectedStage(pin->kind, 0);
    Stage_StartConfiguredMatch();

    for (int i = 0; i < SEATS; i++) {
        SharedPlayer *player = &s_players[i];
        player->record = &g_gameSettings.playerSettings[i];
        player->playerIndex = i;
        player->controlKind = 1;
        player->computerControlled = 1;
        player->health = 1;
        player->aiController = &s_brains[i];
        player->actor.definition = &s_body;
        player->actor.behavior.animation = player;
        player->actor.kind = 1;
        player->actor.flags = PLAYER_ACTOR;
        player->next = i + 1 < SEATS ? &s_players[i + 1] : NULL;
    }
    s_pool->m_Players = s_players;
    s_pool->m_ActiveList.head = &s_players[0];
    s_pool->m_ActiveList.tail = &s_players[SEATS - 1];
    s_pool->m_ActiveList.count = SEATS;
    s_pool->count = SEATS;
    g_gameSettings.counters.m_FragTagSelectionType = 3; /* the start of a round draws the monkey */
    g_gameSettings.counters.m_CTFMode = 3;
}

/** The stage start gives a view to a bot on the team of the person, once the teams stand. */
static void ally_views(void) {
    const Pin team = {.kind = KIND_TEAM}, alone = {.kind = KIND_BLOOD_LUST};
    enum { PERSON = 0, ALLY = SEATS - TEAMS };
    start(&team, 0);
    for (int i = 0; i < SEATS; i++) {
        Test_Check(g_gameSettings.playerSettings[i].watched == 0, "a team match of bots alone has no ally bot");
    }
    for (int split = 0; split < 2; split++) {
        Test_Check(motech_cvar_set(motech_engine_cvars(Sys_Engine()), "g_allyBotSplit", split ? "1" : "0") == MOTECH_OK,
                   "the option sets");
        g_gameSettings.playerSettings[PERSON].locked = 0;
        Random_SetSelectedStage(team.kind, 0);
        Stage_StartConfiguredMatch();
        for (int i = 0; i < SEATS; i++) {
            Test_Check(g_gameSettings.playerSettings[i].watched == (split && i == ALLY),
                       "a team match shows the first team mate of the person, as the option says");
        }
    }
    start(&alone, 0);
    g_gameSettings.playerSettings[PERSON].locked = 0;
    Stage_StartConfiguredMatch();
    for (int i = 0; i < SEATS; i++) {
        Test_Check(g_gameSettings.playerSettings[i].watched == 0, "a match without teams has no ally bot");
    }
}

/** One lethal hit through the damage unit. The victim is then ready to fall again. */
static void kill(int killer, int victim) {
    s_players[victim].health = 1;
    s_players[victim].record->counted = 0;
    struct Shared_ReactionInteraction packet = {.sourceObject = &s_players[killer].actor, .damage = 1};
    Playerai_ApplyDamagePacket(&s_players[victim].actor, NULL, (struct CDamageInfo_t *)&packet);
    s_players[victim].health = 1;
}

/** Finds who carries the flag, or -1. */
static int carrier(void) {
    for (int i = 0; i < SEATS; i++) {
        if (G_HasFlag(s_players[i].record)) {
            return i;
        }
    }
    return -1;
}

/** The carrier of the flag reaches a base. */
static void capture(void) {
    static ActorDefinitionHeader definition;
    LevelActor base = {.definition = &definition, .type = FIRST_BASE};
    struct Dest hit = {.requestedState = 1};
    Action_UpdateBreakableProximity(&base, &hit);
}

/** What the script does on one of its turns: falls, some by the own hand and some of two players at once, and the flag. */
static void play_turn(int kind) {
    const int falls = next_draw(&s_script_draw) % 4 == 0 ? 2 : 1;
    for (int i = 0; i < falls; i++) {
        const int killer = next_draw(&s_script_draw) % SEATS;
        int victim = next_draw(&s_script_draw) % 8 == 0 ? killer : next_draw(&s_script_draw) % SEATS;
        if (kind == KIND_TEAM && victim % TEAMS == killer % TEAMS && next_draw(&s_script_draw) % 4 != 0) {
            victim = (victim + 1) % SEATS; /* most falls of a team match are of the other team, so a team gets ahead */
        }
        kill(killer, victim);
    }
    if (kind != KIND_FLAGS) {
        return;
    }
    if (carrier() < 0) {
        (void)G_FlagClaim(s_players[next_draw(&s_script_draw) % SEATS].record);
    } else if (next_draw(&s_script_draw) % 3 != 0) {
        capture();
    }
}

/** Gives the place of the one highest number, or NO_WINNER when two share it. */
static int highest(const int *numbers, int count) {
    int best = 0;
    bool tied = false;
    for (int i = 1; i < count; i++) {
        tied = numbers[i] == numbers[best] || (tied && numbers[i] < numbers[best]);
        best = numbers[i] > numbers[best] ? i : best;
    }
    return tied ? NO_WINNER : best;
}

/** Reads the winner by what the kind is played for. */
static int winner_of(const Pin *pin) {
    switch (pin->kind) {
    case KIND_FLAGS:
        return highest(pin->team_goal, TEAMS);
    case KIND_FRAG_TAG:
        return highest(pin->goal, SEATS);
    case KIND_TEAM:
        return highest(pin->team_score, TEAMS);
    default:
        return highest(pin->score, SEATS);
    }
}

/** Plays a match to its end. */
static Pin play(const Pin *setup, unsigned char fill) {
    enum { TURNS_PER_SECOND = 2 };
    const CGameStatus *rules = &g_gameSettings.counters;
    Pin seen = {.kind = setup->kind, .rate = setup->rate, .limited = setup->limited, .seed = setup->seed};

    start(setup, fill);
    g_frameElapsedTime = 15.0f / (float)setup->rate;
    while (rules->elapsed == 0) {
        Test_Check(seen.ticks < FRAMES_MAX, "a match of one minute ends");
        if (seen.ticks % (setup->rate / TURNS_PER_SECOND) == 0) {
            play_turn(setup->kind);
        }
        Playerai_UpdateRoundLimits(s_pool);
        Player_UpdateFragTagSelection(s_pool);
        Player_ReleaseWaitingPlayer(s_pool);
        seen.ticks++;
    }
    seen.by_time = rules->timeLimit == 0.0f;
    for (int i = 0; i < SEATS; i++) {
        const Shared_PlayerSettingsRecord *record = s_players[i].record;
        seen.score[i] = record->score;
        seen.goal[i] = setup->kind == KIND_FLAGS ? record->resultAlternate : record->resultScore;
    }
    for (int i = 0; i < TEAMS; i++) {
        seen.team_score[i] = rules->scores[i];
        seen.team_goal[i] = rules->counts[i];
    }
    seen.winner = winner_of(&seen);
    return seen;
}

/** Writes the row of the table for what a match did. */
static void print_row(const Pin *row) {
    (void)printf("    {%d, %d, %d, %u, %d, %d, %d, {", row->kind, row->rate, row->limited, row->seed, row->ticks, row->by_time,
                 row->winner);
    for (int i = 0; i < SEATS; i++) {
        (void)printf("%s%d", i > 0 ? ", " : "", row->score[i]);
    }
    (void)printf("}, {");
    for (int i = 0; i < SEATS; i++) {
        (void)printf("%s%d", i > 0 ? ", " : "", row->goal[i]);
    }
    (void)printf("}, {%d, %d}, {%d, %d}},\n", row->team_score[0], row->team_score[1], row->team_goal[0], row->team_goal[1]);
}

/** Kind, rate, limited, seed, then the last tick, whether the time ended it, the winner, the frags and goals of each seat and
 * the frags and captures of each team. */
static const Pin k_pins[] = {
    {0, 60, 1, 1, 331, 0, 1, {-2, 1, -1, 0, 0, -1, -1, 0}, {0, 0, 0, 0, 0, 1, 1, 2}, {-1, 3}, {1, 3}},
    {0, 60, 1, 7, 331, 0, 1, {-4, 1, -1, -1, 0, 1, -1, -2}, {0, 0, 0, 0, 0, 2, 1, 1}, {1, 1}, {1, 3}},
    {0, 144, 1, 1, 793, 0, 1, {-2, 1, -1, 0, 0, -1, -1, 0}, {0, 0, 0, 0, 0, 1, 1, 2}, {-1, 3}, {1, 3}},
    {0, 144, 1, 7, 793, 0, 1, {-4, 1, -1, -1, 0, 1, -1, -2}, {0, 0, 0, 0, 0, 2, 1, 1}, {1, 1}, {1, 3}},
    {0, 60, 0, 1, 3600, 1, 1, {-3, 2, -4, -1, 1, -7, 9, 6}, {3, 3, 5, 4, 4, 8, 8, 9}, {22, 19}, {20, 24}},
    {0, 60, 0, 7, 3600, 1, 1, {-6, -4, 3, 0, -2, 1, -6, 0}, {7, 6, 5, 5, 1, 6, 7, 9}, {11, 12}, {20, 26}},
    {0, 144, 0, 1, 8640, 1, 1, {-3, 2, -4, -1, 1, -7, 9, 6}, {3, 3, 5, 4, 4, 8, 8, 9}, {22, 19}, {20, 24}},
    {0, 144, 0, 7, 8640, 1, 1, {-6, -4, 3, 0, -2, 1, -6, 0}, {7, 6, 5, 5, 1, 6, 7, 9}, {11, 12}, {20, 26}},
    {1, 60, 1, 1, 2251, 0, 1, {3, 9, 5, 10, 7, 5, 9, 7}, {0, 3, 0, 2, 2, 0, 2, 0}, {0, 0}, {0, 0}},
    {1, 60, 1, 7, 1981, 0, 6, {2, 4, 15, 6, 9, 2, 8, 3}, {0, 0, 1, 2, 1, 0, 3, 2}, {0, 0}, {0, 0}},
    {1, 144, 1, 1, 5401, 0, 1, {3, 9, 5, 10, 7, 5, 9, 7}, {0, 3, 0, 2, 2, 0, 2, 0}, {0, 0}, {0, 0}},
    {1, 144, 1, 7, 4753, 0, 6, {2, 4, 15, 6, 9, 2, 8, 3}, {0, 0, 1, 2, 1, 0, 3, 2}, {0, 0}, {0, 0}},
    {1, 60, 0, 1, 3600, 1, 4, {6, 15, 6, 13, 10, 12, 13, 9}, {0, 3, 1, 3, 4, 0, 3, 0}, {0, 0}, {0, 0}},
    {1, 60, 0, 7, 3600, 1, -1, {11, 7, 19, 12, 13, 5, 15, 2}, {2, 0, 1, 2, 1, 1, 5, 5}, {0, 0}, {0, 0}},
    {1, 144, 0, 1, 8640, 1, 4, {6, 15, 6, 13, 10, 12, 13, 9}, {0, 3, 1, 3, 4, 0, 3, 0}, {0, 0}, {0, 0}},
    {1, 144, 0, 7, 8640, 1, -1, {11, 7, 19, 12, 13, 5, 15, 2}, {2, 0, 1, 2, 1, 1, 5, 5}, {0, 0}, {0, 0}},
    {2, 60, 1, 1, 2791, 0, 1, {4, 12, 6, 11, 10, 7, 10, 9}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 60, 1, 7, 1591, 0, 2, {3, 4, 12, 5, 7, 1, 6, 1}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 144, 1, 1, 6697, 0, 1, {4, 12, 6, 11, 10, 7, 10, 9}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 144, 1, 7, 3817, 0, 2, {3, 4, 12, 5, 7, 1, 6, 1}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 60, 0, 1, 3600, 1, 1, {6, 15, 6, 13, 10, 12, 13, 9}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 60, 0, 7, 3600, 1, 2, {11, 7, 19, 12, 13, 5, 15, 2}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 144, 0, 1, 8640, 1, 1, {6, 15, 6, 13, 10, 12, 13, 9}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {2, 144, 0, 7, 8640, 1, 2, {11, 7, 19, 12, 13, 5, 15, 2}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0}, {0, 0}},
    {3, 60, 1, 1, 811, 0, 0, {5, 5, 5, 0, -2, 1, 4, 5}, {0, 0, 0, 0, 0, 0, 0, 0}, {12, 11}, {0, 0}},
    {3, 60, 1, 7, 571, 0, 1, {2, 3, 4, 4, 4, 3, 1, 2}, {0, 0, 0, 0, 0, 0, 0, 0}, {11, 12}, {0, 0}},
    {3, 144, 1, 1, 1945, 0, 0, {5, 5, 5, 0, -2, 1, 4, 5}, {0, 0, 0, 0, 0, 0, 0, 0}, {12, 11}, {0, 0}},
    {3, 144, 1, 7, 1369, 0, 1, {2, 3, 4, 4, 4, 3, 1, 2}, {0, 0, 0, 0, 0, 0, 0, 0}, {11, 12}, {0, 0}},
    {3, 60, 0, 1, 3600, 1, 1, {13, 18, 15, 20, 4, 12, 17, 13}, {0, 0, 0, 0, 0, 0, 0, 0}, {49, 63}, {0, 0}},
    {3, 60, 0, 7, 3600, 1, 1, {8, 12, 17, 17, 16, 25, 12, 15}, {0, 0, 0, 0, 0, 0, 0, 0}, {53, 69}, {0, 0}},
    {3, 144, 0, 1, 8640, 1, 1, {13, 18, 15, 20, 4, 12, 17, 13}, {0, 0, 0, 0, 0, 0, 0, 0}, {49, 63}, {0, 0}},
    {3, 144, 0, 7, 8640, 1, 1, {8, 12, 17, 17, 16, 25, 12, 15}, {0, 0, 0, 0, 0, 0, 0, 0}, {53, 69}, {0, 0}},
};

int main(void) {
    static const int rates[] = {60, 144};
    static const uint32_t seeds[] = {1, 7};
    enum { ROWS = KINDS * 2 * 2 * 2 };
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    ally_views();
    bool same = sizeof k_pins / sizeof k_pins[0] == ROWS;
    for (int row = 0; row < ROWS; row++) {
        const Pin setup = {.kind = row / 8, .rate = rates[row / 2 % 2], .limited = row / 4 % 2 == 0, .seed = seeds[row % 2]};
        const Pin first = play(&setup, 0xA5);
        const Pin again = play(&setup, 0x5A);
        Test_Check(memcmp(&first, &again, sizeof first) == 0, "what lies in memory before a match does not reach it");
        print_row(&first);
        Test_Check(first.by_time == !setup.limited, "a match with a limit ends at its goal, and one without by time");
        same = same && memcmp(&first, &k_pins[row], sizeof first) == 0;
    }
    Test_Check(same, "every match ends on its pinned tick with its pinned winner and scores");
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
