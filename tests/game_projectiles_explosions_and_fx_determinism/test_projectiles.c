/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ballistic and powered projectile stepping, lifetime and proximity expiry, and target hit checks
 * at odd tick rates. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "SCENE/SCENE_STEP.H"
#include "fxdet_digest.h"

#include <math.h>
#include <string.h>

extern void Com_RngReseed(uint64_t seed);
extern void CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
extern void Particle_UpdateForcesAndMotion(Shared_Particle *particle, f32 frameStep);
extern void Particle_UpdateSystem(EffectSystem *world);
extern void Particle_Update(Shared_Particle *particle, f32 frameStep);
extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void List_RemoveIntrusive(void *list, void *node);
extern void List_PrependIntrusive(void *list, void *node);

enum {
    KIND_PLAIN = 200,
    KIND_PROXIMITY = 87,
    KIND_COLLIDER = 12,
    KIND_SEEKER = 2,
    KIND_HOMING = 298,
    KIND_STICKY = 45
};
enum { FAST_0 = 0x3F80 /* 1.0 */, FAST_8 = 0x4100 /* 8.0 */ };

static const int k_rates[] = {37, 60, 144, 984};

/* An effect pack of one section: the records every particle of these tests refers to. */
static struct {
    u32 sections, offset, end;
    u32 unused;
    struct Shared_ParticleEvents events;
    struct EffectMotion still, powered;
    struct Shared_ParticleSineWave wave;
} pack;

static EffectEntry still_effect, powered_effect;
static SlotPool pool;
static s32 live_count;

static void build_pack(void) {
    const u32 base = offsetof(__typeof__(pack), unused);

    memset(&pack, 0, sizeof pack);
    pack.sections = 1;
    pack.offset = base;
    pack.end = sizeof pack;
    for (int i = 0; i < 14; ++i)
        pack.events.particles[i] = pack.events.effects[i] = pack.events.sounds[i] = 0xFFFF;
    pack.powered.acceleration = FAST_0;
    pack.powered.speedLimit = FAST_8;
    memset(&still_effect, 0, sizeof still_effect);
    still_effect.impactRef = offsetof(__typeof__(pack), events) - base;
    still_effect.physicsRef = offsetof(__typeof__(pack), still) - base;
    still_effect.sineWaveRef = offsetof(__typeof__(pack), wave) - base;
    powered_effect = still_effect;
    powered_effect.physicsRef = offsetof(__typeof__(pack), powered) - base;
    g_world.batchSlotPool.resource = &pack;
}

static uint64_t ballistic(int poison, int rate, f32 drag) {
    ActorMotion motion;
    CCollisionInfo2_t surface;
    uint64_t digest = FXDET_SEED;

    memset(&motion, poison, sizeof motion);
    memset(&surface, poison, sizeof surface);
    surface.GravityAcceleration = -30.0f;
    surface.AirFriction = drag;
    motion.motionSettings = &surface;
    motion.orientationActive = 1;
    motion.candidateIndex = 1;
    motion.end = (CVector3){0.0f, 100.0f, 0.0f};
    motion.orientation = (CVector3){12.0f, 25.0f, -7.0f};
    g_frameElapsedTime = 15.0f / (f32)rate; /* one step of this tick rate at normal game speed */
    for (int step = 0; step < rate; ++step) {
        CCollision_IntegrateGravityAndDrag(&motion, g_frameElapsedTime);
        FXDET_FOLD(&digest, motion.end);
        FXDET_FOLD(&digest, motion.orientation);
    }
    if (drag == 0.0f) {
        /* One second of flight: constant acceleration is integrated exactly, up to rounding. */
        Test_Check(fabsf(motion.end.x - 12.0f) < 0.02f, "a shot keeps its horizontal speed");
        Test_Check(fabsf(motion.end.y - (100.0f + 25.0f - 15.0f)) < 0.05f,
                   "a shot falls by half of gravity");
        Test_Check(fabsf(motion.orientation.y - (25.0f - 30.0f)) < 0.02f,
                   "gravity turns the climb");
    } else {
        Test_Check(motion.end.x > 0.0f && motion.end.x < 11.0f, "drag shortens the flight");
    }
    return digest;
}

static uint64_t ballistic_free(int poison, int rate) {
    return ballistic(poison, rate, 0.0f);
}
static uint64_t ballistic_drag(int poison, int rate) {
    return ballistic(poison, rate, 0.05f);
}

static uint64_t powered(int poison, int rate) {
    Shared_Particle particle;
    uint64_t digest = FXDET_SEED;

    memset(&particle, poison, sizeof particle);
    build_pack();
    particle.desc = &powered_effect;
    particle.direction = (CVector3){0.6f, 0.0f, 0.8f};
    particle.inst.velocity = (CVector3){0.0f, 0.0f, 0.0f};
    particle.time = 0.0f;
    particle.sineAngleX = particle.sineAngleY = 0.0f;
    particle.sineAngleSpeedX = 0.5f;
    particle.sineAngleSpeedY = 0.25f;
    particle.sineAmplitudeX = 2.0f;
    particle.sineAmplitudeY = 1.0f;
    g_frameElapsedTime = 15.0f / (f32)rate;
    for (int step = 0; step < 32; ++step) {
        Particle_UpdateForcesAndMotion(&particle, g_frameElapsedTime);
        FXDET_FOLD(&digest, particle.inst.velocity);
        FXDET_FOLD(&digest, particle.sineAngleX);
        FXDET_FOLD(&digest, particle.sineAngleY);
    }
    const CVector3 v = particle.inst.velocity;
    const f32 along = v.x * particle.direction.x + v.z * particle.direction.z;
    Test_Check(along > 0.0f && sqrtf(v.x * v.x + v.y * v.y + v.z * v.z) < 20.0f,
               "thrust is held near the speed limit");
    return digest;
}

/* Takes a free slot the way the spawner does, and sets every field the steps read. */
static Shared_Particle *spawn(int list, int type, s16 life, CVector3 at) {
    Shared_Particle *p = pool.free.head;

    Test_Check(p != 0, "a free particle");
    List_RemoveIntrusive(&pool.free, p);
    List_PrependIntrusive(&pool.lists[list], p);
    p->list = &pool.lists[list];
    p->groupNext = p->drawLast = NULL;
    p->flags = 0x100;
    p->inst.type = (u16)type;
    p->inst.pos = at;
    p->inst.velocity = p->inst.motionAngles = (CVector3){0, 0, 0};
    p->inst.region = NULL;
    p->inst.instanceFlags = 0;
    p->inst.attached = NULL;
    p->desc = &still_effect;
    p->handle = NULL;
    p->ownerId = &live_count;
    ++live_count;
    p->owner = p->target = p->source = p->effectOwnerId = NULL;
    p->activeSwooshes = 0;
    p->sound = 0;
    p->time = p->frame = 0.0f;
    p->lifetime = 1.0f;
    p->life = life;
    p->size = p->growth = (CVector3){1, 1, 1};
    p->direction = (CVector3){0, 0, 1};
    p->rot = p->rotSpeed = (CVector3){0, 0, 0};
    p->restGate = 0.0f;
    p->collisionFlags = 0;
    p->mode0 = p->mode1 = p->mode2 = 0;
    p->space = 0;
    p->quiver = 0;
    p->alpha = 255.0f;
    p->lastHit = NULL;
    p->sineAngleX = p->sineAngleY = p->sineAngleSpeedX = p->sineAngleSpeedY = 0.0f;
    p->sineAmplitudeX = p->sineAmplitudeY = 0.0f;
    p->bounceReturnEnergy = p->rotationScale = p->airFriction = p->waterFriction = 0.0f;
    p->initialMotion = p->speed = 0.0f;
    p->attachmentPosition = p->prevPos = (CVector3){0, 0, 0};
    return p;
}

static void reset_world(int poison) {
    memset(&pool, poison, sizeof pool);
    build_pack();
    Batch_InitSlotPool(&pool, &pack);
    live_count = 0;
    Com_RngReseed(984); /* a detonating particle draws its roll */
    g_collisionCurrentActor = &g_currentActorInstance;
    memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
    g_gameSession.simFrozen = 0;
    g_world.frozen = 0;
    g_stepVolumeBounds.min = (CVector3){-1000, -1000, -1000};
    g_stepVolumeBounds.max = (CVector3){1000, 1000, 1000};
}

/* Particles of different lives leave the world on the step their time reaches their life, and no
 * earlier. */
static uint64_t lifetime(int poison, int rate) {
    static const s16 lives[] = {3, 15, 30};
    uint64_t digest = FXDET_SEED;
    int expected[3], died[3] = {0, 0, 0};
    Shared_Particle *shots[3];

    reset_world(poison);
    g_frameElapsedTime = 15.0f / (f32)rate;
    for (int i = 0; i < 3; ++i) {
        shots[i] = spawn(i, KIND_PLAIN, lives[i], (CVector3){(f32)i * 100.0f, 0, 0});
        f32 time = 0.0f;
        const f32 step = g_frameElapsedTime * g_particleSimulationTimeScale;
        for (expected[i] = 1; time < (f32)lives[i]; ++expected[i])
            time += step;
    }
    for (int tick = 1; tick <= expected[2]; ++tick) {
        Particle_UpdateSystem(&pool);
        for (int i = 0; i < 3; ++i) {
            if (died[i] == 0 && shots[i]->list == NULL)
                died[i] = tick;
            FXDET_FOLD(&digest, shots[i]->time);
        }
        Fxdet_FoldInt(&digest, pool.free.count);
    }
    for (int i = 0; i < 3; ++i) {
        Test_Check(died[i] == expected[i], "a particle expires when its time reaches its life");
        Fxdet_FoldInt(&digest, died[i]);
    }
    Test_Check(pool.free.count == 128 && live_count == 0, "every slot and owner count comes back");
    return digest;
}

/* A proximity trigger expires the colliding particles within 256 units and leaves the rest. */
static uint64_t proximity(int poison, int distance) {
    uint64_t digest = FXDET_SEED;

    reset_world(poison);
    g_frameElapsedTime = 0.25f;
    Shared_Particle *trigger = spawn(0, KIND_PROXIMITY, 1000, (CVector3){0, 0, 0});
    Shared_Particle *near = spawn(0, KIND_COLLIDER, 1000, (CVector3){(f32)distance, 0, 0});
    Shared_Particle *far = spawn(0, KIND_COLLIDER, 1000, (CVector3){600.0f, 0, 0});
    Particle_UpdateSystem(&pool);
    const int caught = near->life == 1;
    Test_Check(caught == (distance <= 256), "the trigger reaches 256 units and no further");
    Test_Check(far->life == 1000 && trigger->life == 1000,
               "distant particles and the trigger stay");
    Particle_UpdateSystem(&pool);
    Test_Check((near->list == NULL) == caught, "a caught particle is gone on the next step");
    Fxdet_FoldInt(&digest, distance);
    Fxdet_FoldInt(&digest, caught);
    Fxdet_FoldInt(&digest, pool.free.count);
    return digest;
}

/* What a seeking particle does with its target: the case picks the particle type and the target's
 * state. */
static uint64_t target_hit(int poison, int which) {
    static const struct {
        int type;
        s32 target_flags;
        s16 health;
        int detonates, ends;
    } cases[] = {
        {KIND_SEEKER, 0, 100, 1, 0},     /* the target stopped being live: the seeker drops off */
        {KIND_SEEKER, 0x100, 100, 0, 0}, /* a live prop keeps it */
        {KIND_HOMING, 0x100, 0, 1, 1},   /* a dead target ends it */
        {KIND_HOMING, 0x100, 100, 0, 0}, {KIND_STICKY, 0, 100, 1, 1},
        {KIND_STICKY, 0x100, 100, 0, 0},
    };
    static LevelActor target;
    uint64_t digest = FXDET_SEED;

    reset_world(poison);
    g_frameElapsedTime = 0.25f;
    memset(&target, poison, sizeof target);
    target.flags = cases[which].target_flags;
    target.behavior.health = cases[which].health;
    target.behavior.flags = 0;
    Shared_Particle *p = spawn(0, cases[which].type, 1000, (CVector3){10, 0, 10});
    p->flags = (s32)((u32)p->flags | 0x10000U);
    p->target = &target;
    Particle_Update(p, g_frameElapsedTime);
    const int detonates = ((u32)p->flags & 0x40000U) != 0;
    Test_Check(detonates == cases[which].detonates,
               "the target's state decides whether the particle lets go");
    Test_Check((p->life == 1) == cases[which].ends, "only a bounce ends the particle");
    Fxdet_FoldInt(&digest, which);
    Fxdet_FoldInt(&digest, p->flags);
    Fxdet_FoldInt(&digest, p->life);
    FXDET_FOLD(&digest, p->inst.velocity);
    FXDET_FOLD(&digest, p->inst.pos);
    return digest;
}

/* Two players have a shot in the air. The shot of the slowed one spins and plays at a quarter of the pace, the other one
 * keeps its own, and both live as long. */
static void slowed_owner(void) {
    static SharedPlayer players[2];
    Shared_Particle *shots[2];

    reset_world(0);
    g_frameElapsedTime = 0.25f;
    for (int i = 0; i < 2; ++i) {
        players[i].actor.kind = 1;
        players[i].actor.flags = 0x300000;
        players[i].actor.behavior.animation = &players[i];
        shots[i] = spawn(0, KIND_PLAIN, 1000, (CVector3){(f32)i * 100.0f, 0, 0});
        shots[i]->owner = &players[i].actor;
        shots[i]->rotSpeed.x = 1.0f;
    }
    players[0].fxFlags = PLAYER_FX_SLOWMO;
    players[1].fxFlags = PLAYER_FX_HASTE;
    Particle_UpdateSystem(&pool);
    Test_Check(shots[0]->rot.x == 0.0625f, "the shot of a slowed player spins at a quarter of the pace");
    Test_Check(shots[1]->rot.x == 0.25f, "the shot of the other player keeps its pace");
    Test_Check(shots[0]->frame * 4.0f == shots[1]->frame && shots[1]->frame > 0.0f, "and so do its pictures");
    Test_Check(shots[0]->time == 0.25f && shots[1]->time == 0.25f, "both shots age in the time of the world");
    Test_Check(g_frameElapsedTime == 0.25f, "a slowed shot leaves the step of the world alone");
}

int main(void) {
    static const int distances[] = {100, 256, 257, 400};
    static const int hits[] = {0, 1, 2, 3, 4, 5};

    Fxdet_Matrix(ballistic_free, k_rates, 4, "free flight digests");
    Fxdet_Matrix(ballistic_drag, k_rates, 4, "dragged flight digests");
    Fxdet_Matrix(powered, k_rates, 4, "powered flight digests");
    Fxdet_Matrix(lifetime, k_rates, 4, "lifetime digests");
    Fxdet_Matrix(proximity, distances, 4, "proximity digests");
    Fxdet_Matrix(target_hit, hits, 6, "target hit digests");
    slowed_owner();
    puts("fxdet_projectiles: ok");
    return 0;
}
