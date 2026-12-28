/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_WORLD_SNAPSHOT_H
#define PORT_WORLD_SNAPSHOT_H
/**
 * @module The world as netplay sees it: one record for each fighter, each projectile that can hurt and each platform or
 * lift, behind the MoTech replication table, with one digest over all records and the random part of the tick state.
 */
#include <stdbool.h>
#include <stdint.h>

#include "motech/sim.h"
#include "motech/state.h"

/* Fighters take the ids of their seats, projectiles the slot of their particle and movers their order in the level. */
enum {
    WORLD_FIGHTER_FIRST = 0,
    WORLD_FIGHTER_IDS = 64,
    WORLD_PROJECTILE_FIRST = 64,
    WORLD_PROJECTILE_IDS = 128,
    WORLD_MOVER_FIRST = 192,
    WORLD_OWNER_NONE = 255 /* a projectile no fighter owns */
};

typedef enum WorldEntityClass {
    WORLD_CLASS_FIGHTER,
    WORLD_CLASS_PROJECTILE,
    WORLD_CLASS_MOVER,
    WORLD_CLASS_COUNT
} WorldEntityClass;

/* Every member is 4 bytes wide, so a record holds no padding. Angles are a full turn in 32 bits. */
typedef struct WorldFighterState {
    float position[3];
    float velocity[3];
    uint32_t yaw;
    uint32_t pitch;
    int32_t health;
    int32_t weapon;
    int32_t action;
    int32_t team;
    uint32_t flags;
} WorldFighterState;

typedef struct WorldProjectileState {
    uint32_t type;
    float position[3];
    float velocity[3];
    uint32_t owner; /* seat of the fighter, or WORLD_OWNER_NONE */
} WorldProjectileState;

typedef struct WorldMoverState {
    float position[3];
    uint32_t yaw;
    int32_t state;
} WorldMoverState;

/**
 * Gives the replication table of the world. The entities are read from the running match.
 * @return A table that lives as long as the program.
 */
const MoTechReplicationOps *World_ReplicationOps(void);

/**
 * Gives the tick state of the game: one part named random over the Shared random record.
 * @return A set that lives as long as the program.
 */
const MoTechStateSet *World_StateSet(void);

/**
 * Digests every entity record in id order. It leaves the generations as they are.
 * @return The digest, equal for equal worlds.
 */
[[nodiscard]] uint64_t World_SnapshotDigest(void);

/**
 * Tells whether a particle of an effect type can hurt a fighter, so it is replicated.
 * @param type Effect type of the particle.
 * @return True for a type in the table.
 */
[[nodiscard]] bool World_EffectHurts(uint32_t type);

#endif
