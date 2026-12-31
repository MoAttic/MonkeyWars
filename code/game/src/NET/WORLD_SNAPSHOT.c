/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The entity records of the running match, their replication table, their digest and the tick state. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_rng.h"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/WORLD_SNAPSHOT.H"

/* A platform or lift is the actor that runs this motion. */
extern void PlayerMatrix_UpdateTriggeredMotion(struct LevelActor *actor, struct Dest *behavior);

static_assert(sizeof(WorldFighterState) == 15 * sizeof(uint32_t), "a fighter record holds no padding");
static_assert(sizeof(WorldProjectileState) == 8 * sizeof(uint32_t), "a projectile record holds no padding");
static_assert(sizeof(WorldMoverState) == 5 * sizeof(uint32_t), "a mover record holds no padding");
static_assert(sizeof g_world.batchSlotPool.effects / sizeof g_world.batchSlotPool.effects[0] == WORLD_PROJECTILE_IDS,
              "one id for each particle slot");

/* A particle with one of these flags starts its age again each frame: it sticks in a surface or rides an actor. */
static const uint32_t age_held_flags = (uint32_t)PARTICLE_FLAG_STUCK | (uint32_t)PARTICLE_FLAG_RIDING;

/* The effect types that can hurt a fighter, rising: each shot and blast of a weapon, then what a bot fires. A PFM Mine is
 * 1034 in flight, 1078 as it arms and 1035 armed, so all three stand here and it is there from the throw to the blast. */
static const uint16_t hurting_effects[] = {
    7,    86,   294,  297,  1000, 1001, 1002, 1003, 1004, 1006, 1007, 1009, 1013, 1015, 1017, 1019, 1021, 1022,
    1023, 1025, 1026, 1027, 1028, 1029, 1032, 1034, 1035, 1036, 1038, 1039, 1044, 1046, 1049, 1051, 1054, 1061,
    1063, 1069, 1070, 1072, 1073, 1074, 1075, 1078, 1079, 1081, 1084, 1200, 1201, 1204, 1211, 1212, 1217, 1218,
    1220, 1221, 1225, 1226, 1227, 1229, 1231, 1232, 1233, 1235, 1242, 1245, 1248, 1251,
};

/* The input bits of a player. */
enum { BUTTON_BITS = 20 };
static constexpr uint32_t BUTTON_MASK = 0xFFFFFu; /* the low BUTTON_BITS */

/* The team of a player, below 0 for none. */
static int32_t team_of(const SharedPlayer *player) {
    return player->actor.team;
}

/* What the last gather saw in an id, to tell a new entity from the one before. */
typedef struct Slot {
    const void *occupant;
    const void *definition;
    const void *owner;
    float age;
    uint32_t type;
    uint8_t generation;
    bool live;
    bool dead;
} Slot;

static Slot slots[MOTECH_ENTITY_MAX];

/* One live entity of the match: its class and the object its record is read from. */
typedef struct Entity {
    WorldEntityClass entity_class;
    const void *object;
} Entity;

/* The live entities by id. An id with no object is free. */
typedef struct Census {
    Entity entity[MOTECH_ENTITY_MAX];
} Census;

static Census census;

bool World_EffectHurts(uint32_t type) {
    size_t low = 0, high = sizeof hurting_effects / sizeof hurting_effects[0];
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (hurting_effects[middle] == type) {
            return true;
        }
        if (hurting_effects[middle] < type) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return false;
}

/** The seat of the fighter whose pool record holds an address, or WORLD_OWNER_NONE. */
static uint32_t seat_of(const void *address) {
    const CPlayerPool *pool = &g_gameSession.menu[0];
    const uintptr_t base = (uintptr_t)pool->m_Players;
    const uintptr_t at = (uintptr_t)address;
    if (base == 0 || at < base || at >= base + (size_t)pool->count * sizeof(SharedPlayer)) {
        return WORLD_OWNER_NONE;
    }
    return (uint32_t)((at - base) / sizeof(SharedPlayer));
}

static void take_fighters(void) {
    const CPlayerPool *pool = &g_gameSession.menu[0];
    for (const SharedPlayer *player = pool->m_ActiveList.head; player != NULL; player = player->next) {
        const uint32_t seat = seat_of(player);
        if (seat >= WORLD_FIGHTER_IDS) {
            G_Fatal("a fighter holds seat %u, the snapshot holds %u seats", (unsigned)seat, (unsigned)WORLD_FIGHTER_IDS);
        }
        census.entity[WORLD_FIGHTER_FIRST + seat] = (Entity){WORLD_CLASS_FIGHTER, player};
    }
}

static void take_projectiles(void) {
    for (uint32_t i = 0; i < WORLD_PROJECTILE_IDS; i++) {
        const Shared_Particle *particle = &g_world.batchSlotPool.effects[i];
        if (particle->list != NULL && World_EffectHurts(particle->inst.type)) {
            census.entity[WORLD_PROJECTILE_FIRST + i] = (Entity){WORLD_CLASS_PROJECTILE, particle};
        }
    }
}

static void take_movers(void) {
    const LevelActor *actors = g_world.actors;
    uint32_t id = WORLD_MOVER_FIRST;
    for (s32 i = 0; i < g_world.actorCount; i++) {
        if ((uintptr_t)actors[i].behavior.enter != (uintptr_t)PlayerMatrix_UpdateTriggeredMotion) {
            continue;
        }
        if (id >= MOTECH_ENTITY_MAX) {
            G_Fatal("the level holds more platforms and lifts than the %u ids of a snapshot", MOTECH_ENTITY_MAX);
        }
        census.entity[id++] = (Entity){WORLD_CLASS_MOVER, &actors[i]};
    }
}

static void take_census(void) {
    memset(&census, 0, sizeof census);
    take_fighters();
    take_projectiles();
    take_movers();
}

/** An angle in radians as a full turn in 32 bits, of which a snapshot sends the upper 16. The record holds no more than
 * that, so the digest of a joined machine equals that of its host. */
static uint32_t turn_of(float radians) {
    if (!isfinite(radians)) {
        G_Fatal("an angle of the world is not a number");
    }
    double turns = (double)radians / 6.283185307179586476925286766559;
    turns -= floor(turns);
    return (uint32_t)(uint64_t)(turns * 4294967296.0) & 0xFFFF0000u;
}

static void put_vector(float out[3], CVector3 in) {
    out[0] = in.x;
    out[1] = in.y;
    out[2] = in.z;
}

/** Writes the record of an entity and gives its size. */
static size_t record_of(const Entity *entity, void *state) {
    switch ((int)entity->entity_class) {
    case WORLD_CLASS_FIGHTER: {
        const SharedPlayer *player = entity->object;
        WorldFighterState record = {0};
        put_vector(record.position, player->actor.position0);
        put_vector(record.velocity, player->actor.position1); /* the velocity the collision integrates */
        record.yaw = turn_of(player->actor.yaw);
        record.pitch = turn_of(player->pitch - player->viewPitch);
        record.health = player->health;
        record.weapon = player->selectedWeapon;
        record.action = player->actionState;
        record.team = team_of(player);
        record.flags = (uint32_t)player->actor.flags;
        record.buttons = (uint32_t)player->inputFlags & BUTTON_MASK;
        record.score = player->record != NULL ? ((const Shared_PlayerSettingsRecord *)player->record)->score : 0;
        memcpy(state, &record, sizeof record);
        return sizeof record;
    }
    case WORLD_CLASS_PROJECTILE: {
        const Shared_Particle *particle = entity->object;
        WorldProjectileState record = {.type = particle->inst.type, .owner = seat_of(particle->owner)};
        put_vector(record.position, particle->inst.pos);
        put_vector(record.velocity, particle->inst.velocity);
        memcpy(state, &record, sizeof record);
        return sizeof record;
    }
    default: {
        const LevelActor *actor = entity->object;
        WorldMoverState record = {.yaw = turn_of(actor->yaw), .state = actor->behavior.state};
        put_vector(record.position, actor->position0);
        memcpy(state, &record, sizeof record);
        return sizeof record;
    }
    }
}

/** Notes what an id holds now and moves its generation when that is a new entity. */
/* True when a projectile slot holds another shot than before: it changed, or its age ran back while the age counts. */
static bool projectile_reused(const Slot *slot, const Slot *now, const Shared_Particle *particle) {
    if (slot->definition != now->definition || slot->owner != now->owner) {
        return true;
    }
    if (slot->type != now->type) {
        return true;
    }
    return now->age < slot->age && ((uint32_t)particle->flags & age_held_flags) == 0;
}

static uint8_t generation_of(uint32_t id, const Entity *entity) {
    Slot *slot = &slots[id];
    Slot now = {.occupant = entity->object, .generation = slot->generation, .live = true};
    bool fresh = !slot->live || slot->occupant != entity->object;
    if (entity->entity_class == WORLD_CLASS_FIGHTER) {
        const SharedPlayer *player = entity->object;
        now.dead = player->health <= 0;
        const bool respawned = slot->dead && !now.dead;
        fresh = fresh || respawned;
    } else if (entity->entity_class == WORLD_CLASS_PROJECTILE) {
        const Shared_Particle *particle = entity->object;
        now.definition = particle->desc;
        now.owner = particle->owner;
        now.type = particle->inst.type;
        now.age = particle->time;
        fresh = fresh || projectile_reused(slot, &now, particle);
    }
    if (fresh) {
        now.generation++;
    }
    *slot = now;
    return now.generation;
}

static int world_gather(void *self, MoTechEntityRef *out, uint32_t capacity) {
    (void)self;
    if (out == NULL) {
        return MOTECH_ERR_INVALID;
    }
    take_census();
    uint32_t count = 0;
    for (uint32_t id = 0; id < MOTECH_ENTITY_MAX; id++) {
        const Entity *entity = &census.entity[id];
        if (entity->object == NULL) {
            slots[id].live = false;
            continue;
        }
        if (count >= capacity) {
            return MOTECH_ERR_FULL;
        }
        out[count++] = (MoTechEntityRef){(uint16_t)id, generation_of(id, entity), (uint8_t)entity->entity_class};
    }
    return (int)count;
}

static int world_read(void *self, const MoTechEntityRef *entity, void *state) {
    (void)self;
    if (entity == NULL || state == NULL || entity->id >= MOTECH_ENTITY_MAX) {
        return MOTECH_ERR_INVALID;
    }
    take_census();
    const Entity *found = &census.entity[entity->id];
    if (found->object == NULL || (uint8_t)found->entity_class != entity->entity_class) {
        return MOTECH_ERR_NOT_FOUND;
    }
    (void)record_of(found, state);
    return MOTECH_OK;
}

/* A fighter is always most urgent. Anything else is less urgent the farther it is from the viewer's fighter, and a
 * viewer without a fighter rates it in the middle. 0 would hide it. */
static uint8_t world_priority(void *self, const MoTechEntityRef *entity, MoTechParticipantId viewer) {
    (void)self;
    if (entity->entity_class == WORLD_CLASS_FIGHTER) {
        return 255;
    }
    take_census();
    const Entity *found = &census.entity[entity->id];
    if (found->object == NULL) {
        return 0;
    }
    const uint32_t seat = (uint32_t)viewer;
    if (seat >= WORLD_FIGHTER_IDS || census.entity[WORLD_FIGHTER_FIRST + seat].object == NULL) {
        return 128;
    }
    const SharedPlayer *player = census.entity[WORLD_FIGHTER_FIRST + seat].object;
    const CVector3 at = found->entity_class == WORLD_CLASS_PROJECTILE
                            ? ((const Shared_Particle *)found->object)->inst.pos
                            : ((const LevelActor *)found->object)->position0;
    const float x = at.x - player->actor.position0.x;
    const float y = at.y - player->actor.position0.y;
    const float z = at.z - player->actor.position0.z;
    const float rating = 254.0f - sqrtf(x * x + y * y + z * z) / 64.0f; /* one step for each 64 units */
    return rating >= 1.0f ? (uint8_t)rating : 1;
}

/* The world keeps no log: nothing lasting changes yet, so an empty log is the only one. */
static int world_log_apply(void *self, uint32_t kind, const void *data, size_t size) {
    (void)self;
    (void)kind;
    (void)data;
    (void)size;
    return MOTECH_ERR_UNSUPPORTED;
}

static int world_baseline_save(void *self, void *data, size_t capacity, size_t *size) {
    (void)self;
    (void)data;
    (void)capacity;
    if (size == NULL) {
        return MOTECH_ERR_INVALID;
    }
    *size = 0;
    return MOTECH_OK;
}

static int world_baseline_load(void *self, const void *data, size_t size) {
    (void)self;
    (void)data;
    return size == 0 ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

#define FIELD(record, member, field_kind, field_bits) \
    {.offset = (uint16_t)offsetof(record, member), .kind = (field_kind), .bits = (field_bits)}
#define AXIS(record, member, axis) \
    {.offset = (uint16_t)(offsetof(record, member) + sizeof(float) * (axis)), .kind = MOTECH_FIELD_FLOAT, .bits = 32}
#define VECTOR(record, member) AXIS(record, member, 0), AXIS(record, member, 1), AXIS(record, member, 2)

static const MoTechFieldDef fighter_fields[] = {
    VECTOR(WorldFighterState, position),
    VECTOR(WorldFighterState, velocity),
    FIELD(WorldFighterState, yaw, MOTECH_FIELD_TURN, 16),
    FIELD(WorldFighterState, pitch, MOTECH_FIELD_TURN, 16),
    FIELD(WorldFighterState, health, MOTECH_FIELD_SINT, 32),
    FIELD(WorldFighterState, weapon, MOTECH_FIELD_SINT, 16),
    FIELD(WorldFighterState, action, MOTECH_FIELD_SINT, 16),
    FIELD(WorldFighterState, team, MOTECH_FIELD_SINT, 8),
    FIELD(WorldFighterState, flags, MOTECH_FIELD_UINT, 32),
    FIELD(WorldFighterState, buttons, MOTECH_FIELD_UINT, BUTTON_BITS),
    FIELD(WorldFighterState, score, MOTECH_FIELD_SINT, 16),
};
static const MoTechFieldDef projectile_fields[] = {
    FIELD(WorldProjectileState, type, MOTECH_FIELD_UINT, 16),
    VECTOR(WorldProjectileState, position),
    VECTOR(WorldProjectileState, velocity),
    FIELD(WorldProjectileState, owner, MOTECH_FIELD_UINT, 8),
};
static const MoTechFieldDef mover_fields[] = {
    VECTOR(WorldMoverState, position),
    FIELD(WorldMoverState, yaw, MOTECH_FIELD_TURN, 16),
    FIELD(WorldMoverState, state, MOTECH_FIELD_SINT, 8),
};

#define CLASS(list, record) \
    {.fields = (list), .field_count = (uint16_t)(sizeof(list) / sizeof(list)[0]), .state_bytes = sizeof(record)}

static const MoTechEntityClass classes[WORLD_CLASS_COUNT] = {
    [WORLD_CLASS_FIGHTER] = CLASS(fighter_fields, WorldFighterState),
    [WORLD_CLASS_PROJECTILE] = CLASS(projectile_fields, WorldProjectileState),
    [WORLD_CLASS_MOVER] = CLASS(mover_fields, WorldMoverState),
};

static const MoTechReplicationOps replication = {
    .table = {(uint32_t)sizeof(MoTechReplicationOps), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
    .classes = classes,
    .class_count = WORLD_CLASS_COUNT,
    .gather = world_gather,
    .read = world_read,
    .priority = world_priority,
    .log_apply = world_log_apply,
    .baseline_save = world_baseline_save,
    .baseline_load = world_baseline_load,
};

const MoTechReplicationOps *World_ReplicationOps(void) {
    return &replication;
}

void World_MoverPlace(uint32_t id, const WorldMoverState *state) {
    LevelActor *actors = g_world.actors;
    uint32_t next = WORLD_MOVER_FIRST;
    for (s32 i = 0; i < g_world.actorCount && next <= id; i++) {
        if ((uintptr_t)actors[i].behavior.enter != (uintptr_t)PlayerMatrix_UpdateTriggeredMotion || next++ != id) {
            continue;
        }
        actors[i].position0 = (CVector3){state->position[0], state->position[1], state->position[2]};
        actors[i].yaw = (float)((double)(int32_t)state->yaw * (6.283185307179586 / 4294967296.0));
    }
}

/** Adds the record of one entity to a digest. */
static uint64_t mix_record(uint64_t hash, uint32_t id, uint32_t entity_class, const void *state, size_t size) {
    const uint32_t head[2] = {id, entity_class};
    return motech_state_mix(motech_state_mix(hash, head, sizeof head), state, size);
}

uint64_t World_SnapshotDigest(void) {
    take_census();
    uint64_t hash = MOTECH_STATE_HASH_START;
    for (uint32_t id = 0; id < MOTECH_ENTITY_MAX; id++) {
        const Entity *entity = &census.entity[id];
        if (entity->object == NULL) {
            continue;
        }
        uint8_t state[MOTECH_ENTITY_STATE_MAX_BYTES];
        const size_t size = record_of(entity, state);
        hash = mix_record(hash, id, (uint32_t)entity->entity_class, state, size);
    }
    return hash;
}

uint64_t World_SnapshotDigestOf(const MoTechEntityView *views, int count) {
    uint64_t hash = MOTECH_STATE_HASH_START;
    for (int i = 0; i < count; i++) {
        const MoTechEntityRef *entity = &views[i].entity;
        hash = mix_record(hash, entity->id, entity->entity_class, views[i].older, classes[entity->entity_class].state_bytes);
    }
    return hash;
}

static int random_save(void *self, void *bytes, size_t capacity, size_t *size) {
    (void)self;
    if (bytes == NULL || size == NULL) {
        return MOTECH_ERR_INVALID;
    }
    if (capacity < COM_RNG_SNAPSHOT_BYTES) {
        return MOTECH_ERR_FULL;
    }
    const int status = Com_RngSharedWrite(bytes);
    if (status == MOTECH_OK) {
        *size = COM_RNG_SNAPSHOT_BYTES;
    }
    return status;
}

static int random_restore(void *self, const void *bytes, size_t size) {
    (void)self;
    return Com_RngSharedRead(bytes, size);
}

static int random_hash(void *self, uint64_t *out) {
    (void)self;
    if (out == NULL) {
        return MOTECH_ERR_INVALID;
    }
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    const int status = Com_RngSharedWrite(bytes);
    if (status == MOTECH_OK) {
        *out = motech_state_mix(MOTECH_STATE_HASH_START, bytes, sizeof bytes);
    }
    return status;
}

static const MoTechStatePart random_part = {
    .name = "random",
    .max_bytes = COM_RNG_SNAPSHOT_BYTES,
    .save = random_save,
    .restore = random_restore,
    .hash = random_hash,
};

static const MoTechStateSet state_set = {.parts = &random_part, .count = 1};

const MoTechStateSet *World_StateSet(void) {
    return &state_set;
}
