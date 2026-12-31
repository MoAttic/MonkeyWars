#include <math.h>
#include "PORT/GAME_AUDIO.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "WEAPONS/BARREL_ADDACTORYAW.H"
#include "COMMON/PROBE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "particle/INSTHDR.H"
#include "WEAPONS/BARREL_SPAWNFLAGGEDEFFECTS.H"
#include "WEAPONS/BARREL_FILLWORDPAIR.H"
#include "WEAPONS/WEAPON_HOLDER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "WEAPONS/BARREL_GETEYEDISTANCESQUARED.H"
#include "include_asm.h"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "MENU/TEAMMENU.H"
#include "MENU/TEAM/BARREL_CLEARTARGETINFO.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* 80213ED4_19.CPP */
void Barrel_AddActorYaw(LevelActor *actor, f32 yawDelta) {
    const f32 yaw = actor->yaw + yawDelta;

    /* The wrap steps by one period until the value is in range, which an infinite value never reaches. */
    if (!isfinite(yaw)) {
        return;
    }
    actor->yaw = yaw;
    Graphu64_WrapPeriodicValue(&actor->yaw);
}

/* 80213ED4_20.CPP */
void Barrel_SpawnFlaggedEffects(SharedPlayer *actor, s32 *emittedFlags, s32 emissionFlag, s32 primaryEffectMask, s32 secondaryEffectMask) {
    s32 *entry;

    if (((u32)emittedFlags[0] & (u32)emissionFlag) != 0U) {
        return;
    }

    emittedFlags[0] = (s32)((u32)emittedFlags[0] | (u32)emissionFlag);
    entry = g_barrelPrimaryFlagSoundTable;
    if (entry[0] != 0) {
        do {
            if (((u32)primaryEffectMask & (u32)entry[0]) != 0U) {
                Insthdr_PlayActorGraphSound(actor,
                              actor->actor.position0,
                              entry[1],
                              Graphu64_RandomBetween(g_barrelFlaggedEffectRandomRanges[0], k_barrelPrimarySoundRandomMaximum));
            }
            entry += 2;
        } while (entry[0] != 0);
    }

    entry = g_barrelSecondaryFlagSoundTable;
    if (entry[0] != 0) {
        do {
            if (((u32)secondaryEffectMask & (u32)entry[0]) != 0U) {
                Insthdr_PlayActorGraphSound(actor,
                              actor->actor.position0,
                              entry[1],
                              Graphu64_RandomBetween(k_barrelSecondarySoundRandomMinimum, k_barrelSecondarySoundRandomMaximum));
            }
            entry += 2;
        } while (entry[0] != 0);
    }
}

/* 80213ED4_21.CPP */
/** Store one word into both elements of a two-word value. */
void Barrel_FillWordPair(int *value, int word) {
    value[0] = word;
    value[1] = word;
}

/* 80213ED4_22.CPP */
/** Read the next u16 from the cursor stream, wrapping back to base on the -1 sentinel. */
s16 Barrel_ReadLoopingSequenceValue(BarrelSequenceCursor *sequence) {
    u16 *cur;
    u16 value;

    cur = ((u16 *)(sequence->cur));
#line 81
    value = *cur;
    cur += 1;
    ((sequence->cur) = (cur));
#line 84
    if (*(s16 *) cur == -1) {
        sequence->cur = sequence->base;
    }
    return (s16) value;
}

/** Runs the damage hook of an actor, when its behavior has one. */
void Barrel_RunDamageHook(void *actor, struct Dest *callbackState, void *damage) {
    if (callbackState->hit != 0) {
        callbackState->hit(actor, callbackState, damage);
    }
}

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

/** Subtract obj->y from vectorY in-place via Graphu64_SubtractVectors, then return the squared length of (vectorX, vectorY', vectorZ). */
f32 Barrel_GetEyeDistanceSquared(void *candidate, CVector3 v) {
    f32 eyeDeltaY;

    Graphu64_SubtractVectors(&v, &v, &((LevelActor *)(candidate))->position0);
    eyeDeltaY = v.y - ((LevelActor *)(candidate))->eyeHeight;
    v.y = eyeDeltaY;
    return (v.x * v.x) + (eyeDeltaY * eyeDeltaY) + (v.z * v.z);
}

/* Squared XZ distance to a point using the existing by-value vector ABI. */
f32 Barrel_GetFlatDistanceSquared(LevelActor *actor, CVector3 point)
{
    f32 dx = point.x - actor->position0.x;
    f32 dz = point.z - actor->position0.z;
    return dx * dx + dz * dz;
}


void Barrel_SetLoopingSound(void *actor, void *stateController, s32 sixth) {
    intptr_t fallback;
    s32 kind;

    /* The players run before the turrets, so a pause can open between them. The loop it holds stays, and no new one starts. */
    if (g_gameSession.simFrozen != 0) {
        return;
    }
    /* The sound field holds the voice handle of the loop playing now. A turret asks for its loop on every step it turns, so
     * the loop goes on while it plays, and only another cue replaces it. */
    if (G_SoundVoicePlays(((Dest *)stateController)->sound, (uint32_t)sixth)) {
        return;
    }
    fallback = -1;
    G_SoundStop(((Dest *)stateController)->sound);

    kind = *(u8 *)actor;
    if (kind != 0) {
        if (kind >= 0) {
            if (kind < 3) {
                fallback = (intptr_t)actor;
            }
        }
    } else {
        fallback = (intptr_t)(((LevelActor *)actor)->resourceFlags);
#line 148
    }

    ((Dest *)stateController)->sound =
        G_SoundShot((uint32_t)sixth, ((LevelActor *)actor)->position0, fallback, Weapon_Holder(actor));
#line 153
}

/* 80217388.CPP */
void Barrel_StopActorLoopingSound(void *actor, void *soundState) {
    /* The owner Barrel_SetLoopingSound gives an actor with no voices of its own. */
    intptr_t owner = -1;
    u8 type = *(u8 *)actor;

    switch (type) {
    case 1:
    case 2:
        owner = (intptr_t)actor;
        break;
    case 0:
        owner = (intptr_t)(((LevelActor *)actor)->resourceFlags);
#line 167
        break;
    default:
        break;
    }

    if (((Dest *)soundState)->sound != 0) {
#line 171
        /* The shared owner also holds the flat sounds of the menus and of other actors. */
        if (owner != -1) {
            G_SoundStopOwner(owner);
        }
        G_SoundStop(((Dest *)soundState)->sound);
#line 174
        ((Dest *)soundState)->sound = 0;
    }
}

extern f32 Gobjinst_GetActorRadius(void *actor);
extern void Graphu64_ScaleVector(void *result, void *vector, f32 scale);
extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
/* The definition takes the value as a struct Triple of three integer words, in general registers. */
extern void InstHdr_CopyActorPositionAndModel(void *levelActor, struct Triple value, void *positionOut, void **modelFlagsOut,
                          s32 unused6, s32 unused7);
#define InstHdr_CopyActorPositionAndModel(a, value, c, d, e, f) \
    InstHdr_CopyActorPositionAndModel(a, *(struct Triple *)&(value), c, d, e, f)
#line 184

void Barrel_FindOffsetApproachPosition(void *actor, s32 unused, void *target, SharedPlayer *player,
                   void *positionOut, void **modelFlagsOut) {
    (void)unused;
    CVector3 offset;
    CVector3 position;
    f32 distance;

    if (player != 0) {
        Graphu64_SubtractVectors(&offset, &((SharedPlayer *)(target))->actor.position0,
                       &player->actor.position0);
        offset.y = 0.0f;
        Graphu64_NormalizeVec3(&offset.x);
    } else {
        offset.x = 0.0f;
        offset.y = 0.0f;
        offset.z = 0.0f;
    }

    distance = Gobjinst_GetActorRadius(target) + Gobjinst_GetActorRadius(actor) + g_barrelApproachClearance;
    Graphu64_ScaleVector(&offset, &offset, distance);
    Graphu64_AddVec3(&position, &((SharedPlayer *)(target))->actor.position0, &offset);
    InstHdr_CopyActorPositionAndModel(target, position, positionOut, modelFlagsOut, 0, 0);
}

void Barrel_ClearTargetInfo(SharedPlayer *actorView, void *unused1, CTargetInfo *targetInfo) {
    (void)unused1;
    CVector3 position = actorView->actor.position0;
    CVector3 zero = {0.0f, 0.0f, 0.0f};

    targetInfo->kind = 3;
    targetInfo->target = NULL;
    targetInfo->m_DeltaAngle = 0.0f;
    targetInfo->m_vTargetPos = position;
    targetInfo->m_vDeltaTargetPos = zero;
    targetInfo->m_DistFrom = 0.0f;
    position.y = 0.0f;
    targetInfo->m_vXZTargetPos = position;
    targetInfo->m_vXZDeltaTargetPos = zero;
    targetInfo->m_XZDistFrom = 0.0f;
}

void Barrel_SpawnEffectsFromMask(SharedPlayer *actor, s32 unused1, s32 effectMask, s32 *entry) {
    (void)unused1;
    if (entry[0] != 0) {
        do {
            if (((u32)effectMask & (u32)entry[0]) != 0U) {
                Insthdr_PlayActorGraphSound(actor,
                              actor->actor.position0,
                              entry[1],
                              Graphu64_RandomBetween(g_barrelEffectSoundMinimumPitch, g_barrelEffectSoundMaximumPitch));
            }
            entry += 2;
        } while (entry[0] != 0);
    }
}

