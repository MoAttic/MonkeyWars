/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The particle system run twice over from a poisoned pool: waves of spawns, their expiry and
 * removal with the dynamic lights and owner counts they hold, and the typed, accelerated and sine
 * motion of a single particle. */
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "SYSTEM/LIST.H"
#include "determinism.h"

extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *lights);
extern void *Gdynlight_AllocateLightNode(void *lists, void *description);
extern void Particle_UpdateSystem(EffectSystem *world);
extern void Particle_UpdateTypedMotion(Shared_Particle *particle, f32 frameStep);
extern void Particle_UpdateTargetedAcceleration(Shared_Particle *particle, f32 frameStep);
extern void Particle_UpdateSineMotion(void *particle, f32 amplitudeScale, f32 frameStep);

enum { WAVES = 12, SPAWNS = 24, TICKS = 96, NO_EVENT = 0xFFFF, MOTIONS = 2 };

static struct {
    u32 count, offset, total;
    struct {
        struct Shared_ParticleEvents events;
        BallisticParams ballistic;
        AccelSteeringParams accel;
        struct Shared_ParticleSineWave sine;
    } data;
} pack;

static EffectEntry motions[MOTIONS];
static s32 ownerCounts[SPAWNS];

static void build_pack(void) {
    memset(&pack, 0, sizeof pack);
    pack.count = 1;
    pack.offset = offsetof(typeof(pack), data);
    pack.total = sizeof pack;
    for (int i = 0; i < 14; ++i) {
        pack.data.events.particles[i] = NO_EVENT;
        pack.data.events.effects[i] = NO_EVENT;
        pack.data.events.sounds[i] = NO_EVENT;
    }
    pack.data.ballistic.motionSpeedHi = 0x3F00; /* 0.5 */
    pack.data.ballistic.speedLimitHi = 0x4240;  /* 48 */
    pack.data.accel.accel = 0xBF00;             /* -0.5 */
    pack.data.accel.limit = 0x3F80;             /* 1 */
    pack.data.sine.fadeInFrames = 30;
    for (int i = 0; i < MOTIONS; ++i) {
        motions[i].impactRef = offsetof(typeof(pack.data), events);
        motions[i].physicsRef =
            i == 0 ? offsetof(typeof(pack.data), ballistic) : offsetof(typeof(pack.data), accel);
        motions[i].sineWaveRef = offsetof(typeof(pack.data), sine);
    }
}

static void reset(const DetRun *run) {
    memset(&g_world.batchSlotPool, run->poison, sizeof g_world.batchSlotPool);
    memset(&g_world.resources.dynamicLightPool, run->poison,
           sizeof g_world.resources.dynamicLightPool);
    memset(ownerCounts, 0, sizeof ownerCounts);
    memset(&g_cameraVolumeBounds, 0, sizeof g_cameraVolumeBounds);
    g_gameSession.simFrozen = 0;
    g_world.frozen = 0;
    g_world.kind1Count = 0;
    g_transientPlayerList = 0;
    g_frameElapsedTime = Det_Step(run);
    g_particleSimulationTimeScale = 1.0f;
    Batch_InitSlotPool(&g_world.batchSlotPool, &pack);
    Ovlgame_InitializeDynamicLightPool(&g_world.resources.dynamicLightPool);
}

/** Fills what a spawner sets of a particle and the update and release read. */
static void place(const DetRun *run, Shared_Particle *p, int i) {
    static const u16 types[] = {2, 87, 34, 12};
    p->inst.type = types[i % 4];
    p->inst.pos =
        (CVector3){(f32)(run->width % 101u) * (f32)i, (f32)(run->height % 97u), (f32)(i * 16)};
    p->inst.region = 0;
    p->desc = &motions[0];
    p->owner = 0;
    p->ownerId = &ownerCounts[i];
    ++ownerCounts[i];
    p->target = 0;
    p->handle = 0;
    p->sound = 0;
    p->activeSwooshes = 0;
    p->mode0 = p->mode1 = p->mode2 = 0;
    p->time = (f32)i * Det_Step(run);
    p->life = (s16)(i * 3);
    p->alpha = 1.0f;
    /* Live and drawn. Every third one stays when it ends, every fifth one ends at once. */
    p->flags = (s32)(0x01000100u | (i % 3 == 0 ? 0x800u : 0u) | (i % 5 == 0 ? 0x1000u : 0u));
}

static long long slot_of(const Shared_Particle *p) {
    return p == 0 ? -1 : p - g_world.batchSlotPool.effects;
}

static void add_lists(Digest *digest) {
    const EffectSystem *system = &g_world.batchSlotPool;
    for (int list = 0; list < 3; ++list) {
        for (const Shared_Particle *p = system->lists[list].head; p != 0; p = p->next) {
            Det_Int(digest, slot_of(p));
            DET_ADD(digest, p->flags);
            DET_ADD(digest, p->life);
            DET_ADD(digest, p->time);
        }
        Det_Int(digest, system->lists[list].count);
    }
    for (const Shared_Particle *p = system->groups.head; p != 0; p = p->groupNext) {
        Det_Int(digest, slot_of(p));
    }
    for (const Shared_Particle *p = system->free.head; p != 0; p = p->next) {
        Det_Int(digest, slot_of(p));
    }
    Det_Int(digest, system->free.count);
    Det_Int(digest, system->groups.count);
    Det_Int(digest, g_world.resources.dynamicLightPool.m_ActiveList.count);
    Det_Int(digest, g_world.resources.dynamicLightPool.m_FreeList.count);
    DET_ADD(digest, ownerCounts);
}

static void lifecycle(const DetRun *run, Digest *digest) {
    EffectSystem *system = &g_world.batchSlotPool;

    reset(run);
    for (int wave = 0; wave < WAVES; ++wave) {
        for (int i = 0; i < SPAWNS; ++i) {
            Shared_Particle *p = system->free.head;
            if (p == 0) {
                break;
            }
            IntrusiveList *list = &system->lists[(i + wave) % 3];
            List_RemoveIntrusive(&system->free, p);
            List_PrependIntrusive(list, p);
            p->list = list;
            place(run, p, i);
            if (i % 4 == 0) {
                p->handle = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, 0);
            }
            List_PrependIntrusive(&system->groups, p);
        }
        Particle_UpdateSystem(system);
        add_lists(digest);
    }
}

static void motion(const DetRun *run, Digest *digest) {
    reset(run);
    for (int kind = 0; kind < 3; ++kind) {
        Shared_Particle *p = &g_world.batchSlotPool.effects[kind];
        p->inst.type = 2;
        p->inst.pos = (CVector3){(f32)run->width, (f32)run->height, 1.0f};
        p->inst.velocity = (CVector3){(f32)(run->width % 29u), 2.0f, -(f32)(run->height % 31u)};
        p->direction = (CVector3){0.6f, 0.0f, 0.8f};
        p->desc = &motions[kind == 1 ? 1 : 0];
        p->target = 0;
        p->flags = 0;
        p->time = 0.0f;
        p->sineAngleX = 0.25f;
        p->sineAngleY = 0.5f;
        p->sineAngleSpeedX = 0.125f;
        p->sineAngleSpeedY = -0.25f;
        p->sineAmplitudeX = kind == 2 ? -1.0f : 8.0f;
        p->sineAmplitudeY = kind == 2 ? -1.0f : 4.0f;
        for (int tick = 0; tick < TICKS; ++tick) {
            if (kind == 0) {
                Particle_UpdateTypedMotion(p, g_frameElapsedTime);
            } else if (kind == 1) {
                Particle_UpdateTargetedAcceleration(p, g_frameElapsedTime);
            } else {
                Particle_UpdateSineMotion(p, 0.5f, g_frameElapsedTime);
            }
            p->inst.pos.x += p->inst.velocity.x * g_frameElapsedTime;
            p->inst.pos.y += p->inst.velocity.y * g_frameElapsedTime;
            p->inst.pos.z += p->inst.velocity.z * g_frameElapsedTime;
            p->time += g_frameElapsedTime;
            DET_ADD(digest, p->inst.pos);
            DET_ADD(digest, p->inst.velocity);
            DET_ADD(digest, p->sineAngleX);
            DET_ADD(digest, p->sineAngleY);
        }
    }
}

int main(void) {
    build_pack();
    Det_Check("particle lifecycle", lifecycle);
    Det_Check("particle motion", motion);
    puts("determinism particles: ok");
    return 0;
}
