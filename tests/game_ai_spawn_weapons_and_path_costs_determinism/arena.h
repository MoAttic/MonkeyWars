/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Several bots on a grid with health and ammunition items. Each tick the real state chooser, pickup
 * goal search, route search and pickup handlers run. The test only drains health and ammunition,
 * walks a bot along its route and brings taken items back. The tick rate sets how many ticks a
 * second of the round has. */
#ifndef AI_SPAWN_ARENA_H
#define AI_SPAWN_ARENA_H
#include "fixture.h"

#include "COMMON/GAME_SESSION.H"

extern s32 Graphu64_NextRandom(void);
extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);

enum { GRID = 5, ARENA_SECONDS = 4 };

typedef struct {
    uint64_t seed;
    int bots;
    int tierShift; /* bot i plays tier (i + tierShift) % 3 */
    int rate;      /* ticks a second */
} ArenaInput;

typedef struct {
    uint64_t digest;
    int healthTaken;
    int ammoTaken;
    int deaths;
    int beaten; /* arrivals at an item another bot had taken */
    int takenByBot[MAX_BOTS];
} ArenaResult;

static inline uint64_t mix(uint64_t digest, int64_t value) {
    for (unsigned i = 0; i < 8U; i++) {
        digest ^= (uint64_t)value >> (i * 8U) & UINT64_C(0xff);
        digest *= UINT64_C(1099511628211);
    }
    return digest;
}

static inline void arena_build(Level *level) {
    static const u16 items[GRID * GRID] = {0,
                                           0,
                                           BULLETS,
                                           0,
                                           0,
                                           0,
                                           ENERGY,
                                           0,
                                           HEALTH_SMALL,
                                           0,
                                           EXPLOSIVE,
                                           0,
                                           0,
                                           0,
                                           BULLETS + 1,
                                           0,
                                           HEALTH_LARGE,
                                           0,
                                           ENERGY + 1,
                                           0,
                                           0,
                                           0,
                                           EXPLOSIVE + 1,
                                           0,
                                           0};

    for (int z = 0; z < GRID; z++) {
        for (int x = 0; x < GRID; x++) {
            const f32 height = (x == 2 && z == 2) ? 300.0f : 0.0f;
            add_node(level, 200.0f * (f32)x, height, 200.0f * (f32)z, 0, items[z * GRID + x]);
        }
    }
    for (int z = 0; z < GRID; z++) {
        for (int x = 0; x < GRID; x++) {
            const int node = z * GRID + x;
            if (x + 1 < GRID)
                add_link(level, node, node + 1, TWO_WAY);
            if (z + 1 < GRID)
                add_link(level, node, node + GRID, TWO_WAY);
        }
    }
}

static inline int bot_weapon(int index) {
    return weapon_of_class(index % 3, 1);
}

/* Takes the first step of a bot's route. */
static inline void arena_walk(AiController *bot) {
    if (bot->current != bot->mode)
        (void)Nav_RebuildRequestedGoalRoute(bot);
    if (bot->queue[0] == -1)
        return;
    bot->previous = bot->current;
    bot->current = bot->queue[0];
    for (int i = 0; i + 1 < ROUTE_LENGTH; i++)
        bot->queue[i] = bot->queue[i + 1];
    bot->queue[ROUTE_LENGTH - 1] = -1;
}

static inline void arena_arrive(Level *level, int index, int rate, int *returns,
                                ArenaResult *result) {
    AiController *bot = &level->bots[index];
    SharedPlayer *player = &level->players[index];
    LevelActor *item = bot->routeObject;

    if (item == 0 || bot->current != bot->mode || item != level->nodes[bot->current].object)
        return;
    if (item->behavior.actionTimer == 0) {
        result->beaten++;
    } else if (Pickup_CanCollect(item, player) && Pickup_DispatchHandler(player, 0, item->type)) {
        item->behavior.actionTimer = 0;
        returns[bot->current] = 2 * rate;
        result->takenByBot[index]++;
        if (item->type == HEALTH_SMALL || item->type == HEALTH_LARGE)
            result->healthTaken++;
        else
            result->ammoTaken++;
    }
    bot->routeObject = 0;
    bot->routeState = GOAL_NONE;
}

/* Runs one round on a level whose memory is filled with the poison byte before anything is set up.
 */
static inline ArenaResult arena_run(Level *level, ArenaInput input, int poison) {
    ArenaResult result = {.digest = UINT64_C(14695981039346656037)};
    int returns[MAX_NODES] = {0};
    const int stride = input.rate / 10 > 0 ? input.rate / 10 : 1;
    const int drain = input.rate / 5 > 0 ? input.rate / 5 : 1;

    reset_globals(input.seed);
    level_begin(level, poison);
    arena_build(level);
    for (int i = 0; i < input.bots; i++) {
        const int node = Graphu64_NextRandom() % (GRID * GRID);
        spawn_bot(level, i, (BotSpawn){(i + input.tierShift) % 3, node, bot_weapon(i)});
    }
    /* The bots are the fighters in play, whose weapons say which ammunition is taken. */
    for (int i = 0; i + 1 < input.bots; i++)
        level->players[i].next = &level->players[i + 1];
    g_gameSession.menu->m_ActiveList.head = &level->players[0];

    for (int tick = 0; tick < ARENA_SECONDS * input.rate; tick++) {
        for (int node = 0; node < level->points.count; node++) {
            if (returns[node] == 0)
                continue;
            returns[node]--;
            if (returns[node] == 0)
                level->items[node].behavior.actionTimer = 1;
        }
        for (int i = 0; i < input.bots; i++) {
            AiController *bot = &level->bots[i];
            SharedPlayer *player = &level->players[i];
            const int ammoClass = weapon_class(player->selectedWeapon);

            if (tick % drain == 0) {
                player->health -= (Graphu64_NextRandom() % 9) * 256;
                const int left = player->ammo[ammoClass] - (Graphu64_NextRandom() % 7);
                player->ammo[ammoClass] = (s16)(left > 0 ? left : 0);
            }
            if (player->health <= 0) {
                result.deaths++;
                const int node = Graphu64_NextRandom() % (GRID * GRID);
                spawn_bot(level, i, (BotSpawn){(i + input.tierShift) % 3, node, bot_weapon(i)});
            }
            (void)Nav_SelectPlayerState(bot);
            if (bot->state == STATE_SEEK) {
                (void)Nav_SelectPickupGoal(bot);
            } else {
                bot->routeObject = 0;
                if (bot->current == bot->mode) {
                    bot->goal = bot->mode = Graphu64_NextRandom() % (GRID * GRID);
                }
            }
            if (tick % stride == 0)
                arena_walk(bot);
            arena_arrive(level, i, input.rate, returns, &result);

            Test_Check(bot->current >= 0 && bot->current < level->points.count,
                       "a bot stays on the graph");
            Test_Check(player->health <= 100 * 256, "health stays at or below the maximum");
            for (int slot = 0; slot < AMMO_CLASS_COUNT; slot++) {
                Test_Check(player->ammo[slot] >= 0 && player->ammo[slot] <= AMMO_CAPACITY,
                           "ammunition stays inside its class");
                result.digest = mix(result.digest, player->ammo[slot]);
            }
            result.digest = mix(result.digest, bot->current);
            result.digest = mix(result.digest, bot->mode);
            result.digest = mix(result.digest, bot->state);
            result.digest = mix(result.digest, bot->routeState);
            for (int step = 0; step < ROUTE_LENGTH; step++)
                result.digest = mix(result.digest, bot->queue[step]);
            result.digest = mix(result.digest, player->health);
            result.digest = mix(result.digest, player->selectedWeapon);
        }
    }
    return result;
}
#endif
