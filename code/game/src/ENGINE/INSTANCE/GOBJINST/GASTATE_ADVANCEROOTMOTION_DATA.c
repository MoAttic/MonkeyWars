#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/VALUE_BITS.H"
#include <stddef.h>
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/OBJRECAT5F14.H"
#include "ENGINE/INSTANCE/GASTATE_ADVANCEROOTMOTION_DATA.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "AI/ENEMIES/TURRETAI.H"
#include "include_asm.h"
#include "COMMON/ACTOR_CALLS.H"
#include "GOBJINST/GASTATE_ADVANCEROOTMOTION_DATA.H"

/* GOBJINST_4.CPP */
extern void Gastate_SwitchRequestedAnimation(void *, uintptr_t, s32, s32, s32 *, void *);

extern s32 Gastate_IsAnimationResourceRetained(void *);

extern void Gastate_AdvanceRootMotion(void *, CVector3 *, f32 *, void *, f32);

extern void *Gastate_GetAnimationPoseSection(void *);

extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);


extern char g_actorRotationBlendAndResourceTuning;

/* Fires the effect events of an object's animation that fall within a frame window: only for the object's
 * own animation at 0x104 or an object flagged 0x4000000; each event whose frame lies in [from, to) is
 * placed from its local point through the object's matrix when it names no bone, otherwise through its
 * bone matrix (or at the object's position when it has none), and for models 0x44E, 0x451 and 0x453 an
 * effect flagged 4 fires only if its bone's hit box shares the object's mask; each fired event spawns its
 * effect through Events_DeliverContactEffect_ActorAnimationRootAndEventOperations and is counted in g_actorRootMotionSampleCount. */

extern void *Gastate_GetAnimationEventEntries(void *);

extern void **Gobjinst_RequestAnimatedModelVariant(char *, int);

extern void Graphu64_ConvertMatrixToFloat(f32 *, char *);

#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"


/* Returns an actor's aiming orientation: a controlled actor turns a quarter turn about the vertical from its
 * weapon's orientation at 0x140, or from the player's own orientation from Player_BuildPlayerOrientation when unarmed; an
 * actor of kind 4 composes a pitch from 0x294 with a yaw from its heading 0x6C and applies them to its body
 * orientation from Turret_BuildPlaneRot; any other actor turns its orientation at 0x5C by its heading. Quaternions
 * are composed through MultiplyQuaternions, keeping the latest sine in g_turretAimSine. */

extern void MultiplyQuaternions(CQuatern *, CQuatern *, CQuatern *);

extern void Player_BuildPlayerOrientation(void *, CQuatern *);

/* Returns an actor's aim with auto-aim applied: with no assist cone the actor's aiming orientation from
 * Gobjinst_BuildActorAimQuaternion is returned unchanged; otherwise, of the live entities other than the actor (not flagged 1,
 * with a body at 0x174), the one whose aim point (half its height above its top) lies most nearly along the
 * aim direction from the given point, within the cone (in degrees, halved), pulls the aim toward it by an
 * angle that fades with the fourth root of how far off-axis it is. The applied correction is also written
 * to the optional assist quaternion (identity when nothing is in range). */

extern void MatrixFromQuaternion(f32 *, f32 *);

extern f32 Gobjinst_GetActorHeight(char *);

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

extern void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale);

/* Sways a model part: from the authored frame count g_gameLoopFrameCount, a per-part phase ((flags & 0x38) * 50, plus 40
 * unless flag 4 is set) and the part's time divided by 113, it reads a 120-step sine table at g_actorMatrixWobbleSamples to
 * build a rotation axis and angle for the part's sway mode (2: about a wobbling z/y axis, 0x82: doubled
 * about a wobbling x/y axis, 0x40: doubled about a fully wobbling axis, 1: 0.7 of the swing about y) and
 * applies that rotation to the part's matrix about its own origin; other modes leave it unchanged. */

extern s32 g_gameLoopFrameCount;

extern void CopyMatrix(void *, void *);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void Graphu64_BuildAxisAngleMatrix(f32 *, f32, f32, f32, f32);

extern void Graphu64_MultiplyAffineMatrices(f32 *, f32 *, f32 *);

const float g_actorRootMotionCubicCoefficients[2] = {
    -2.0f, 3.0f,
};
void Gobjinst_AdvanceActorRootMotion(void *actor, f32 frameStep) {
    CVector3 first;
    CVector3 second;
    CVector3 saved;
    CVector3 moved;
    MatrixF matrix;
    s32 active;
    f32 first_value;
    f32 second_value;
    void **resource;
    void *track0;
    void *track1;
    f32 value;

    if (g_world.mode == 4) {
        if ((s8)((LevelActor *)actor)->currentTrack.active == 0)
            ((LevelActor *)actor)->currentTrack.blending = 1;
        if ((s8)((LevelActor *)actor)->previousTrack.active == 0)
            ((LevelActor *)actor)->previousTrack.blending = 1;
        if ((s8)((LevelActor *)actor)->currentTrack.active == 0 && !(((LevelActor *)actor)->flags & 0x400))
            return;
        if (!(((LevelActor *)actor)->flags & 0x2000))
            return;
    }

    resource = Cache_RequestResource(0, (u32)((LevelActor *)actor)->resourceKey, (u32)((LevelActor *)actor)->resourceKey,
        ((((LevelActor *)actor)->stateE6 * 4) + 15) & ~7, 4, 0, 0,
        &g_actorRotationBlendAndResourceTuning + 4, 0);
    if (resource == 0)
        return;

    track0 = &((LevelActor *)(actor))->currentTrack;
    track1 = &((LevelActor *)(actor))->previousTrack;
    Gastate_SwitchRequestedAnimation(track0, ((uintptr_t)(*(void **)resource)), ((LevelActor *)actor)->resourceKey, 1, &active, track1);
#line 134
    if (Gastate_IsAnimationResourceRetained(track0) != 0) {
        void *entry;
        Gastate_AdvanceRootMotion(track0, &first, &first_value, actor, frameStep);
        value = first_value;
        saved = first;
        if (active != 0 && ((Anim *)track1)->current != -1) {
            u16 count;
            entry = Gastate_GetAnimationPoseSection(track0);
            if (((AnimationBlendEntry *)entry)->frames != 0) {
                ((LevelActor *)actor)->flags |= 0x400;
                count = ((AnimationBlendEntry *)entry)->frames;
                ((LevelActor *)actor)->blendTime = 0.0f;
                ((LevelActor *)actor)->blendFrames = (s16)count;
                ((LevelActor *)actor)->state138 = ((AnimationBlendEntry *)entry)->start;
                ((LevelActor *)actor)->state139 = ((AnimationBlendEntry *)entry)->end;
            } else {
                ((LevelActor *)actor)->flags &= ~0x400;
            }
        }
        if (((LevelActor *)actor)->flags & 0x400) {
            Gastate_SwitchRequestedAnimation(track1, ((uintptr_t)(*(void **)resource)), ((LevelActor *)actor)->resourceKey, 0, 0, 0);
#line 155
            if (Gastate_IsAnimationResourceRetained(track1) != 0) {
                f32 time;
                f32 end;
                time = ((LevelActor *)actor)->blendTime + frameStep;
                end = (f32)((LevelActor *)actor)->blendFrames;
                ((LevelActor *)actor)->blendTime = time;
                if (end < time) {
                    ((LevelActor *)actor)->flags &= ~0x400;
                } else {
                    f32 a = (f32)((LevelActor *)actor)->state139;
                    f32 b = (f32)((LevelActor *)actor)->state138;
                    f32 t = time / (end + frameStep);
                    ((LevelActor *)actor)->blend = (((a + g_actorRootMotionBlendCoefficients[0] + b) * t * t * t) +
                        (((g_actorRootMotionBlendCoefficients[1] - a) - (2.0f * b)) * t * t) + (b * t));
                    Gastate_AdvanceRootMotion(&((LevelActor *)(actor))->previousTrack, &second, &second_value, actor, frameStep);
                    Graphu64_InterpolateVector(&saved, ((LevelActor *)actor)->blend, &second, &first);
                    value = Graphu64_InterpolateWrappedValue(((LevelActor *)actor)->blend, second_value, first_value);
                }
                Gastate_ReleaseAnimationResource(track1);
            } else {
                ((LevelActor *)actor)->flags &= ~0x400;
            }
        }
        Gastate_ReleaseAnimationResource(track0);
        if (((LevelActor *)actor)->flags & 0x20000) {
            ((LevelActor *)actor)->yaw -= value;
            Graphu64_WrapPeriodicValue(&((LevelActor *)(actor))->yaw);
            saved.z = saved.y;
            saved.y = 0.0f;
            BuildYawMatrix(&matrix, ((LevelActor *)actor)->yaw);
            Graphu64_TransformPoint(&matrix, &saved, &moved);
            ((LevelActor *)actor)->position0.x += moved.x * ((LevelActor *)actor)->scale.x;
            ((LevelActor *)actor)->position0.z += moved.z * ((LevelActor *)actor)->scale.z;
        } else if (!(((LevelActor *)actor)->flags & 0x300000) && ((LevelActor *)actor)->type == 311) {
            ((LevelActor *)actor)->yaw -= value;
            Graphu64_WrapPeriodicValue(&((LevelActor *)(actor))->yaw);
        }
    }
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
}

void Gobjinst_DispatchAnimationIntervalEvents(char *obj, void *anim, f32 from, f32 to) {
    CVector3 pos;
    CVector3 local;
    f32 matrix[16];
    CROMEventEntry *events;
    s32 count;
    s32 i;
    s32 checkMask;
    s32 fire;
    void **resource;
    struct ActorAnimationEventTable *table;

    if (!(((LevelActor *) (void *)obj)->flags & 0x4000000) && anim != &((LevelActor *)(void *)obj)->currentTrack.time) {
        return;
    }
    switch (((LevelActor *) (void *)obj)->type) {
    case 1102:
    case 1105:
    case 1107:
        checkMask = 1;
        break;
    default:
        checkMask = 0;
        break;
    }
    table = 0;
    events = Gastate_GetAnimationEventEntries(anim);
    count = Gastate_GetAnimationEventCount(anim);
    resource = 0;
    for (i = 0; i < count; i++) {
        if (from <= (f32)events[i].frame && (f32)events[i].frame < to) {
            fire = 1;
            if (events[i].bone == -1) {
                local.x = events[i].local.x;
                local.y = events[i].local.z;
                local.z = events[i].local.y;
                Graphu64_TransformPoint(&((LevelActor *)(void *)obj)->transform, &local, &pos);
            } else {
                if (checkMask && (g_animationEventEffectDescriptors[events[i].effect].offset & 4)) {
                    if (resource == 0) {
                        resource = Gobjinst_RequestAnimatedModelVariant(obj, ((LevelActor *) (void *)obj)->team);
                        if (resource != 0) {
                            table = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*resource));
                        }
#line 241
                    }
                    /* A model with no hit boxes has no bone mask to test, so its events all fire. */
                    if (table != 0) {
                        fire = ((struct AnimationEventMaskView *) (void *)(((char *) table) + ((events[i].bone * table->entrySize) + ((ptrdiff_t)offsetof(struct ActorAnimationEventTable, records)) + ((ptrdiff_t)offsetof(ModelBoneRecord, eventMask)))))->value & ((LevelActor *) (void *)obj)->behavior.handle;
                    }
                }
                if (fire == 0) {
                    continue;
                }
                if (((uintptr_t)(((LevelActor *) (void *)obj)->alternateAnimationMatrices))!= 0) {
#line 249
                    Graphu64_ConvertMatrixToFloat(matrix, ((char *)(((LevelActor *) (void *)obj)->alternateAnimationMatrices))+ (events[i].bone << 6));
#line 250
                    Graphu64_TransformPoint(matrix, &events[i].local, &pos);
                } else {
                    pos = ((LevelActor *) (void *)obj)->position0;
                }
            }
            if (fire != 0) {
                Events_DeliverContactEffect(obj, obj, events[i].effect, -1, pos, VALUE_BITS(ContactEffectStyle, events[i].params));
                g_actorRootMotionSampleCount++;
            }
        }
    }
    if (resource != 0) {
        Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
    }
}

CQuatern Gobjinst_BuildActorAimQuaternion(char *actor) {
    CQuatern result;
    CQuatern pitch;
    CQuatern yaw;
    CQuatern both;
    CQuatern base;
    CQuatern own;
    char *player;
    char *weapon;
    f32 angle;
    f32 sine;

    if (((LevelActor *)(void *)actor)->flags & 0x300000) {
        player = ((char *)(((LevelActor *)(void *)actor)->behavior.animation));
#line 280
        weapon = ((char *)(((SharedPlayer *)(void *)player)->view));
#line 281
        if (weapon != 0) {
            angle = 1.5707964f;
            g_turretAimSine = sinf(angle);
            yaw.x = 0.0f;
            yaw.y = g_turretAimSine;
            yaw.z = 0.0f;
            yaw.w = cosf(angle);
            MultiplyQuaternions(&result, &yaw, &((GameplayCamera *)(void *)weapon)->orientation);
        } else {
            angle = 1.5707964f;
            Player_BuildPlayerOrientation(player, &own);
            g_turretAimSine = sinf(angle);
            yaw.x = 0.0f;
            yaw.y = g_turretAimSine;
            yaw.z = 0.0f;
            yaw.w = cosf(angle);
            MultiplyQuaternions(&result, &yaw, &own);
        }
    } else if (((struct ActorDefinitionFlagsView *)(((LevelActor *)(void *)actor)->definition))->kind == 4) {
#line 300
        sine = sinf(((LevelActor *)(void *)actor)->behavior.pitch * 0.5f);
        pitch.x = sine;
        pitch.y = 0.0f;
        pitch.z = 0.0f;
        angle = ((LevelActor *)(void *)actor)->behavior.pitch * 0.5f;
        g_turretAimSine = sine;
        pitch.w = cosf(angle);
        sine = sinf((((LevelActor *)(void *)actor)->yaw + 3.1415927f) * 0.5f);
        yaw.x = 0.0f;
        yaw.y = sine;
        yaw.z = 0.0f;
        angle = (((LevelActor *)(void *)actor)->yaw + 3.1415927f) * 0.5f;
        g_turretAimSine = sine;
        yaw.w = cosf(angle);
        MultiplyQuaternions(&both, &pitch, &yaw);
        base.x = 0.0f;
        base.y = 0.0f;
        base.z = 0.0f;
        base.w = 0.0f;
        Turret_BuildPlaneRot(&base, actor, &((LevelActor *)(void *)actor)->behavior);
#line 316
        MultiplyQuaternions(&result, &both, &base);
    } else {
        sine = sinf((((LevelActor *)(void *)actor)->yaw + 3.1415927f) * 0.5f);
        yaw.x = 0.0f;
        yaw.y = sine;
        yaw.z = 0.0f;
        angle = (((LevelActor *)(void *)actor)->yaw + 3.1415927f) * 0.5f;
        g_turretAimSine = sine;
        yaw.w = cosf(angle);
        MultiplyQuaternions(&result, &yaw, &((LevelActor *)(void *)actor)->rotation);
    }
    return result;
}

CQuatern Gobjinst_BuildAssistedAimQuaternion(char *actor, CVector3 point, CQuatern *assist, f32 cone) {
    CVector3 dir;
    CVector3 local;
    CVector3 aim;
    CVector3 axis;
    CVector3 best;
    CVector3 center;
    CQuatern base;
    CQuatern turn;
    CQuatern result;
    f32 matrix[16];
    char *entity;
    char *target;
    s32 count;
    s32 i;
    f32 bestDot;
    f32 dot;
    f32 angle;

    local.x = 0.0f;
    local.y = 0.0f;
    local.z = 1.0f;
    base = Gobjinst_BuildActorAimQuaternion(actor);
    if (cone == 0.0f) {
        if (assist != 0) {
            assist->x = assist->y = assist->z = 0.0f;
            assist->w = 1.0f;
        }
        return base;
    }
    MatrixFromQuaternion(&base.x, matrix);
    Graphu64_TransformPoint(matrix, &local, &aim);
    i = 0;
    target = 0;
    bestDot = cosf(cone * 0.008726647f);
    count = g_world.registeredCount;
    for (; i < count; i++) {
        entity = ((char *)(g_world.registered[i]));
        if (entity == actor || (((LevelActor *)(void *)(entity))->flags & 1) || ((LevelActor *)(void *)(entity))->behavior.health == 0) {
            continue;
        }
        center = ((LevelActor *)(void *)(entity))->position0;
        center.y += ((LevelActor *)(void *)(entity))->eyeHeight;
        center.y += Gobjinst_GetActorHeight(entity) * 0.5f;
        Graphu64_SubtractVectors(&dir, &center, &point);
        Graphu64_NormalizeVec3(&dir.x);
        dot = aim.x * dir.x + aim.y * dir.y + aim.z * dir.z;
        if (bestDot < dot) {
            bestDot = dot;
            best = dir;
            target = entity;
        }
    }
    if (target != 0) {
        Graphu64_CrossVectors(&axis, &aim, &best);
        Graphu64_NormalizeVec3(&axis.x);
        angle = Graphu64_ArcCos(bestDot);
        angle *= sqrtf(sqrtf(1.0f - angle / (cone * 0.008726647f)));
        angle *= 0.5f;
        g_turretAimSine = sinf(angle);
        turn.x = axis.x * g_turretAimSine;
        turn.y = axis.y * g_turretAimSine;
        turn.z = axis.z * g_turretAimSine;
        turn.w = cosf(angle);
        MultiplyQuaternions(&result, &base, &turn);
        if (assist != 0) {
            *assist = turn;
        }
        return result;
    }
    if (assist != 0) {
        assist->x = assist->y = assist->z = 0.0f;
        assist->w = 1.0f;
    }
    return base;
}

void Gobjinst_ApplyImpactBoneTwist(char *actor, char *twistState, char *boneMatrix, CVector3 impactPosition,
                   CVector3 impactDirection, s32 hitBoneIndex) {
    CVector3 twistAxis;
    CVector3 boneOrigin;
    CVector3 perpendicularDirection;
    void **modelResource;
    s32 *boneTable;
    s32 ancestorBoneIndex;
    s32 chainSlot;
    char *boneEntry;

    if (twistState[52] != 60) {
      if (twistState[18] < 23) {
       modelResource = Gobjinst_RequestAnimatedModelVariant(actor, actor[1]);
       if (modelResource != 0) {
        boneTable = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*modelResource));
        if (boneTable == 0) {
            Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
            return;
        }
#line 423
        boneEntry = (char *)boneTable + ((hitBoneIndex * *boneTable) + 8);
        ancestorBoneIndex = hitBoneIndex;
        if ((((ModelBoneRecord *)(void *)boneEntry)->flags & 3) == 3) {
            Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
            return;
        }
        chainSlot = 0;
        do {
            *(twistState + chainSlot + 0x14) = (char)ancestorBoneIndex;
            ancestorBoneIndex = boneEntry[100];
            chainSlot++;
            if (ancestorBoneIndex != -1) {
                boneEntry = (char *)boneTable + ((ancestorBoneIndex * *boneTable) + 8);
            }
        } while (chainSlot < 4);
        Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
        twistState[18] = 25;
        boneOrigin.x = ((Matrix *)(void *)boneMatrix)->m[12];
        boneOrigin.y = ((Matrix *)(void *)boneMatrix)->m[13];
        boneOrigin.z = ((Matrix *)(void *)boneMatrix)->m[14];
        Graphu64_SubtractVectors(&impactPosition, &impactPosition, &boneOrigin);
        Graphu64_CrossVectors(&twistAxis, &impactPosition, &impactDirection);
        Graphu64_NormalizeVec3(&twistAxis.x);
        Graphu64_NormalizeVec3(&impactPosition.x);
        Graphu64_NormalizeVec3(&impactDirection.x);
        Graphu64_CrossVectors(&perpendicularDirection, &twistAxis, &impactPosition);
        Graphu64_ScaleVector(&twistAxis, &twistAxis,
                      (perpendicularDirection.x * impactDirection.x) + (perpendicularDirection.y * impactDirection.y) +
                          (perpendicularDirection.z * impactDirection.z));
        Graphu64_NormalizeVec3(&twistAxis.x);
        ((Dest *)(void *)twistState)->twistAxis = twistAxis;
       }
      }
    }
}

void Gobjinst_ApplyTimedMatrixWobble(void *actor, s32 flags, f32 *matrix) {
    f32 rotation[16];
    f32 inverse[16];
    CVector3 origin;
    CVector3 axis;
    u32 t;
    f32 angle;
    f32 flip;
    s32 mode;
    const uintptr_t seed = (uintptr_t)actor;

    t = (u32)g_gameLoopFrameCount;
    t += (flags & 0x38) * 50;
    t += (u32)(seed & 0xFFFF) / 113;
    if (!(flags & 4)) {
        t += 40;
    }
    axis.x = 0.0f;
    axis.z = 0.0f;
    axis.y = 1.0f;
    mode = flags & 0xC3;
    if (mode == 2) {
        axis.z = 1.0f;
        axis.x = 0.0f;
        angle = g_actorMatrixWobbleSamples.value[t % 120] - 0.5f;
        axis.y = g_actorMatrixWobbleSamples.value[(t + 12) % 120];
    } else if (mode == 130) {
        axis.x = 1.0f;
        axis.z = 0.0f;
        angle = g_actorMatrixWobbleSamples.value[t % 120] - 0.5f;
        axis.y = g_actorMatrixWobbleSamples.value[(t + 12) % 120];
        angle *= 2.0f;
    } else if (mode == 64) {
        angle = g_actorMatrixWobbleSamples.value[(t + 30) % 120] - 0.5f;
        axis.x = g_actorMatrixWobbleSamples.value[(t + 12) % 120];
        axis.y = g_actorMatrixWobbleSamples.value[(t + 42) % 120];
        axis.z = g_actorMatrixWobbleSamples.value[(t + 110) % 120];
        angle *= 2.0f;
    } else if (mode == 1) {
        angle = g_actorMatrixWobbleSamples.value[(t + 70) % 120] - 0.5f;
        angle *= 0.7f;
    } else {
        return;
    }
    Graphu64_NormalizeVec3(&axis.x);
    origin.x = matrix[12];
    origin.y = matrix[13];
    origin.z = matrix[14];
    CopyMatrix(inverse, matrix);
    flip = -1.0f;
    Graphu64_ScaleVector(&origin, &origin, flip);
    TranslateMatrix(inverse, origin.x, origin.y, origin.z);
    Graphu64_BuildAxisAngleMatrix(rotation, angle, axis.x, axis.y, axis.z);
    Graphu64_MultiplyAffineMatrices(matrix, inverse, rotation);
    Graphu64_ScaleVector(&origin, &origin, flip);
    TranslateMatrix(matrix, origin.x, origin.y, origin.z);
}

/* 800C8710_23.CPP */

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/AdvanceRootMotionEmptyPoolSection.c */
#endif
