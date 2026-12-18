/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small whole-number arena match for the simulation tick and netcode tests: any number of players who run, drag,
 * fire and respawn. Every operation is unsigned or bounded integer arithmetic, so one command trace gives the same
 * state on every compiler, byte order and pointer width. It stands in for the game; it is not the game. */
#ifndef TEST_SIM_ARENA_H
#define TEST_SIM_ARENA_H
#include "qcommon/com_sim.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { ARENA_FIRE = 1, ARENA_JUMP = 2 };

typedef struct {
    int32_t move_x, move_y; /* -127..127, like a stick */
    uint32_t buttons;
} ArenaCommand;

typedef struct {
    uint32_t x, y, z; /* positions wrap around the arena */
    int32_t vx, vy, vz;
    uint32_t health, score, cooldown;
} ArenaPlayer;

typedef struct {
    uint32_t players, seed;
} ArenaState; /* followed in the same block by `players` ArenaPlayer: the count is the match's, no limit is built in */

static inline ArenaPlayer *Arena_Player(ArenaState *state) {
    return (ArenaPlayer *)(state + 1);
}

static inline const ArenaPlayer *Arena_PlayerConst(const ArenaState *state) {
    return (const ArenaPlayer *)(state + 1);
}

static inline size_t Arena_StateSize(uint32_t players) {
    return sizeof(ArenaState) + (size_t)players * sizeof(ArenaPlayer);
}

static inline uint64_t Arena_Mix(uint64_t value) {
    value += UINT64_C(0x9E3779B97F4A7C15);
    value = (value ^ (value >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31);
}

static inline ArenaState *Arena_New(uint32_t players, uint32_t seed) {
    ArenaState *state = calloc(1, Arena_StateSize(players));
    if (!state)
        return NULL;
    state->players = players;
    state->seed = seed;
    for (uint32_t i = 0; i < players; ++i) {
        const uint64_t spawn = Arena_Mix(((uint64_t)seed << 32) | i);
        ArenaPlayer *player = &Arena_Player(state)[i];
        player->x = (uint32_t)spawn;
        player->y = (uint32_t)(spawn >> 32);
        player->health = 100;
    }
    return state;
}

/* The command of one player at one tick of the recorded trace: a function of the trace seed, the tick and the seat. */
static inline ArenaCommand Arena_TraceCommand(uint32_t trace_seed, uint64_t tick, uint32_t seat) {
    /* A held direction changes every 16 ticks, a button every tick. */
    const uint64_t held = Arena_Mix(Arena_Mix(((uint64_t)trace_seed << 32) | seat) + tick / 16);
    const uint64_t now = Arena_Mix(Arena_Mix(((uint64_t)trace_seed << 32) | seat) ^ (tick * 2654435761u));
    return (ArenaCommand){
        .move_x = (int32_t)(held % 255) - 127,
        .move_y = (int32_t)((held >> 16) % 255) - 127,
        .buttons = ((now & 7) == 0 ? (uint32_t)ARENA_FIRE : 0u) | ((now >> 8 & 31) == 0 ? (uint32_t)ARENA_JUMP : 0u),
    };
}

static inline int32_t Arena_Clamp(int32_t value, int32_t limit) {
    return value > limit ? limit : value < -limit ? -limit : value;
}

/* One tick. `commands` holds one ArenaCommand per player. Nothing here reads a clock. */
static inline void Arena_Step(ArenaState *state, const ArenaCommand *commands) {
    const uint32_t count = state->players;
    for (uint32_t i = 0; i < count; ++i) {
        ArenaPlayer *player = &Arena_Player(state)[i];
        const ArenaCommand *command = &commands[i];
        player->vx += Arena_Clamp(command->move_x, 127) * 16;
        player->vy += Arena_Clamp(command->move_y, 127) * 16;
        player->vx -= player->vx / 8;
        player->vy -= player->vy / 8;
        if ((command->buttons & ARENA_JUMP) && player->z == 0)
            player->vz = 900;
        if (player->z != 0 || player->vz > 0) {
            player->vz -= 60;
            const int64_t height = (int64_t)player->z + player->vz;
            player->z = height > 0 ? (uint32_t)height : 0;
            if (player->z == 0)
                player->vz = 0;
        }
        player->x += (uint32_t)player->vx;
        player->y += (uint32_t)player->vy;
        if (player->cooldown)
            player->cooldown--;
        if ((command->buttons & ARENA_FIRE) && !player->cooldown && count > 1) {
            state->seed = state->seed * 1664525u + 1013904223u;
            ArenaPlayer *target = &Arena_Player(state)[(i + 1 + (state->seed >> 8) % (count - 1)) % count];
            const uint32_t damage = 10 + (state->seed >> 24) % 25;
            player->cooldown = 12;
            if (target->health > damage) {
                target->health -= damage;
            } else {
                const uint64_t spawn = Arena_Mix(((uint64_t)state->seed << 32) | i);
                target->health = 100;
                target->x = (uint32_t)spawn;
                target->y = (uint32_t)(spawn >> 32);
                target->z = 0;
                target->vx = target->vy = target->vz = 0;
                player->score++;
            }
        }
    }
}

static inline uint64_t Arena_Hash(const ArenaState *state) {
    uint64_t hash = Com_HashU32(Com_HashU32(COM_HASH_START, state->players), state->seed);
    for (uint32_t i = 0; i < state->players; ++i) {
        const ArenaPlayer *player = &Arena_PlayerConst(state)[i];
        hash = Com_HashU32(Com_HashU32(Com_HashU32(hash, player->x), player->y), player->z);
        hash = Com_HashU32(Com_HashU32(Com_HashU32(hash, (uint32_t)player->vx), (uint32_t)player->vy),
                           (uint32_t)player->vz);
        hash = Com_HashU32(Com_HashU32(Com_HashU32(hash, player->health), player->score), player->cooldown);
    }
    return hash;
}
#endif
