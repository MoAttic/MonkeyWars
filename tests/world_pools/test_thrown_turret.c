/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A thrown Sentry Turret from its landing to its end. The real contact effect spawns it through the real pool and the real
 * reader of its info pack, which has two sections as in the cartridge. It then stands until its time or its shots run out or
 * it is shot, and its slot goes back to the pool. Every throw stands, however many turrets do: the limit of a small stage is
 * for the actors of its spawners, and a full pool gives the slot of its oldest turret. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/REC.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

extern void Events_SpawnAttachedEffect(void *source, void *host, s32 unused, CVector3 position, ContactEffectStyle params);
extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern void Turret_Construct(LevelActor *owner, struct Dest *record);
extern void Turret_Setup(LevelActor *actor, struct Dest *turret);
extern void Turret_Advance(LevelActor *actor, struct Dest *state);
extern void Turret_Setup_DEATH(LevelActor *actor, struct Dest *state);
extern void Turret_Code_DEATH(LevelActor *actor, struct Dest *state);
extern void Turret_DecreaseHealth(LevelActor *actor, struct Dest *state, CDamageInfo *damage);

enum { TURRET = 1036, MODEL = 7, DEFINITION = 3, DIRECTORY_KEY = 100, SHOTS = 200, HEALTH = 50 };
enum { SLOTS = 32, SPAWNER_LIMIT = 3 };
enum { ACTIVATE = 1, DEATH = 64, POOLED = 0x80000, ENDS_AT_ONCE = 0x08000000 };

Shared_World g_world;
CollisionResult *g_collisionCurrentActor;
s32 g_screenImageResourcesEnabled = 1;
s32 g_defaultCameraSurfaceType;
float g_frameElapsedTime;
const char s_animObjectIndexText[18], s_animObjectInfoText[17];
const ActorStateTable g_turretDispatchTable;
float k_turretInitialRange = 1.0f, k_turretStateTimeout = 675.0f;
f32 k_turretInitialSpeeds[2] = {-1.5707965f, -1.5707965f};

static CollisionResult surface = {.point = {1.0f, 2.0f, 3.0f}, .normal = {0.6f, 0.8f, 0.0f}};
static struct CAnimPool *const pool = &g_world.effectPool[0];
static LevelActor shot, host;
static SharedPlayer thrower;
static ActorMotionResource definition;
static int region, locks, silenced;

/* The descriptor names the info pack as its section 0. The info pack holds the 32 byte record, whose last two halves are
 * the definition and the top half of the scale 1.0, and one more section. */
static _Alignas(8) u32 descriptor[] = {1, 12, 84};
static _Alignas(8) u32 info[18] = {2, 16, 48, 72, [11] = (u32)DEFINITION | 0x3F800000U};
static void *handles[2] = {descriptor, info};

int G_CensorsEffect(int kind) { (void)kind; return 0; }
void *Particle_GetEffectResource(void *effect) { Test_Check(effect == &host, "the owner is asked of the host"); return &thrower; }
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) { (void)world; return id == TURRET ? MODEL : -1; }
s32 Scene_GetModelIdAtIndex(void *world, s32 index) { (void)world; (void)index; return TURRET; }
s32 GetDirectoryEntry(void *directory, s32 bank, s32 entry) { (void)directory; (void)bank; return DIRECTORY_KEY + entry; }
void *Scene_GetActorDefinition(void *world, s32 index) { (void)world; return index == DEFINITION ? &definition : NULL; }
f32 Menu_ExpandFloatHighWord(s32 high)
{
    const u32 bits = (u32)high << 16U;
    f32 value;

    memcpy(&value, &bits, sizeof value);
    return value;
}
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale) { *out = (CVector3){in->x * scale, in->y * scale, in->z * scale}; }
void *Cache_RequestResource(s32 heap, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *name, u32 direct)
{
    (void)heap; (void)source; (void)mode; (void)owner; (void)tag; (void)name; (void)direct;
    Test_Check(key == DIRECTORY_KEY + MODEL || (key == DIRECTORY_KEY + MODEL + 12 && size == sizeof info), "only the two packs of the turret are read");
    ++locks;
    return (void *)&handles[key == DIRECTORY_KEY + MODEL ? 0 : 1];
}
void Cache_UnlockResource(void *cache, void *resource) { (void)cache; (void)resource; --locks; }

void Barrel_StopActorLoopingSound(void *actor, void *state) { (void)actor; (void)state; ++silenced; }

/* What draws a turret. Nothing is drawn here. */
void Turret_CalcOrientMtx(LevelActor *owner, struct Dest *rider) { (void)owner; (void)rider; }
void PitchMatrix(void *matrix, f32 angle) { (void)matrix; (void)angle; }
void RollMatrix(void *matrix, f32 angle) { (void)matrix; (void)angle; }

s32 Rumble_TestActorStateBit(void *world, void *actor) { (void)world; (void)actor; return 0; }
void Rumble_SetActorStateBit(Shared_World *world, void *actor, s32 enabled) { (void)world; (void)actor; (void)enabled; }
void Link_DispatchActorLinks(void *actor, s32 mask, void *source) { (void)actor; (void)mask; (void)source; }
s32 Barrel_SpawnFlaggedEffects(void *actor, void *flags, s32 flag, s32 primary, s32 secondary)
{
    (void)actor; (void)flags; (void)flag; (void)primary; (void)secondary;
    return 0;
}
s32 Actor_RequestActorState(void *actor, void *state, s32 action)
{
    Dest *const turret = state;

    if (turret->state != action) {
        turret->state = (s8)action;
        if (action == DEATH) {
            Turret_Setup_DEATH(actor, turret);
        }
    }
    return 1;
}
void Gobjinst_InitializeActor(LevelActor *actor, s32 model, s32 kind, s32 surfaceType, void *record, s32 effect, void *owner,
                              f32 heading, CVector3 position, s32 flags, CVector3 scale, CVector3 velocity)
{
    (void)surfaceType; (void)effect;
    memset(actor, 0, sizeof *actor);
    *actor = (LevelActor){.kind = 1, .modelIndex = (s16)model, .type = (u16)kind, .definition = record, .model = owner, .yaw = heading,
                          .position0 = position, .scale = scale, .position1 = velocity, .flags = (s32)((u32)flags | 0x2100U)};
    actor->behavior.state = -1;
    actor->behavior.health = HEALTH;
    Turret_Construct(actor, &actor->behavior);
}
void Gobjinst_DispatchActorTypeUpdate(LevelActor *actor) { Turret_Setup(actor, &actor->behavior); }

/** Lands a thrown turret and gives the newest actor of the pool. */
static LevelActor *land_turret(void)
{
    const struct Extra extra = {.id = TURRET, .scale = 2.0f};
    ContactEffectStyle params;

    memcpy(&params, &extra, sizeof params);
    Events_SpawnAttachedEffect(&shot, &host, 0, surface.point, params);
    Test_Check(locks == 0, "the packs of the turret are given back");
    return &((SceneActor *)pool->UsedList.head)->actor;
}

/** Lands a thrown turret beside those that stand and gives it. */
static LevelActor *throw_turret(void)
{
    const int before = pool->UsedList.count;
    LevelActor *const turret = land_turret();

    Test_Check(pool->UsedList.count == before + 1, "a turret that lands stands in the world");
    return turret;
}

/** Ends a turret as its death animation does, and checks its slot is free again. */
static void bury(LevelActor *turret, const char *why)
{
    const int before = pool->FreeList.count;

    Test_Check(turret->behavior.state == DEATH, why);
    Turret_Code_DEATH(turret, &turret->behavior);
    Test_Check(pool->FreeList.count == before, "a dying turret stays until its animation ends");
    turret->behavior.busy = 1;
    Turret_Code_DEATH(turret, &turret->behavior);
    Test_Check(pool->FreeList.count == before + 1 && pool->UsedList.count == 0, "a dead turret gives its slot back");
}

static void test_landing(void)
{
    LevelActor *const turret = throw_turret();

    Test_Check(turret->type == TURRET && turret->definition == &definition && turret->model == &region, "it is a turret in the room of the shot");
    Test_Check(turret->position0.x == 1.0f && turret->position0.y == 2.0f && turret->position0.z == 3.0f, "it stands where the shot landed");
    Test_Check(turret->position1.x == 0.0f && turret->position1.y == 0.0f && turret->position1.z == 0.0f, "it does not move");
    Test_Check(turret->scale.x == 2.0f && turret->scale.y == 2.0f && turret->scale.z == 2.0f, "it has its size");
    Test_Check(turret->behavior.animation == &thrower && turret->behavior.tilt.y == 0.8f, "it knows its thrower and the plane it stands on");
    Test_Check(((u32)turret->flags & (u32)POOLED) != 0 && turret->behavior.state == ACTIVATE, "it unfolds");
}

static void test_ends(void)
{
    LevelActor *turret = &((SceneActor *)pool->UsedList.head)->actor;
    CDamageInfo hit = {.m_Hits = HEALTH - 1};

    g_frameElapsedTime = 0.25f;
    for (int tick = 0; (f32)tick * g_frameElapsedTime < k_turretStateTimeout; ++tick) {
        Turret_Advance(turret, &turret->behavior);
    }
    Test_Check(turret->behavior.state == ACTIVATE, "it stands for its whole time");
    Turret_Advance(turret, &turret->behavior);
    bury(turret, "its time runs out");

    turret = throw_turret();
    Test_Check(turret->behavior.actionDuration == SHOTS && turret->behavior.restPitch == 0.0f, "a new one has all its shots and time");
    turret->behavior.actionDuration = 1;
    Turret_Advance(turret, &turret->behavior);
    Test_Check(turret->behavior.state == ACTIVATE, "one shot left keeps it");
    turret->behavior.actionDuration = 0;
    Turret_Advance(turret, &turret->behavior);
    bury(turret, "its shots run out");

    turret = throw_turret();
    Turret_DecreaseHealth(turret, &turret->behavior, &hit);
    Test_Check(turret->behavior.state == ACTIVATE && turret->behavior.health == 1, "a hit hurts it");
    Turret_DecreaseHealth(turret, &turret->behavior, &hit);
    bury(turret, "it is shot");
}

/** Takes slots for the actors of a level spawner, and gives how many it got. */
static int spawn_from_level(s32 *count, int wanted)
{
    int got = 0;

    for (int i = 0; i < wanted; ++i) {
        SceneActor *const slot = Animpool_AcquireSceneEffect(pool, count);

        if (slot != NULL) {
            slot->actor.type = 0;
            ++got;
        }
    }
    return got;
}

/* Fighters throw more turrets than the three actors a small stage lets its spawners have. */
static void test_many(void)
{
    s32 count = 0;

    Ovlgame_InitializeSceneEffectPool(pool);
    g_world.visibilityEnabled = 0;
    for (int i = 0; i < SPAWNER_LIMIT + 1; ++i) {
        throw_turret();
    }
    Test_Check(spawn_from_level(&count, SPAWNER_LIMIT + 1) == SPAWNER_LIMIT && count == SPAWNER_LIMIT,
               "turrets take nothing from the limit of the spawners, which stays");
    throw_turret();
}

/* With every slot taken the oldest turret goes, and no other actor does. */
static void test_full(void)
{
    s32 count = 0;
    LevelActor *oldest, *second;

    Ovlgame_InitializeSceneEffectPool(pool);
    spawn_from_level(&count, 1);
    oldest = throw_turret();
    second = throw_turret();
    while (pool->FreeList.count > 0) {
        throw_turret();
    }
    silenced = 0;
    Test_Check(land_turret() == oldest && silenced == 1, "the oldest turret falls silent and gives its slot");
    Test_Check(land_turret() == second && silenced == 2, "then the next oldest does");
    Test_Check(oldest->behavior.state == ACTIVATE && pool->UsedList.count == SLOTS && count == 1,
               "the new ones unfold and the actor of the spawner stays");

    Ovlgame_InitializeSceneEffectPool(pool);
    g_world.visibilityEnabled = 1;
    Test_Check(spawn_from_level(&count, SLOTS) == SLOTS, "a large stage lets its spawners fill the pool");
    land_turret();
    Test_Check(count == SLOTS + 1 && silenced == 2, "a turret takes no slot of another kind of actor");
}

int main(void)
{
    g_collisionCurrentActor = &surface;
    shot.model = &region;
    g_world.mode = 4;
    Ovlgame_InitializeSceneEffectPool(pool);
    test_landing();
    test_ends();
    test_many();
    test_full();
    puts("thrown_turret: ok");
    return 0;
}
