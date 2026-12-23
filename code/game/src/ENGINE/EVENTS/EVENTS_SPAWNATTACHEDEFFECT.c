#include "PORT/GAME_AUDIO.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/WORLD.H"
#include "include_asm.h"
#include "RENDER/RANGENODE.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/EFFECT_SPAWN_VIEWS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"

/* Spawns an effect of the given kind for an object through Animpool_SpawnAnimationObject at the object's position with its velocity (none when the object is inactive) and a uniform scale; kind 0x40C instead starts at the camera with no velocity and, once spawned, follows the camera's target through Particle_GetEffectResource, and kinds 0x474 to 0x477 attach to the host's partner effect for active flagged hosts, otherwise the effect is started through Animpool_ReleaseSceneEffect. */

#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"

extern void *Particle_GetEffectResource(void *host);

extern s32 Animpool_ReleaseSceneEffect(void *effect);

/* Forwards a position read from an object to SpawnModelEffect on the global g_modelEffectPool with a zero offset and a zero trailing weight, returning its result. Adapted from Scene_SpawnUnrotatedEffect with the base argument, the source vector, the trailing arguments passed as a by-value struct and the return value changed. */









/* The callee takes both vectors as CVector3, in XMM registers. The Triples hold the same three words. */
extern void *SpawnModelEffect(void *, void *, s32, CVector3, CVector3, s32, f32);
#define SpawnModelEffect(a, b, c, rotation, position, owner, lifetime) \
    SpawnModelEffect(a, b, c, *(CVector3 *)&(rotation), *(CVector3 *)&(position), owner, lifetime)
#line 33
#include "PORT/CENSORED_EFFECTS.H"

_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnAttachedEffect payload has the size of the handler payload");
void Events_SpawnAttachedEffect(void *sourceArg, void *hostArg, s32 unused, CVector3 position, ContactEffectStyle spawnParamsBits) {
    EffectSpawnSourceView * source = sourceArg;
    LevelActor * host = hostArg;
    Extra spawnParams;
    __builtin_memcpy(&spawnParams, &spawnParamsBits, sizeof spawnParams);
    Spawn spawn;
    Vec3f scale;
    Vec3f velocity;
    EffectEventsSpawnAttachedEffect *effect;
    void *storage;
    SharedPlayer *partner;

    spawn.position = position;
    spawn.kind = spawnParams.id;
    spawn.size = spawnParams.scale;

#if defined(VERSION_DE)
    if (Censored_IsAttachedEffect(spawn.kind)) {
        return;
    }
#endif
    if (source->active == 0) {
        velocity.x = 0;
        velocity.y = 0;
        velocity.z = 0;
    } else {
        velocity = source->velocity;
    }
    spawn.position = source->position;
    scale.x = spawn.size;
    scale.y = spawn.size;
    scale.z = spawn.size;
    if (spawn.kind == 1036) {
        spawn.position = g_collisionCurrentActor->point;
        velocity.x = 0;
        velocity.y = 0;
        velocity.z = 0;
    }
    storage = Animpool_SpawnAnimationObject(&g_world.effectPool[0], spawn.kind, source->id, spawn.position, 0.0f, velocity, scale, 0);
    effect = storage;
    if (effect == 0) {
        return;
    }
    if (spawn.kind == 1036) {
        effect->target = Particle_GetEffectResource(host);
        effect->offset.x = g_collisionCurrentActor->normal.x;
        effect->offset.y = g_collisionCurrentActor->normal.y;
        effect->offset.z = g_collisionCurrentActor->normal.z;
    } else if ((unsigned)(spawn.kind - 1140) < 4) {
        if (host->kind == 1 && (host->flags & 0x300000)) {
            partner = ((SharedPlayer *)(host->behavior.animation));
            if (partner != 0) {
                partner->attachedEffect = effect;
#line 85
                effect->scale = partner->actor.yaw;
            }
        } else {
            Animpool_ReleaseSceneEffect(effect);
        }
    }
}

_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnPositionedEffect payload has the size of the handler payload");
void Events_SpawnPositionedEffect(void *unused0, void *targetActorArg, s32 unused2, CVector3 unused3, ContactEffectStyle effectParamsBits) {
    BarrelTrackActorView *targetActor = targetActorArg;
    Extra effectParams;
    __builtin_memcpy(&effectParams, &effectParamsBits, sizeof effectParams);
    CVector3 scale;
    Triple zero;

    zero.x = 0;
    zero.y = 0;
    zero.z = 0;
    scale.x = effectParams.scale;
    scale.y = effectParams.scale;
    scale.z = effectParams.scale;
    (void)((uintptr_t)(SpawnModelEffect(&g_world.system11778, 0, effectParams.id, zero, targetActor->vec, 0, 0.0f)));
#line 104
}

typedef struct SoundDefinition { s32 kind; } SoundDefinition;
extern f32 k_positionedSoundDefaultGain;
extern f32 k_positionedSoundAlternateGain;
extern s32 InstHdr_GetActorMotionIndex(void *);

void Events_PlayTeamEffect(void *actorArg, void *sourceArg, s32 unused,
                     CVector3 position, EventCounterParameters params) {
    f32 gain = k_positionedSoundDefaultGain;
    intptr_t owner = -1;
    u8 kind;
    (void)unused;
    if (g_gameSession.clockPaused == 0 && actorArg != 0 && sourceArg != 0 &&
        InstHdr_GetActorMotionIndex(actorArg) == params.team) {
        kind = *(const u8 *)sourceArg;
        switch (kind) {
        case 0:
            owner = (intptr_t)((Shared_Particle *)sourceArg)->ownerId;
            break;
        case 1: {
            LevelActor *actor = actorArg;
            if (actor->definition != 0 && ((SoundDefinition *)(actor->definition))->kind == 1) {
                if (g_gameSettings.flags & 0x40) {
                    gain = k_positionedSoundAlternateGain;
                }
                if (g_gameSettings.flags & 0x20) {
                    gain = k_nearbyPlayerBlastConstants[0];
                }
            }
            break;
        }
        }
        G_SoundAtGain(params.value, position, owner, gain);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
