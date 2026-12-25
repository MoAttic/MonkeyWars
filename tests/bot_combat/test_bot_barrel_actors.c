/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stopping the loop of an actor with no voices of its own leaves the other sounds playing, and an effect of an actor of
 * an unknown kind starts from a defined place. The real functions run over calls the test records. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "PORT/GAME_AUDIO.H"
#include "test_check.h"

#include <string.h>

extern void Barrel_StopActorLoopingSound(void *actor, void *state);
extern void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused);

Shared_World g_world;
f32 k_barrelEffectQuaternionValues[2] = {0.0f, 1.0f};

static int ownerStops, voiceStops, spawns;
static intptr_t stoppedOwner;
static CVector3 spawnedAt;
static CQuatern spawnedRotation;

void G_SoundStopOwner(intptr_t owner) { ++ownerStops; stoppedOwner = owner; }
void G_SoundStop(uint32_t voice) { (void)voice; ++voiceStops; }

void InstHdr_CopyActorPositionAndModel(void *actor, Triple input, Triple *output, void **room, s32 a, s32 b) {
    (void)actor; (void)a; (void)b;
    *output = input;
    *room = 0;
}
CQuatern Gobjinst_BuildActorAimQuaternion(LevelActor *actor) { (void)actor; return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f}; }
s32 Gobjinst_GetModelRenderMode(LevelActor *actor) { (void)actor; return 0; }
CQuatern Simpinst_BuildGroundRotation(LevelActor *actor) { (void)actor; return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f}; }
s32 Particle_SpawnEffectGroup(struct EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget,
                              s32 kind, CVector3 velocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 mode, s32 flags) {
    (void)sys; (void)source; (void)owner; (void)refCount; (void)followTarget; (void)kind; (void)pos; (void)aim; (void)mode;
    (void)flags;
    ++spawns;
    spawnedAt = velocity;
    spawnedRotation = rotation;
    return 0;
}

/** Stops the loop of an actor of one kind that holds one voice. */
static void stop(LevelActor *actor, u8 kind) {
    memset(actor, 0, sizeof *actor);
    actor->kind = kind;
    actor->behavior.sound = 7;
    ownerStops = voiceStops = 0;
    Barrel_StopActorLoopingSound(actor, &actor->behavior);
    Test_Check(voiceStops == 1 && actor->behavior.sound == 0, "the stored voice stops");
}

int main(void) {
    static LevelActor actor;
    stop(&actor, 1);
    Test_Check(ownerStops == 1 && stoppedOwner == (intptr_t)&actor, "an actor stops its own voices");
    stop(&actor, 3);
    Test_Check(ownerStops == 0, "an actor with no voices of its own stops no shared owner");

    memset(&actor, 0, sizeof actor);
    actor.kind = 9;
    Barrel_SpawnActorEffect(&actor, 81, (Triple){0, 0, 0}, 0);
    Test_Check(spawns == 1 && spawnedRotation.w == 1.0f && spawnedRotation.x == 0.0f, "an unknown kind has no rotation");
    Test_Check(spawnedAt.x == 0.0f && spawnedAt.y == 0.0f && spawnedAt.z == 0.0f, "and no velocity of its own");
    puts("bot_barrel_actors: ok");
    return 0;
}
