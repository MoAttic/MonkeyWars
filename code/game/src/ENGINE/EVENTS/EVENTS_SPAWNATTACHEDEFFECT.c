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
#include "COMMON/RESULTS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"

/* Spawns an effect of the given kind for an object through Animpool_SpawnAnimationObject at the object's position with its velocity (none when the object is inactive) and a uniform scale; kind 0x40C instead starts at the camera with no velocity and, once spawned, follows the camera's target through Particle_GetEffectResource, and kinds 0x474 to 0x477 attach to the host's partner effect for active flagged hosts, otherwise the effect is started through Animpool_ReleaseSceneEffect. */

#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"

#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"


/* Forwards a position read from an object to SpawnModelEffect on the global g_modelEffectPool with a zero offset and a zero trailing weight, returning its result. Adapted from Scene_SpawnUnrotatedEffect with the base argument, the source vector, the trailing arguments passed as a by-value struct and the return value changed. */









#include "COMMON/TRIPLE_VECTOR.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "PORT/CENSORED_EFFECTS.H"
#include "ENGINE/EVENTS/EVENTS_INCREMENTNEARBYPLAYERCOUNTER.H"
#include "ENGINE/EVENTS/EVENTS_SPAWNATTACHEDEFFECT.H"
#include "WEAPONS/WEAPON_HOLDER.H"

enum { SENTRY_TURRET = 1036 };

/* With no slot free the turret that has stood longest gives its slot to the new one, as the oldest particle does. */
static void make_room_for_turret(const struct CAnimPool *pool) {
    if (pool->FreeList.head != 0) {
        return;
    }
    SceneActor *oldest = pool->UsedList.tail;
    while (oldest != 0 && oldest->actor.type != SENTRY_TURRET) {
        oldest = oldest->prev;
    }
    if (oldest != 0) {
        Events_DeactivateActor((u8 *)oldest, 0, 0, (struct IntPair){0});
    }
}

_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnAttachedEffect payload has the size of the handler payload");
void Events_SpawnAttachedEffect(void *sourceArg, void *hostArg, s32 unused, CVector3 position, ContactEffectStyle spawnParamsBits) {
    (void)unused;
    LevelActor * source = sourceArg;
    LevelActor * host = hostArg;
    Extra spawnParams;
    __builtin_memcpy(&spawnParams, &spawnParamsBits, sizeof spawnParams);
    Spawn spawn;
    Vec3f scale;
    Vec3f velocity;
    SceneActor *effect;
    SharedPlayer *partner;

    spawn.position = position;
    spawn.kind = spawnParams.id;
    spawn.size = spawnParams.scale;
    if (G_CensorsEffect(spawn.kind)) {
        return;
    }

    if (source->kind == 0) {
        velocity.x = 0;
        velocity.y = 0;
        velocity.z = 0;
    } else {
        velocity = source->position1;
    }
    spawn.position = source->position0;
    scale.x = spawn.size;
    scale.y = spawn.size;
    scale.z = spawn.size;
    if (spawn.kind == SENTRY_TURRET) {
        make_room_for_turret(&g_world.effectPool[0]);
        spawn.position = g_collisionCurrentActor->point;
        velocity.x = 0;
        velocity.y = 0;
        velocity.z = 0;
    }
    effect = Animpool_SpawnAnimationObject(&g_world.effectPool[0], spawn.kind, source->model, spawn.position, 0.0f, velocity, scale, 0);
    if (effect == 0) {
        return;
    }
    if (spawn.kind == SENTRY_TURRET) {
        effect->actor.behavior.animation = Particle_GetEffectResource(host);
        effect->actor.behavior.tilt = g_collisionCurrentActor->normal;
    } else if ((unsigned)(spawn.kind - 1140) < 4) {
        if (host->kind == 1 && ((u32)host->flags & 0x300000U)) {
            partner = ((SharedPlayer *)(host->behavior.animation));
            if (partner != 0) {
                partner->attachedEffect = effect;
                effect->actor.yaw = partner->actor.yaw;
            }
        } else {
            Animpool_ReleaseSceneEffect(effect);
        }
    }
}

_Static_assert(sizeof(Extra) == sizeof(ContactEffectStyle), "Events_SpawnPositionedEffect payload has the size of the handler payload");
void Events_SpawnPositionedEffect(void *unused0, void *targetActorArg, s32 unused2, CVector3 unused3, ContactEffectStyle effectParamsBits) {
    (void)unused0;
    (void)unused2;
    (void)unused3;
    BarrelTrackActorView *targetActor = targetActorArg;
    Extra effectParams;
    __builtin_memcpy(&effectParams, &effectParamsBits, sizeof effectParams);
    CVector3 scale;
    const CVector3 zero = {0};

    scale.x = effectParams.scale;
    scale.y = effectParams.scale;
    scale.z = effectParams.scale;
    SpawnModelEffect(&g_world.system11778, 0, effectParams.id, zero, Triple_ToVector(targetActor->vec), NULL, 0.0f);
}

typedef struct SoundDefinition { s32 kind; } SoundDefinition;
extern f32 k_positionedSoundDefaultGain;
extern f32 k_positionedSoundAlternateGain;

void Events_PlayTeamEffect(void *actorArg, void *sourceArg, s32 unused,
                     CVector3 position, EventCounterParameters params) {
    f32 gain = k_positionedSoundDefaultGain;
    intptr_t owner = -1;
    u8 kind;
    (void)unused;
    if (g_gameSession.simFrozen != 0) {
        return;
    }
    if (actorArg == 0 || sourceArg == 0 || InstHdr_GetActorMotionIndex(actorArg) != params.team) {
        return;
    }
    kind = *(const u8 *)sourceArg;
    switch (kind) {
    case 0:
        owner = (intptr_t)((Shared_Particle *)sourceArg)->ownerId;
        break;
    case 1: {
        LevelActor *actor = actorArg;
        if (actor->definition != 0 && ((SoundDefinition *)(actor->definition))->kind == 1) {
            if ((u32)g_gameSettings.flags & 0x40U) {
                gain = k_positionedSoundAlternateGain;
            }
            if ((u32)g_gameSettings.flags & 0x20U) {
                gain = k_nearbyPlayerBlastConstants[0];
            }
        }
        break;
    }
    default:
        break;
    }
    G_SoundShotGain((uint32_t)params.value, position, owner, Weapon_Holder(actorArg), gain);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
