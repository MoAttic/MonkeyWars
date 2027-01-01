/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The departure flash is effect 1001, which is also an explosion of the Tek Crossbow. As a flash it is a picture alone:
 * it stands where the fighter left, ages out in half a second and sets nothing off. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/DEPARTURE_FLASH.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "test_check.h"

#include <stddef.h>
#include <string.h>

extern void List_InitializeIntrusive(void *list, s32 prevOffset, s32 nextOffset);
extern void List_PrependIntrusive(void *list, void *node);
extern void Particle_UpdateSystem(EffectSystem *world);

enum { EFFECT_1001 = 1001, PARTS = 2, MUTED = 0x200000, LIVE = 0x100, HALF_SECOND_TICKS = 8, NONE = 0xFFFF };

/* An effect pack of one section whose one event record starts a child effect and a sound when a particle ends. */
static struct {
    u32 sections, offset, end;
    struct Shared_ParticleEvents events;
} pack;

static struct EffectEntry explosion;
static int sounds, children, spawns;
static s32 spawn_kind, spawn_flags;

uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)cue;
    (void)position;
    (void)owner;
    ++sounds;
    return 1;
}

void Particle_SpawnChildEffect(void *particle, s32 model, s32 spawnMode, s32 flags) {
    (void)particle;
    (void)model;
    (void)spawnMode;
    (void)flags;
    ++children;
}

static Shared_Particle *add_particle(EffectSystem *sys, int slot, s32 *refCount) {
    Shared_Particle *particle = &sys->effects[slot];
    memset(particle, 0, sizeof *particle);
    particle->flags = LIVE;
    particle->inst.type = EFFECT_1001;
    particle->desc = &explosion;
    particle->life = 2;
    particle->time = -3.0f;
    particle->ownerId = refCount;
    if (refCount != NULL) {
        ++*refCount;
    }
    particle->list = &sys->lists[0];
    List_PrependIntrusive(&sys->lists[0], particle);
    sys->last = particle;
    return particle;
}

/* Stands in for the spawner, which needs the textures of a cartridge: it starts the parts of one effect. */
s32 Particle_SpawnEffectGroup(EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget, s32 kind,
                              CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim,
                              s32 requestedMode, s32 spawnFlags) {
    ++spawns;
    spawn_kind = kind;
    spawn_flags = spawnFlags;
    Test_Check(owner == NULL && source != NULL, "the flash belongs to a place and to nobody");
    for (int i = 0; i < PARTS; i++) {
        add_particle(sys, i, refCount);
    }
    return PARTS;
}

static void reset_world(void) {
    EffectSystem *sys = &g_world.batchSlotPool;
    memset(sys, 0, sizeof *sys);
    List_InitializeIntrusive(&sys->free, offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    List_InitializeIntrusive(&sys->groups, offsetof(Shared_Particle, drawLast), offsetof(Shared_Particle, groupNext));
    for (int i = 0; i < 3; i++) {
        List_InitializeIntrusive(&sys->lists[i], offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    }
    pack.sections = 1;
    pack.offset = offsetof(typeof(pack), events);
    pack.end = sizeof pack;
    for (int i = 0; i < 14; i++) {
        pack.events.effects[i] = NONE;
        pack.events.particles[i] = 7;
        pack.events.sounds[i] = 9;
    }
    sys->resource = &pack;
    g_gameSession.simFrozen = 0;
    g_world.frozen = 0;
    g_frameElapsedTime = 1.0f;
    g_particleSimulationTimeScale = 1.0f;
    sounds = children = spawns = 0;
}

static void test_ending_explosion_sets_off_its_events(void) {
    reset_world();
    Shared_Particle *particle = add_particle(&g_world.batchSlotPool, 0, NULL);
    particle->time = (f32)particle->life;
    Particle_UpdateSystem(&g_world.batchSlotPool);
    Test_Check(children == 1 && sounds == 1, "an explosion that ends starts its child and its sound");
}

static void test_flash_is_a_picture_alone(void) {
    reset_world();
    EffectSystem *sys = &g_world.batchSlotPool;
    const CVector3 at = {10.0f, 120.0f, -40.0f};

    Particle_SpawnDepartureFlash(at, 180.0f);
    Test_Check(spawns == 1 && spawn_kind == EFFECT_1001, "the flash is effect 1001");
    Test_Check((spawn_flags & MUTED) != 0, "the effect starts without its own sound");
    for (int i = 0; i < PARTS; i++) {
        const Shared_Particle *particle = &sys->effects[i];
        Test_Check(particle->inst.pos.x == at.x && particle->inst.pos.y == at.y && particle->inst.pos.z == at.z,
                   "every part stands where the fighter left");
        Test_Check(particle->size.x == 180.0f && particle->size.y == 180.0f, "every part has the size asked for");
        Test_Check(!World_EffectHurts(particle->inst.type), "no part counts as an effect that hurts");
    }

    for (int tick = 1; tick < HALF_SECOND_TICKS; tick++) {
        Particle_UpdateSystem(sys);
        Test_Check(sys->lists[0].head != NULL && sys->effects[0].frame == (f32)tick,
                   "the flash plays one frame each tick for half a second");
    }
    Particle_UpdateSystem(sys);
    Test_Check(sys->lists[0].head == NULL, "the flash ends after half a second");
    Test_Check(children == 0 && sounds == 0, "an ending flash sets nothing off");
}

int main(void) {
    test_ending_explosion_sets_off_its_events();
    test_flash_is_a_picture_alone();
    puts("departure_flash: ok");
    return 0;
}
