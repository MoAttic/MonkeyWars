/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sky layers that fade in, scroll, wrap and are released, and particles that wobble, age and
 * expire. The particle step of the system is real; the body update it calls is a seam that runs the
 * real sine motion and moves the particle. */
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "SCENE/SCENE_STEP.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "determinism.h"
#include <stddef.h>
#include <stdio.h>

extern void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host);
extern void Particle_UpdateSineMotion(void *particle, f32 amplitudeScale, f32 frameStep);

float g_skyRotorSpinScale = 1.0f;
float g_planeParallelSegmentFraction = -1.0f;
float g_particleSineMotionAmplitude = 1.0f, g_particleSineMotionOffsetY = 1.0f,
      g_particleSineMotionTargetY = 1.0f;
float g_particleSimulationTimeScale = 1.0f, g_particleLightColorFadeScale = 1.0f;
float g_particleLightMovementDistanceSquared = 100.0f;

static Shared_ReactionFlags s_surface;

enum { FIRST_LOOP = 100 };
static CVector3 s_heardAt[64]; /* where the loop of each particle was last moved to */

void G_SoundMove(uint32_t voice, CVector3 position) {
    if (voice >= FIRST_LOOP && voice < FIRST_LOOP + sizeof s_heardAt / sizeof s_heardAt[0]) {
        s_heardAt[voice - FIRST_LOOP] = position;
    }
}

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return (const Shared_Surface *)&s_surface;
}

f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)node;
    return x * 0.01f + z * 0.02f;
}

void Textload_LocateTextureResource(s32 *texture, s32 section) {
    texture[0] = section;
    texture[1] = section + 1;
}

void Particle_Update(void *storage, f32 frameStep) {
    Shared_Particle *particle = storage;
    Particle_UpdateSineMotion(particle, 1.0f, frameStep);
    particle->inst.pos.x += particle->inst.velocity.x * frameStep;
    particle->inst.pos.y += particle->inst.velocity.y * frameStep;
    particle->inst.pos.z += particle->inst.velocity.z * frameStep;
}

void Particle_FinishActorEffects(void *particle) {
    (void)particle;
    g_seamCalls++;
}
void Particle_UpdateMatrix(void *particle) {
    (void)particle;
}
void Fx_DetachParticleSwooshes(void *scene, void *particle) {
    (void)scene;
    (void)particle;
}
struct RibbonWorld g_actorParticleScene;

void Particle_SpawnChildEffect(void *particle, s32 type, s32 space, s32 count) {
    (void)particle;
    digest_int(g_seamDigest, type);
    digest_int(g_seamDigest, space);
    digest_int(g_seamDigest, count);
}

enum { LAYERS = 3, PARTICLES = 24 };

static void sky(Run run, uint64_t *hash) {
    static Scene scene;
    static GameplayCamera host;
    static CROMSkyLayer layers[LAYERS];
    static u16 floor;
    memset(&scene, run.poison, sizeof scene);
    memset(&host, run.poison, sizeof host);
    memset(layers, 0, sizeof layers);
    for (int i = 0; i < LAYERS; i++) {
        layers[i].texture = (s16)(i + 1);
        layers[i].spinRate = (run.variant ? 90.0f : 60.0f) * (float)(i + 1);
        layers[i].phaseRate = 0.25f * (float)(i + 1);
        layers[i].baseSpeed = 100.0f * (float)i;
        layers[i].throttleRate = 0.2f;
        layers[i].hostScale = 0.5f;
        layers[i].flags = (u8)i;
    }
    List_InitializeIntrusive(&scene.freeObjects, offsetof(struct SkyLayerRuntimeView, prev),
                             offsetof(struct SkyLayerRuntimeView, next));
    List_InitializeIntrusive(&scene.active, offsetof(struct SkyLayerRuntimeView, prev),
                             offsetof(struct SkyLayerRuntimeView, next));
    for (int i = 0; i < 4; i++)
        List_AppendIntrusive(&scene.freeObjects, &scene.entries[i]);
    scene.effectMask = 0;
    g_world.resources.skyLayerEntries = layers;
    g_world.resources.skyLayerCount = LAYERS;
    host.floorPoly = &floor;
    host.floorSampleX = 100.0f;
    host.floorSampleZ = 200.0f;
    host.position = (CVector3){0.0f, 50.0f, 0.0f};
    host.corners[0] = (CVector3){0.0f, 10.0f, 0.0f};
    host.bobSuppressed = 0;
    memset(&s_surface, 0, sizeof s_surface);
    s_surface.height = 80.0f;
    g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;

    int released = 0;
    float furthest = 0.0f, last = 0.0f;
    int wrapped = 0;
    for (int frame = 0; frame < run.hz * 8; frame++) {
        /* All layers for half the run, then none but the first. */
        s_surface.mask = frame < run.hz * 4 ? (u16)7 : (u16)8;
        s_surface.flags = (u32)(frame / run.hz) & 1u;
        Sky_UpdateSceneEffects(&scene, &host);
        digest_int(hash, scene.effectMask);
        digest_int(hash, scene.active.count);
        for (struct SkyLayerRuntimeView *layer = scene.active.head; layer; layer = layer->next) {
            digest_int(hash, layer->mask);
            digest_float(hash, layer->offsetS);
            digest_float(hash, layer->offsetT);
            digest_float(hash, layer->throttle);
            digest_float(hash, layer->phase);
            digest_float(hash, layer->depth);
            Test_Check(layer->offsetS <= 20480.0f && layer->offsetT <= 20480.0f,
                       "the scroll stays in its period");
            if (layer->mask == 4) {
                wrapped += layer->offsetT < last;
                last = layer->offsetT;
            }
            furthest = layer->offsetT > furthest ? layer->offsetT : furthest;
        }
        released += scene.effectMask == 0;
    }
    Test_Check(furthest > 0.0f && wrapped > 0 && released > 0,
               "the layers scroll, wrap and are released");
}

static void particles(Run run, uint64_t *hash) {
    static EffectSystem *const world = &g_world.batchSlotPool;
    static struct {
        struct Shared_ParticleEvents events;
        struct Shared_ParticleSineWave wave;
    } pack;
    static PackTable table;
    static EffectEntry effect;
    static s32 owned;

    memset(&pack, 0, sizeof pack);
    for (int i = 0; i < 14; i++) {
        pack.events.particles[i] = 5;
        pack.events.effects[i] = 0xFFFF;
        pack.events.sounds[i] = 0xFFFF;
    }
    pack.wave.fadeInFrames = 6;
    table = (PackTable){.count = 1, .item = {&pack}};
    memset(&effect, 0, sizeof effect);
    effect.impactRef = (u32)offsetof(__typeof__(pack), events);
    effect.sineWaveRef = (u32)offsetof(__typeof__(pack), wave);

    g_world.kind1Count = 0;
    g_transientPlayerList = nullptr;
    world->resource = &table;
    List_InitializeIntrusive(&world->free, offsetof(Shared_Particle, last),
                             offsetof(Shared_Particle, next));
    List_InitializeIntrusive(&world->groups, offsetof(Shared_Particle, drawLast),
                             offsetof(Shared_Particle, groupNext));
    for (int i = 0; i < 3; i++)
        List_InitializeIntrusive(&world->lists[i], offsetof(Shared_Particle, last),
                                 offsetof(Shared_Particle, next));
    owned = PARTICLES;
    for (int i = 0; i < PARTICLES; i++) {
        Shared_Particle *p = &world->effects[i];
        p->flags = 0x100;
        p->desc = &effect;
        p->inst.type = (u16)(i % 8 == 0 ? 87 : i % 8 == 1 ? 34 : 2);
        p->inst.pos = (CVector3){(float)i * 7.0f, 1.0f, (float)(i % 5)};
        p->inst.velocity = (CVector3){0.5f, (float)(i % 3), -0.25f * (float)run.variant};
        p->direction = (CVector3){1.0f, 0.0f, 0.0f};
        p->sineAngleX = 0.1f * (float)i;
        p->sineAngleY = 0.2f * (float)i;
        p->sineAngleSpeedX = 0.5f;
        p->sineAngleSpeedY = 0.25f;
        p->sineAmplitudeX = i % 2 != 0 ? 1.5f : -1.0f;
        p->sineAmplitudeY = (i / 2) % 2 != 0 ? 0.75f : -1.0f;
        p->time = 0.0f;
        p->life = (s16)(4 + i % 11 * 3);
        p->space = 0;
        p->handle = nullptr;
        p->ownerId = &owned;
        p->owner = nullptr;
        p->activeSwooshes = 0;
        p->sound = (uint32_t)(FIRST_LOOP + i);
        p->alpha = 1.0f;
        p->list = &world->lists[i % 3];
        List_AppendIntrusive(&world->lists[i % 3], p);
    }
    g_stepVolumeBounds.min = (CVector3){-10000.0f, -10000.0f, -10000.0f};
    g_stepVolumeBounds.max = (CVector3){10000.0f, 10000.0f, 10000.0f};

    for (int frame = 0; frame < run.hz * 4; frame++) {
        g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;
        Particle_UpdateSystem(world);
        digest_int(hash, world->free.count);
        for (int l = 0; l < 3; l++) {
            for (Shared_Particle *p = world->lists[l].head; p; p = p->next) {
                const CVector3 heard = s_heardAt[p->sound - FIRST_LOOP];
                Test_Check(heard.x == p->inst.pos.x && heard.y == p->inst.pos.y && heard.z == p->inst.pos.z,
                           "the loop of a particle flies with it");
                digest_float(hash, p->time);
                digest_int(hash, p->life);
                DIGEST(hash, p->inst.pos);
                DIGEST(hash, p->inst.velocity);
                digest_float(hash, p->sineAngleX);
                digest_float(hash, p->sineAngleY);
            }
        }
    }
    Test_Check(world->free.count == PARTICLES && owned == 0, "every particle expires and is freed");
}

uint64_t scene_particles(Run run) {
    uint64_t hash = UINT64_C(0xCBF29CE484222325);
    g_seamDigest = &hash;
    sky(run, &hash);
    particles(run, &hash);
    return hash;
}
