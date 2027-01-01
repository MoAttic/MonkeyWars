/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "bot_world.h"

#include "AI/ROUTE_RELATION_GRID.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "PORT/HUD_VIEW.H"

#include <string.h>

extern void Portal_InitSearchNode(void *searchNode, s32 nodeKey);
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);
extern void Nav_ResetPlayerState(s32 *state);

enum { DEFINITION_BYTES = 392, STACK_BYTES = 32768, WEAPON_ID_BASE = 1219 };

SharedPlayer bot_players[BOT_SEATS];
AiController bot_brains[BOT_SEATS];
Shared_PlayerSettingsRecord *const bot_records = g_gameSettings.playerSettings;
NavigationSearchNode bot_nodes[BOT_NODES];
struct BotPointTable bot_points;
struct BotLinkTable bot_links;
f32 bot_wall_x = BOT_NO_WALL;
int bot_places;
SharedPlayer *bot_placed;

static _Alignas(16) u8 definitions[BOT_SEATS][DEFINITION_BYTES];
static struct {
    s32 stride, reserved;
    u8 entries[BOT_NODES * BOT_NODES];
} relation;

/* The stubs of the level: a wall for the line of sight, a counter for the respawn and one patrol
 * route. */
s32 Bot_SweepPoint(void *actor, CVector3 from, CVector3 to, void *settings) {
    static LevelActor wall;
    (void)actor;
    (void)settings;
    if (bot_wall_x == BOT_NO_WALL || (from.x < bot_wall_x) == (to.x < bot_wall_x))
        return 0;
    g_currentActorInstance.actor = &wall;
    g_collisionCurrentActor = &g_currentActorInstance;
    return 1;
}

/* The arena has ground everywhere, so a measured wheel ray stays as long as the reset of the brain made it. */
void Bot_MeasureClearance(SharedPlayer *player, s32 wheel) {
    (void)player;
    (void)wheel;
}

void Bot_PlacePlayer(SharedPlayer *player) {
    ++bot_places;
    bot_placed = player;
}

static const int patrol_nodes[] = {3, 12, 15};

void *Bot_PatrolRoute(void *world, s32 route) {
    static struct {
        s16 mode, frames;
    } clip = {0, (s16)(sizeof patrol_nodes / sizeof *patrol_nodes)};
    (void)world;
    (void)route;
    return &clip;
}

void *Bot_PatrolPoint(void *world, s32 route, s32 position) {
    (void)world;
    (void)route;
    return &bot_points.records[patrol_nodes[position]].position;
}

__attribute__((noinline)) void Bot_PoisonStack(int fill) {
    volatile u8 bytes[STACK_BYTES];
    for (int i = 0; i < STACK_BYTES; ++i)
        bytes[i] = (u8)fill;
}

u8 *Bot_Definition(int seat) {
    return definitions[seat];
}

CVector3 Bot_NodePosition(int node) {
    const int column = node % BOT_SIDE;
    const int row = node / BOT_SIDE;
    return (CVector3){(f32)(BOT_SPACING * column), 0.0f, (f32)(BOT_SPACING * row)};
}

void Bot_SetPosition(int seat, f32 x, f32 z) {
    bot_players[seat].actor.position0 = (CVector3){x, 0.0f, z};
}

int Bot_SeatOf(const void *player) {
    for (int i = 0; i < BOT_SEATS; ++i)
        if (player == &bot_players[i])
            return i;
    return -1;
}

void Bot_GridLinks(int kind) {
    bot_links.stride = (s32)sizeof bot_links.records[0];
    bot_links.count = 0;
    for (int node = 0; node < BOT_NODES; ++node) {
        if (node % BOT_SIDE + 1 < BOT_SIDE)
            bot_links.records[bot_links.count++] =
                (NavigationPortal){(u16)node, (u16)(node + 1), (u8)kind};
        if (node + BOT_SIDE < BOT_NODES)
            bot_links.records[bot_links.count++] =
                (NavigationPortal){(u16)node, (u16)(node + BOT_SIDE), (u8)kind};
    }
    g_navigationGraph.m_nNavLinks = bot_links.count;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

static void build_graph(int fill) {
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(bot_nodes, fill, sizeof bot_nodes);
    memset(g_navigationGraph.m_nGoalList, fill, sizeof g_navigationGraph.m_nGoalList);
    bot_points.stride = (s32)sizeof bot_points.records[0];
    bot_points.count = BOT_NODES;
    for (int i = 0; i < BOT_NODES; ++i)
        bot_points.records[i] = (NavigationPoint){Bot_NodePosition(i), 0};
    relation.stride = 1;
    relation.reserved = 0;
    memset(relation.entries, 1, sizeof relation.entries);
    g_navigationGraph.points = &bot_points;
    g_navigationGraph.m_nNavNodes = BOT_NODES;
    g_navigationGraph.m_pusNavLinks = &bot_links;
    g_navigationGraph.links = &relation;
    g_navigationGraph.nodes = bot_nodes;
    for (int i = 0; i < BOT_NODES; ++i) {
        Portal_InitSearchNode(&bot_nodes[i], i);
        bot_nodes[i].previous = i ? &bot_nodes[i - 1] : 0;
        bot_nodes[i].next = i + 1 < BOT_NODES ? &bot_nodes[i + 1] : 0;
    }
    Bot_GridLinks(LINK_TWO_WAY);
}

/* The game clears players and brains when it allocates them (Player_AllocPlayerList) and
 * Nav_ResetPlayerState then sets a brain up. All brains are filled before the
 * first reset, because a reset looks at where the other bots head for. Only what the reset leaves to
 * the allocator is cleared here. */
static void build_brain(int seat) {
    AiController *brain = &bot_brains[seat];
    brain->player = &bot_players[seat];
    brain->goal = 0;
    brain->combat = 0;
    brain->word1C0 = brain->word1C4 = 0;
    memset(brain->stages, 0, sizeof brain->stages);
    memset(brain->stageDirections, 0, sizeof brain->stageDirections);
    memset(&brain->home, 0, sizeof brain->home);
    brain->distance = 0.0f;
    brain->trajectoryInitialized = brain->trajectoryMode = brain->trajectoryPending =
        brain->trajectoryComplete = 0;
    brain->targetPitch = brain->upperPitchBound = brain->lowerPitchBound = 0.0f;
    brain->pitchSearchStep = 0;
    brain->linkTraversalPhase = 0;
    Nav_ResetPlayerState((s32 *)brain);
}

static void build_player(int seat, int seats) {
    SharedPlayer *player = &bot_players[seat];
    u8 *definition = definitions[seat];
    s32 *slots = (s32 *)(definition + 0x4C);
    s32 *groups = (s32 *)(definition + 0x8C);

    memset(player, 0, sizeof *player);
    memset(definition, 0, DEFINITION_BYTES);
    /* The character's settings are percentages. */
    *(f32 *)(definition + 0x28) = 50.0f;  /* aggression */
    *(f32 *)(definition + 0x2C) = 100.0f; /* engagement */
    *(f32 *)(definition + 0x30) = 100.0f; /* attack range */
    *(f32 *)(definition + 0x34) = 100.0f; /* character setting */
    ((ActorHealthDefinition *)definition)->health = BOT_HEALTH;
    for (int i = 0; i < 4; ++i)
        slots[i] = WEAPON_ID_BASE + 6 + i;
    for (int i = 0; i < 3 * 8; ++i)
        groups[i] = i % 8 < 4;
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i)
        ((struct Character *)definition)->caps[i] = 100;

    player->actor.kind = 1;
    player->actor.flags = 0x300000;
    player->actor.behavior.animation = player;
    player->actor.definition = (void *)definition;
    player->computerControlled = 1;
    player->playerIndex = seat;
    player->record = &bot_records[seat];
    player->aiController = &bot_brains[seat];
    player->health = BOT_ALIVE;
    player->selectedWeapon = 5; /* aims straight, so the aim needs no projectile data of a level */
    player->weapon.behavior.fireMode = 1;
    for (int i = 0; i < 16; ++i)
        player->slots[i].kind = 1;
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i)
        player->ammo[i] = 100;
    player->next = seat + 1 < seats ? &bot_players[seat + 1] : 0;
    player->actor.position0 = Bot_NodePosition(seat * 5 % BOT_NODES);
}

void Bot_WorldInit(int fill, int seats, uint64_t seed) {
    Bot_PoisonStack(fill);
    Com_RngReseed(seed);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession.menu[0], 0, sizeof g_gameSession.menu[0]);
    memset(&g_world, 0, sizeof g_world);
    G_RolesEnd();
    bot_wall_x = BOT_NO_WALL;
    bot_places = 0;
    bot_placed = 0;
    build_graph(fill);
    for (int i = 0; i < BOT_SEATS; ++i)
        build_player(i, seats);
    g_gameSession.menu[0].m_ActiveList.head = &bot_players[0];
    g_gameSession.menu[0].m_ActiveList.count = seats;
    g_gameSession.menu[0].m_Players = bot_players;
    memset(bot_brains, fill, sizeof bot_brains);
    for (int i = 0; i < BOT_SEATS; ++i)
        build_brain(i);
    for (int i = 0; i < BOT_SEATS; ++i)
        bot_brains[i].current = i * 5 % BOT_NODES;
    Bot_PoisonStack(fill);
}

BotDigest Bot_DigestStart(void) {
    return 0xcbf29ce484222325u;
}

void Bot_DigestWord(BotDigest *digest, uint32_t word) {
    for (int i = 0; i < 4; ++i) {
        *digest ^= (word >> (8U * (unsigned)i)) & 0xFFU;
        *digest *= 0x100000001b3u;
    }
}

void Bot_DigestFloat(BotDigest *digest, f32 value) {
    uint32_t word;
    memcpy(&word, &value, sizeof word);
    Bot_DigestWord(digest, word);
}

void Bot_DigestBrain(BotDigest *digest, int seat) {
    const AiController *b = &bot_brains[seat];
    const SharedPlayer *p = &bot_players[seat];
    const s32 words[] = {b->current,
                         b->previous,
                         b->mode,
                         b->fallback,
                         b->queue[0],
                         b->queue[1],
                         b->queue[2],
                         b->queue[3],
                         b->routeGoal,
                         b->candidateCount,
                         b->routeState,
                         b->state,
                         b->handlerIndex,
                         b->patrolRoute,
                         b->patrolRoutePosition,
                         b->goal,
                         b->combat,
                         b->fireRequested,
                         b->actionFlagFrames,
                         b->timer,
                         b->pattern,
                         b->distance2E0,
                         b->actionDelay,
                         b->jumpTimer,
                         b->frames,
                         b->visible,
                         b->linkTraversalPhase,
                         b->routeComplete,
                         Bot_SeatOf(b->target),
                         p->requestedWeapon,
                         p->selectedWeapon,
                         (s32)p->actionFlags};
    for (size_t i = 0; i < sizeof words / sizeof *words; ++i)
        Bot_DigestWord(digest, (uint32_t)words[i]);
    for (int i = 0; i < 10; ++i) {
        Bot_DigestWord(digest, (uint32_t)Bot_SeatOf(b->candidates[i]));
        Bot_DigestWord(digest, (uint32_t)b->candidateAccepted[i]);
        Bot_DigestWord(digest, (uint32_t)b->candidateDistances[i]);
    }
    const f32 floats[] = {b->aim,
                          b->attackedSeconds,
                          b->targetPosition.x,
                          b->targetPosition.y,
                          b->targetPosition.z,
                          b->destination.x,
                          b->destination.y,
                          b->destination.z,
                          p->stick,
                          p->strafe,
                          p->liftInput,
                          p->pitchInput,
                          p->actor.position0.x,
                          p->actor.position0.z};
    for (size_t i = 0; i < sizeof floats / sizeof *floats; ++i)
        Bot_DigestFloat(digest, floats[i]);
}

void Bot_Matrix(const char *name, BotDigest (*scenario)(int fill, int hz, uint64_t seed)) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const int rates[] = {37, 60, 144, 984};
    BotDigest by_rate[4];

    for (size_t r = 0; r < 4; ++r) {
        for (size_t s = 0; s < 4; ++s) {
            /* One rate is enough to show the resolution does not reach the bots. */
            if (r != 1 && s != 0)
                continue;
            g_hudReferenceViewportWidth = sizes[s][0];
            g_hudReferenceViewportHeight = sizes[s][1];
            const BotDigest first = scenario(BOT_FILL_A, rates[r], 1);
            const BotDigest second = scenario(BOT_FILL_B, rates[r], 1);
            Test_Check(first == second, "both memory fills give one digest");
            if (s == 0)
                by_rate[r] = first;
            else
                Test_Check(first == by_rate[r], "the resolution does not change the digest");
        }
    }
    Test_Check(by_rate[0] != by_rate[1] && by_rate[1] != by_rate[2] && by_rate[2] != by_rate[3],
               "the tick rates give their own digests");
    Test_Check(scenario(BOT_FILL_A, rates[1], 2) != by_rate[1],
               "another seed gives another digest");
    printf("%s: %016llx\n", name, (unsigned long long)by_rate[1]);
}
