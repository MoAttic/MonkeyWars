#include "PORT/STORAGE_VIEW.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "particle/PARTICLE_BUILDMATRIX.H"

typedef struct Owner Owner;

extern int Particle_GetEffectResource(void *particle);
extern s32 Playerai_IsPlayerInactive(void *player);
extern void Player_GiveAmmoWithMessage(void *player, s32 type, s32 amount);











void Particle_FinishActorEffects(void *actorStorage) {
    char *actor = actorStorage;
    char *state;
    char *owner;
    char *resource;

    if (((ParticleOwnerActorView *)(actor))->kindId != 1044) {
        if (((ParticleOwnerActorView *)(actor))->kindId == 1069) {
#if __SIZEOF_POINTER__ > 4
            state = GUEST_PTR(Particle_GetEffectResource(actor), char *);
#else
#line 34
            state = GUEST_PTR(Particle_GetEffectResource(actor), void *);
#endif
#line 35
            if (((ParticleAmmoRewardView *)(state))->ammoAmount != 0 && Playerai_IsPlayerInactive(state) == 0) {
                Player_GiveAmmoWithMessage(state, ((ParticleAmmoRewardView *)(state))->ammoType,
                               ((ParticleAmmoRewardView *)(state))->ammoAmount);
            }
            goto reset_state;
        }
    } else {
reset_state:
#if __SIZEOF_POINTER__ > 4
        state = GUEST_PTR(Particle_GetEffectResource(actor), char *);
#else
#line 43
        state = GUEST_PTR(Particle_GetEffectResource(actor), void *);
#endif
#line 44
        ((ParticleAmmoRewardView *)(state))->ammoAmount = 0;
        if (Playerai_IsPlayerInactive(state) == 0) {
            ((ParticleAmmoRewardView *)(state))->resetFlag = 1;
        }
    }

    if (((ParticleOwnerActorView *)(actor))->stateByte0 == 8 ||
        ((ParticleOwnerActorView *)(actor))->stateByte1 == 8 ||
        ((ParticleOwnerActorView *)(actor))->stateByte2 == 8) {
#if __SIZEOF_POINTER__ > 4
        resource = GUEST_GET(((ParticleOwnerActorView *)(actor))->owner, char *);
#else
#line 53
        resource = ((ParticleOwnerActorView *)(actor))->owner;
#endif
#line 54
        if (resource != 0 && *(u8 *)resource == 1 &&
            (((Shared_Actor *)(resource))->weaponFlags & 0x300000) != 0) {
#if __SIZEOF_POINTER__ > 4
            Player_SetPlayerState(GUEST_GET(((Shared_Actor *)(resource))->entity, SharedPlayer *), resource, 2);
#else
#line 56
            Player_SetPlayerState(((Shared_Actor *)(resource))->entity, resource, 2);
#endif
#line 57
        }
    }

    Particle_StopSound(actor);
#if __SIZEOF_POINTER__ > 4
    owner = GUEST_GET(((ParticleOwnerActorView *)(actor))->def, char *);
#else
#line 61
    owner = ((ParticleOwnerActorView *)(actor))->def;
#endif
#line 62
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET(((Owner *) owner)->track, struct ParticleFinishSoundView *))->firstSoundId != 0xFFFF) {
#else
#line 62
    if (((struct ParticleFinishSoundView *) ((Owner *) owner)->track)->firstSoundId != 0xFFFF) {
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
        SoundElement_StopAudioBySecondaryValue(GUEST_WORD(s32, actor));
    }
    if ((GUEST_GET(((Owner *) owner)->track, struct ParticleFinishSoundView *))->secondSoundId != 0xFFFF) {
        SoundElement_StopAudioBySecondaryValue(GUEST_WORD(s32, actor));
#else
#line 63
        SoundElement_StopAudioBySecondaryValue((s32)actor);
    }
    if (((struct ParticleFinishSoundView *) ((Owner *) owner)->track)->secondSoundId != 0xFFFF) {
        SoundElement_StopAudioBySecondaryValue((s32)actor);
#endif
#line 67
    }
}

/* Spawns an effect for an actor through Particle_SpawnEffectGroup: the rotation comes from the fixed direction g_particleZeroVector or the actor's own facing, and the spawn point is the actor's position, or when the actor carries a horizontal offset the negated offset turned by the actor's angle, carried through its parent transform when it has one, and added to the position; the flags passed are the given flags with the actor's bits 0x200006. Adapted from Particle_HandleInitialMaterialContact with the offset reads as static inline getters and a stack state briefly made current in g_collisionCurrentActor. */









extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)
extern GUEST_PTR_FIELD(void *) g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, GUEST_FIELD(void *))
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);
extern void BuildRollMatrix(f32 *matrix, f32 angle);
#line 84
extern void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

static inline f32 offset_x(ParticleChildEffectActorView *actor) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(actor->def, ActorDefinitionFlagsView *)->flags != 0) {
#else
#line 88
    if (actor->def->flags != 0) {
#endif
#line 89
        return 0.0f;
    }
    return actor->offsetX;
}

static inline f32 offset_y(ParticleChildEffectActorView *actor) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(actor->def, ActorDefinitionFlagsView *)->flags != 0) {
#else
#line 95
    if (actor->def->flags != 0) {
#endif
#line 96
        return 0.0f;
    }
    return actor->offsetY;
}

void Particle_SpawnChildEffect(ParticleChildEffectActorView *actor, s32 model, s32 spawnMode, s32 flags) {
    CQuatern rotation;
    CVector3 direction;
    CVector3 offset;
    CVector3 turned;
    CVector3 carried;
    CVector3 point;
    CVector3 moved;
    f32 matrix[16];
    char scratch[264];
    void *parent;
#if __SIZEOF_POINTER__ > 4
    u32 scratch_pin;
#endif

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(actor->def, ActorDefinitionFlagsView *)->kind & 0x10) {
#else
#line 113
    if (actor->def->kind & 0x10) {
#endif
#line 114
        direction = g_particleZeroVector;
    } else {
        direction = actor->facing;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&direction);
    if (offset_x(actor) == 0.0f && offset_y(actor) == 0.0f) {
        point = actor->position;
    } else {
        offset.x = -offset_x(actor);
        offset.y = -offset_y(actor);
        offset.z = 0.0f;
        {
            f32 roll;
            __builtin_memcpy(&roll, &actor->angle, sizeof(roll));
            BuildRollMatrix(matrix, roll);
        }
#line 126
        Graphu64_TransformPoint(matrix, &offset, &turned);
        parent = Particle_ParentTransform((struct Shared_Particle *)actor, 0);
        if (parent != 0) {
            Graphu64_TransformPoint(parent, &turned, &carried);
        } else {
            carried = turned;
        }
        Graphu64_AddVec3(&moved, &carried, &actor->position);
#if __SIZEOF_POINTER__ > 4
        scratch_pin = n64c_guest_pin(scratch);
        GUEST_SET_WORD(g_collisionCurrentActor, scratch_pin);
#else
#line 134
        g_collisionCurrentActor = scratch;
#endif
        point = moved;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_collisionCurrentActor, &g_currentActorInstance);
        n64c_guest_unpin(scratch_pin);
#else
#line 136
        g_collisionCurrentActor = &g_currentActorInstance;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, GUEST_GET(actor->owner, struct EffectActor *), GUEST_PTR(actor->effectEntries, s32 *), actor->effectEntryCount, model,
#else
#line 138
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, (struct EffectActor *)actor->owner, (s32 *)actor->effectEntries, actor->effectEntryCount, model,
#endif
#line 139
                  direction, rotation, point, 0, spawnMode, flags | (actor->flags & 0x200006));
}
