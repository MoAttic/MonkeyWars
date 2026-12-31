#include "ENGINE/BITS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.H"

extern void *Particle_GetEffectResource(void *particle);
extern s32 Playerai_IsPlayerInactive(void *player);
extern void Player_GiveAmmoWithMessage(void *player, s32 type, s32 amount);











void Particle_FinishActorEffects(void *actorStorage) {
    Shared_Particle *actor = actorStorage;
    char *state;
    char *resource;
    const struct Shared_ParticleEvents *events;

    if (actor->inst.type != 1044) {
        if (actor->inst.type == 1069) {
            state = (char *)Particle_GetEffectResource(actor);
#line 35
            if (((SharedPlayer *)(void *)(state))->weapon.behavior.alternate != 0 && Playerai_IsPlayerInactive(state) == 0) {
                Player_GiveAmmoWithMessage(state, ((SharedPlayer *)(void *)(state))->weapon.behavior.triggered,
                               ((SharedPlayer *)(void *)(state))->weapon.behavior.alternate);
            }
            goto reset_state;
        }
    } else {
reset_state:
        state = (char *)Particle_GetEffectResource(actor);
#line 44
        ((SharedPlayer *)(void *)(state))->weapon.behavior.alternate = 0;
        if (Playerai_IsPlayerInactive(state) == 0) {
            ((SharedPlayer *)(void *)(state))->weapon.behavior.fireEnabled = 1;
        }
    }

    if (actor->mode1 == 8 ||
        actor->mode2 == 8 ||
        actor->mode0 == 8) {
        resource = ((char *)(actor->owner));
#line 54
        if (resource != 0 && *(u8 *)resource == 1 &&
            ((u32)((LevelActor *)(void *)(resource))->flags & 0x300000U) != 0) {
            Player_SetPlayerState(((SharedPlayer *)(((LevelActor *)(void *)(resource))->behavior.animation)), resource, 2);
#line 57
        }
    }

    Particle_StopSound(actor);
    /* An effect with a sound on event 11 or 13 silences its voices when it ends. */
    events = Effect_PackRef(g_world.batchSlotPool.resource, actor->desc->impactRef);
    if (events->sounds[11] != 0xFFFF || events->sounds[13] != 0xFFFF) {
        G_SoundStopOwner((intptr_t)actor);
    }
}

/* Spawns an effect for an actor through Particle_SpawnEffectGroup: the rotation comes from the direction of the last hit or the actor's own facing, and the spawn point is the actor's position, or when the actor carries a horizontal offset the negated offset turned by the actor's angle, carried through its parent transform when it has one, and added to the position; the flags passed are the given flags with the actor's bits 0x200006. Adapted from Particle_HandleInitialMaterialContact with the offset reads as static inline getters and a stack state briefly made current in g_collisionCurrentActor. */









extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);
extern void BuildRollMatrix(f32 *matrix, f32 angle);
#line 84
extern void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

static inline f32 offset_x(Shared_Particle *actor) {
    if (actor->desc->rangeModeFlag != 0) {
#line 89
        return 0.0f;
    }
    return actor->rot.x;
}

static inline f32 offset_y(Shared_Particle *actor) {
    if (actor->desc->rangeModeFlag != 0) {
#line 96
        return 0.0f;
    }
    return actor->rot.y;
}

void Particle_SpawnChildEffect(Shared_Particle *actor, s32 model, s32 spawnMode, s32 flags) {
    CQuatern rotation;
    CVector3 direction;
    CVector3 offset;
    CVector3 turned;
    CVector3 carried;
    CVector3 point;
    CVector3 moved;
    f32 matrix[16];
    CollisionResult scratch;
    void *parent;

    if ((u32)actor->desc->flags & 0x10U) {
#line 114
        direction = g_currentActorInstance.direction;
    } else {
        direction = actor->inst.velocity;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&direction);
    if (offset_x(actor) == 0.0f && offset_y(actor) == 0.0f) {
        point = actor->inst.pos;
    } else {
        offset.x = -offset_x(actor);
        offset.y = -offset_y(actor);
        offset.z = 0.0f;
        BuildRollMatrix(matrix, actor->rot.z);
#line 126
        Graphu64_TransformPoint(matrix, &offset, &turned);
        parent = Particle_ParentTransform(actor, 0);
        if (parent != 0) {
            Graphu64_TransformPoint(parent, &turned, &carried);
        } else {
            carried = turned;
        }
        Graphu64_AddVec3(&moved, &carried, &actor->inst.pos);
        g_collisionCurrentActor = &scratch;
        point = moved;
        g_collisionCurrentActor = &g_currentActorInstance;
    }
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor->owner, actor->ownerId, actor->target, model,
#line 139
                  direction, rotation, point, 0, spawnMode, (s32)((u32)flags | BITS_OF(actor->flags, 0x200006U)));
}
