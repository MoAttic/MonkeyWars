#include "PORT/STORAGE_VIEW.H"
#include "COMMON/BOX_CONTACT.H"
#include "include_asm.h"
#include "RENDER/RANGENODE.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/EFFECT_SPAWN_VIEWS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "T2SOUNDELEMENT/T2SOUNDELEMENT.H"

/* Spawns an effect of the given kind for an object through Animpool_SpawnAnimationObject at the object's position with its velocity (none when the object is inactive) and a uniform scale; kind 0x40C instead starts at the camera with no velocity and, once spawned, follows the camera's target through Particle_GetEffectResource, and kinds 0x474 to 0x477 attach to the host's partner effect for active flagged hosts, otherwise the effect is started through Animpool_ReleaseSceneEffect. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 15
extern GUEST_PTR_FIELD(void *) g_collisionCurrentActor;
#define g_collisionCurrentActor STORAGE_VIEW(g_collisionCurrentActor, CameraEventsSpawnAttachedEffect *)
#endif

extern s32 Particle_GetEffectResource(void *host);

extern s32 Animpool_ReleaseSceneEffect(void *effect);

/* Forwards a position read from an object to SetN64_SpawnModelEffect on the global g_modelEffectPool with a zero offset and a zero trailing weight, returning its result. Adapted from Scene_SpawnUnrotatedEffect with the base argument, the source vector, the trailing arguments passed as a by-value struct and the return value changed. */









/* The callee takes both vectors as CVector3, in XMM registers. The Triples hold the same three words. */
extern void *SetN64_SpawnModelEffect(void *, void *, s32, CVector3, CVector3, s32, f32);
#define SetN64_SpawnModelEffect(a, b, c, rotation, position, owner, lifetime) \
    SetN64_SpawnModelEffect(a, b, c, *(CVector3 *)&(rotation), *(CVector3 *)&(position), owner, lifetime)
#line 33
#include "PORT/CENSORED_EFFECTS.H"
extern int censored_models_active(void);

#if __SIZEOF_POINTER__ > 4
_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnAttachedEffect payload has the size of the handler payload");
void Events_SpawnAttachedEffect(void *sourceArg, void *hostArg, s32 unused, CVector3 position, ContactEffectStyle spawnParamsBits) {
    EffectSpawnSourceView * source = sourceArg;
    Shared_ParticleOwner * host = hostArg;
    Extra spawnParams;
    __builtin_memcpy(&spawnParams, &spawnParamsBits, sizeof spawnParams);
    Spawn spawn;
#else
void Events_SpawnAttachedEffect(EffectSpawnSourceView *source, Shared_ParticleOwner *host, s32 unused, Spawn spawn) {
#endif
    Vec3f scale;
    Vec3f velocity;
    EffectEventsSpawnAttachedEffect *effect;
    void *storage;
    EffectEventsSpawnAttachedEffect *partner;

#if __SIZEOF_POINTER__ > 4
    spawn.position = position;
    spawn.kind = spawnParams.id;
    spawn.size = spawnParams.scale;
#endif

#if defined(VERSION_DE)
    if (Censored_IsAttachedEffect(spawn.kind)) {
        return;
    }
#endif
    if (Censored_IsAttachedEffect(spawn.kind) && censored_models_active()) {
        return;
    }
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
#if __SIZEOF_POINTER__ > 4
        spawn.position = GUEST_GET(g_collisionCurrentActor, CameraEventsSpawnAttachedEffect *)->position;
#else
#line 65
        spawn.position = g_collisionCurrentActor->position;
#endif
        velocity.x = 0;
        velocity.y = 0;
        velocity.z = 0;
    }
    storage = Animpool_SpawnAnimationObject(&g_sceneEffectPool, spawn.kind, source->id, spawn.position, 0.0f, velocity, scale, 0);
    effect = storage;
    if (effect == 0) {
        return;
    }
    if (spawn.kind == 1036) {
        effect->target = Particle_GetEffectResource(host);
#if __SIZEOF_POINTER__ > 4
        effect->offset.x = GUEST_GET(g_collisionCurrentActor, CameraEventsSpawnAttachedEffect *)->offset.x;
#else
#line 77
        effect->offset.x = g_collisionCurrentActor->offset.x;
#endif
#if __SIZEOF_POINTER__ > 4
        effect->offset.y = GUEST_GET(g_collisionCurrentActor, CameraEventsSpawnAttachedEffect *)->offset.y;
#else
#line 78
        effect->offset.y = g_collisionCurrentActor->offset.y;
#endif
#if __SIZEOF_POINTER__ > 4
        effect->offset.z = GUEST_GET(g_collisionCurrentActor, CameraEventsSpawnAttachedEffect *)->offset.z;
#else
#line 79
        effect->offset.z = g_collisionCurrentActor->offset.z;
#endif
    } else if ((unsigned)(spawn.kind - 1140) < 4) {
        if (host->kind == 1 && (host->flags & 0x300000)) {
#if __SIZEOF_POINTER__ > 4
            partner = GUEST_GET(host->player, EffectEventsSpawnAttachedEffect *);
#else
#line 82
            partner = host->player;
#endif
#line 83
            if (partner != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(partner->child, effect);
#else
#line 84
                partner->child = effect;
#endif
#line 85
                effect->scale = partner->scale;
            }
        } else {
            Animpool_ReleaseSceneEffect(effect);
        }
    }
}

#if __SIZEOF_POINTER__ > 4
_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnPositionedEffect payload has the size of the handler payload");
void Events_SpawnPositionedEffect(void *unused0, void *targetActorArg, s32 unused2, CVector3 unused3, ContactEffectStyle effectParamsBits) {
    BarrelTrackActorView *targetActor = targetActorArg;
    Extra effectParams;
    __builtin_memcpy(&effectParams, &effectParamsBits, sizeof effectParams);
#else
s32 Events_SpawnPositionedEffect(s32 unused0, BarrelTrackActorView *targetActor, s32 unused2, Triple unused3, Extra effectParams) {
#endif
    CVector3 scale;
    Triple zero;

    zero.x = 0;
    zero.y = 0;
    zero.z = 0;
    scale.x = effectParams.scale;
    scale.y = effectParams.scale;
    scale.z = effectParams.scale;
#if __SIZEOF_POINTER__ > 4
    (void)GUEST_WORD(int, SetN64_SpawnModelEffect(&g_modelEffectPool, 0, effectParams.id, zero, targetActor->vec, 0, 0.0f));
#else
#line 103
    return GUEST_WORD(int, SetN64_SpawnModelEffect(&g_modelEffectPool, 0, effectParams.id, zero, targetActor->vec, 0, 0.0f));
#endif
#line 104
}

typedef struct SoundDefinition { s32 kind; } SoundDefinition;
#if __SIZEOF_POINTER__ > 4
typedef struct SoundActor {
    char pad0[0x18];
    N64cGuestPtr definition;
} SoundActor;
#else
#line 107
typedef struct SoundActor {
    char pad0[0x18];
    SoundDefinition *definition;
} SoundActor;
#endif
typedef struct SoundSource {
    u8 kind;
    char pad1[0xCF];
    s32 owner;
} SoundSource;
extern f32 k_positionedSoundDefaultGain;
extern f32 k_positionedSoundAlternateGain;
extern s32 InstHdr_GetActorMotionIndex(void *);

void Events_PlayTeamEffect(SoundActor *actor, SoundSource *source, s32 unused,
                     CVector3 position, EventCounterParameters params) {
    f32 gain = k_positionedSoundDefaultGain;
    s32 owner = -1;
    u8 kind;
    if (g_frontendScreenStatus.status[7] == 0 && InstHdr_GetActorMotionIndex(actor) == params.team) {
        kind = source->kind;
        switch (kind) {
        case 0:
            owner = source->owner;
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(actor->definition, SoundDefinition *)->kind == kind) {
#else
#line 132
            if (actor->definition->kind == kind) {
#endif
                if (g_frontendScreenStatus.settings.flags & 0x40) {
                    gain = k_positionedSoundAlternateGain;
                }
                if (g_frontendScreenStatus.settings.flags & 0x20) {
                    gain = k_nearbyPlayerBlastConstants[0];
                }
            }
            break;
        }
        SoundElement_PlayPositionedSoundWithScale(params.value, position, 0, owner, gain);
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_EVENTS_EVENTS_SPAWNATTACHEDEFFECT_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_EVENTS_EVENTS_SPAWNATTACHEDEFFECT_C.H"
#endif
#endif
/* end of guest layout checks */
