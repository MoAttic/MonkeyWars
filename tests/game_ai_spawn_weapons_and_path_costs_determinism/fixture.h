/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small level and its computer players, laid out as the real game units read them. Every record
 * is first filled with a poison byte and then given only the fields a level load or a spawn gives
 * it. */
#ifndef AI_SPAWN_FIXTURE_H
#define AI_SPAWN_FIXTURE_H
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <string.h>

extern CNavData g_navigationGraph;
extern void Portal_InitSearchNode(void *searchNode, s32 nodeKey);
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);
extern void Nav_AddGoalNode(CNavData *graph, int id);
extern void Route_SearchPathByKey(void *graph, s32 key);
extern void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
extern s32 Nav_RebuildRequestedGoalRoute(void *controller);
extern s32 Nav_SelectPickupGoal(AiController *controller);
extern s32 Nav_SelectPlayerState(AiController *controller);
extern void Player_ResetPlayerWeapons(SharedPlayer *player);

enum {
    MAX_NODES = 36,
    MAX_LINKS = 96,
    MAX_BOTS = 8,
    ROUTE_LENGTH = 4,
    WEAPON_SLOTS = 22,
    AMMO_CAPACITY = 200
};
/* Link kinds of the route search. */
enum { ONE_WAY = 2, TWO_WAY = 1, TELEPORT = 9, CLOSED_A = 10, CLOSED_B = 11 };
/* Point flags, held in the high half of the attribute word. */
enum { POINT_ITEM = 1, POINT_PENALTY = 0x400 };
/* Item ids of the pickup tables. */
enum { HEALTH_SMALL = 1722, HEALTH_LARGE = 1723, ENERGY = 3012, BULLETS = 3014, EXPLOSIVE = 3016 };
/* Weapon ids of a character definition start here. */
enum { WEAPON_ID_BASE = 1219 };
/* Behaviour states and pickup goal classes the state chooser writes. */
enum { STATE_ROAM = 2, STATE_SEEK = 8 };
enum {
    GOAL_NONE = -1,
    GOAL_HEALTH = 1,
    GOAL_ANY_AMMO = 4,
    GOAL_BULLETS = 5,
    GOAL_ENERGY = 6,
    GOAL_EXPLOSIVE = 7
};

/* One character definition seen through every record type that reads it. */
typedef union {
    AiCharacterDefinition ai;
    ActorHealthDefinition health;
    struct Model model;
    WeaponSelectionDefinition selection;
    struct Character character;
} Definition;

typedef struct {
    struct {
        s32 stride, count;
        NavigationPoint records[MAX_NODES];
    } points;
    struct {
        s32 stride, count;
        NavigationPortal records[MAX_LINKS];
    } links;
    NavigationSearchNode nodes[MAX_NODES];
    LevelActor items[MAX_NODES];
    Definition definition;
    SharedPlayer players[MAX_BOTS];
    Shared_PlayerSettingsRecord records[MAX_BOTS];
    AiController bots[MAX_BOTS];
} Level;

/* Clears the game globals the AI reads, as a level load finds them, and pins the random stream. */
static inline void reset_globals(uint64_t seed) {
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.local = 1;
    Com_RngReseed(seed);
}

static inline void level_begin(Level *level, int poison) {
    memset(level, poison, sizeof *level);
    memset(&g_navigationGraph, poison, sizeof g_navigationGraph);
    level->points.stride = (s32)sizeof level->points.records[0];
    level->points.count = 0;
    level->links.stride = (s32)sizeof level->links.records[0];
    level->links.count = 0;
    g_navigationGraph.points = &level->points;
    g_navigationGraph.m_pusNavLinks = &level->links;
    g_navigationGraph.links = 0;
    g_navigationGraph.visionCount = 0;
    g_navigationGraph.result = -1;
    g_navigationGraph.nodes = 0;
    g_navigationGraph.m_nNavNodes = 0;
    g_navigationGraph.m_nNavLinks = 0;
    Route_ClearGoalList(&g_navigationGraph);

    memset(&level->definition, 0, sizeof level->definition);
    level->definition.health.health = 100;
    level->definition.ai.aggression = 47.0f;
    level->definition.ai.engagement = 50.0f;
    level->definition.ai.attackRange = 60.0f;
    level->definition.ai.characterSetting = 70.0f;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        level->definition.character.caps[i] = AMMO_CAPACITY;
}

/* Adds a node. An item id other than 0 puts an item there that is waiting to be picked up. */
static inline int add_node(Level *level, f32 x, f32 y, f32 z, u16 flags, u16 item) {
    const int key = level->points.count++;
    Test_Check(key < MAX_NODES, "the level holds its nodes");
    const u32 marked = (u32)flags | (item != 0 ? (u32)POINT_ITEM : 0U);
    level->points.records[key] = (NavigationPoint){{x, y, z}, (marked << 16U) | (u32)item};
    NavigationSearchNode *node = &level->nodes[key];
    Portal_InitSearchNode(node, key);
    LevelActor *actor = &level->items[key];
    actor->kind = 1;
    actor->type = item;
    actor->behavior.actionTimer = 1;
    node->object = item != 0 ? actor : 0;
    if (key > 0)
        level->nodes[key - 1].next = node;
    g_navigationGraph.nodes = level->nodes;
    g_navigationGraph.m_nNavNodes = level->points.count;
    return key;
}

static inline void add_link(Level *level, int first, int second, int kind) {
    Test_Check(level->links.count < MAX_LINKS, "the level holds its links");
    level->links.records[level->links.count++] =
        (NavigationPortal){(u16)first, (u16)second, (u8)kind};
    g_navigationGraph.m_nNavLinks = level->links.count;
}

/* Spawns a computer player of one difficulty tier at a node, armed by the game's own round reset.
 */
typedef struct {
    int tier;   /* difficulty */
    int node;   /* where the bot starts */
    int weapon; /* the weapon its character definition names */
} BotSpawn;

static inline AiController *spawn_bot(Level *level, int index, BotSpawn spawn) {
    const int tier = spawn.tier;
    const int node = spawn.node;
    const int weapon = spawn.weapon;
    SharedPlayer *player = &level->players[index];
    Shared_PlayerSettingsRecord *record = &level->records[index];
    AiController *bot = &level->bots[index];

    memset(record, 0, sizeof *record);
    record->team = (u8)tier;

    player->next = 0;
    player->actor.kind = 1;
    player->actor.type = 1120;
    player->actor.flags = 0x300000;
    player->actor.definition = &level->definition;
    player->actor.position0 = level->points.records[node].position;
    player->actor.motionState = 0;
    player->record = record;
    player->aiController = bot;
    player->computerControlled = 1;
    player->playerIndex = index;
    player->slot = 0;
    player->view = 0;
    player->health = 100 * 256;
    player->weapon.behavior.fireMode = 1;
    for (int i = 0; i < WEAPON_SLOTS; i++)
        player->slots[i].category = -1;
    level->definition.ai.loadout[1] = (u32)(WEAPON_ID_BASE + weapon);
    Player_ResetPlayerWeapons(player);

    bot->player = player;
    bot->current = node;
    bot->previous = node;
    bot->mode = node;
    bot->fallback = -1;
    for (int i = 0; i < ROUTE_LENGTH; i++)
        bot->queue[i] = -1;
    bot->routeGoal = -1;
    bot->candidateCount = 0;
    memset((void *)bot->candidates, 0, sizeof bot->candidates);
    bot->target = 0;
    bot->routeObject = 0;
    bot->routeState = GOAL_NONE;
    bot->node1BC = 0;
    bot->word1C0 = -1;
    bot->table = 0;
    bot->behaviour = 0;
    bot->state = 0;
    bot->handlerIndex = 0;
    bot->goal = node;
    bot->behaviorStateWordA = 0;
    bot->behaviorStateWordB = 0;
    bot->behaviorResetFlag = 0;
    return bot;
}

/* The ammunition class the primary fire of a weapon draws on, -1 for a weapon without one. */
static inline int weapon_class(int weapon) {
    const s16 *record = g_weaponInfoByType[weapon]->classes.weaponClass;
    return record != 0 ? record[0] : -1;
}

/* The first ordinary weapon of an ammunition class, from the real weapon table. */
static inline int weapon_of_class(int ammoClass, int after) {
    for (int weapon = after + 1; weapon < 16; weapon++) {
        if (weapon != 3 && weapon != 4 && weapon != 6 && weapon_class(weapon) == ammoClass)
            return weapon;
    }
    Test_Check(false, "the weapon table has a weapon of the class");
    return -1;
}

static inline bool route_is(const s32 *route, s32 a, s32 b, s32 c, s32 d) {
    return route[0] == a && route[1] == b && route[2] == c && route[3] == d;
}
#endif
