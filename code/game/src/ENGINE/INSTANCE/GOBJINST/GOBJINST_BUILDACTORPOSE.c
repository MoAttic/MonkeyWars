#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
#line 1
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/MODEL_BONE_FLAGS.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"

/* Builds and packs the animated part matrices of an actor, then updates the
 * frame timing totals. */
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FX/ACTOR_POSE_ANGLE_TABLE.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORPOSE.H"

_Static_assert(__builtin_offsetof(Shared_PosePartEntry, u.b.flags) == 0x65, "model part flag offset");

/* Complete nonpadded pose records recovered from the pinned shared pose header. */
typedef struct Shared_PoseJointRef Shared_PoseJointRef;
struct Shared_PoseJointRef {
    s16 pos;
    s16 rot;
};

typedef struct Shared_PoseDefaultFrame Shared_PoseDefaultFrame;
struct Shared_PoseDefaultFrame {
    CVector3 pos;
    s16 rot[4];
};

typedef struct Shared_PoseFlags Shared_PoseFlags;
struct Shared_PoseFlags {
    s32 frame;
    s32 blend;
    s32 mode;
};
typedef f32 PoseMatrix[4][4];

extern char g_actorRotationBlendAndResourceTuning;


extern s32 g_gameFrameCounter;
extern s32 g_lightingBufferIndex;






extern s32 Cinema_IsSequenceInWindow(void);
extern void Gobjinst_ApplyImpactBoneTwist(void *, void *, void *, CVector3, CVector3, s32);
extern void Gobjinst_ApplyTimedMatrixWobble(void *, s32, PoseMatrix);
extern f32 Gobjinst_GetActorHeight(LevelActor *);
struct Anim;
extern void Gastate_SwitchRequestedAnimation(struct Anim *anim, uintptr_t table, s32 key, s32 blend, s32 *switched, struct Anim *previous);
extern void Gastate_PrepareAnimationFrames(struct Anim *state, AnimInfo *frames);
extern void Gastate_ReleaseAnimationResource(struct Anim *);
extern s32 Gastate_IsAnimationResourceRetained(struct Anim *);
extern void Ghot_DispatchAttachmentEffects(u8 *, s32, PoseMatrix *, LevelActor *, void *);
extern void Graphu64_MultiplyAffineMatrices(PoseMatrix, PoseMatrix, PoseMatrix);
extern void Graphu64_ConvertMatrixToFloat(PoseMatrix, u8 *);
extern void Graphu64_InterpolateQuaternionArc(CQuatern *, f32, CQuatern *, CQuatern *);
extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
extern void Graphu64_BuildAxisAngleMatrix(PoseMatrix, f32, f32, f32, f32);
extern void CopyMatrix(void *, void *);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void ScaleMatrixLocal(PoseMatrix, f32, f32, f32);
extern f32 Graphu64_GetTrianglePlaneHeight(StateFlags *, f32, f32);
extern void *Map_ReserveEntries(s32);
extern void Scene_SampleWorldLighting(void *, CVector3 *, u8 *);
extern void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, void *actor, char *boneMatrices);
#include "COMMON/FIXED_STEP.H"

static inline CVector3 randVec(void) {
    CVector3 v;

    v.x = Graphu64_NextRandom() % 100;
    v.y = Graphu64_NextRandom() % 100;
    v.z = Graphu64_NextRandom() % 100;
    return v;
}

static inline void twistPart(Dest *part, PoseMatrix cur, s32 n, s32 i, bool counts) {
    CVector3 turn;
    CVector3 axis;
    PoseMatrix rotm;
    PoseMatrix inv;
    f32 angle;

    if (i != 0) {
        turn.x = cur[3][0];
        turn.y = cur[3][1];
        turn.z = cur[3][2];
        axis = part->twistAxis;
        angle = g_boneTwistImpulseCurve[25 - part->state12] * 0.5f;
        angle *= 0.3f;
        angle *= (n == 5 ? -2.0f : (f32)n);
        CopyMatrix(inv, cur);
        Graphu64_ScaleVector(&turn, &turn, -1.0f);
        TranslateMatrix(inv, turn.x, turn.y, turn.z);
        Graphu64_BuildAxisAngleMatrix(rotm, angle, axis.x, axis.y, axis.z);
        Graphu64_MultiplyAffineMatrices(cur, inv, rotm);
        Graphu64_ScaleVector(&turn, &turn, -1.0f);
        TranslateMatrix(cur, turn.x, turn.y, turn.z);
        if (counts && part->state14[0] == i) {
            part->state12--;
        }
    }
}

#include "PORT/ANIM_CLIP.H"

/* The pose reads the native clip through the clip Gastate_PrepareAnimationFrames left in AnimInfo. A joint the clip does
 * not hold, or a missing clip, poses as the identity. */
static inline void trackPos(AnimInfo *t, s32 i, CVector3 *out) {
    const Pack_AnimClip *clip = t->boneIndexPairs;
    short translation;
    short rotation;
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    if (!Anim_ClipBone(clip, (unsigned int)i, &translation, &rotation)) {
        return;
    }
    if (translation == -1) {
        const float *initial = Anim_ClipInitialPosition(clip, (unsigned int)i);

        if (initial != 0) {
            out->x = initial[0];
            out->y = initial[1];
            out->z = initial[2];
        }
    } else {
        const float *a = pack_anim_clip_translation(clip, translation, (unsigned int)t->translationFirst);
        const float *b = pack_anim_clip_translation(clip, translation, (unsigned int)t->translationNext);

        if (a == 0 || b == 0) {
            return;
        }
        out->x = a[0] + t->frameBlend * (b[0] - a[0]);
        out->y = a[1] + t->frameBlend * (b[1] - a[1]);
        out->z = a[2] + t->frameBlend * (b[2] - a[2]);
    }
}

static inline void trackRot(AnimInfo *t, s32 i, CQuatern *out, s32 slerp) {
    const Pack_AnimClip *clip = t->boneIndexPairs;
    short translation;
    short rotation;
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    out->w = 1.0f;
    if (!Anim_ClipBone(clip, (unsigned int)i, &translation, &rotation)) {
        return;
    }
    if (rotation == -1) {
        const short *initial = Anim_ClipInitialRotation(clip, (unsigned int)i);

        if (initial != 0) {
            out->x = initial[0] * (1.0f / 32767.0f);
            out->y = initial[1] * (1.0f / 32767.0f);
            out->z = initial[2] * (1.0f / 32767.0f);
            out->w = initial[3] * (1.0f / 32767.0f);
        }
    } else {
        const float *a = pack_anim_clip_rotation(clip, rotation, (unsigned int)t->rotationFirst);
        const float *b = pack_anim_clip_rotation(clip, rotation, (unsigned int)t->rotationNext);

        if (a == 0 || b == 0) {
            return;
        }
        if (slerp) {
            CQuatern first = {a[0], a[1], a[2], a[3]};
            CQuatern second = {b[0], b[1], b[2], b[3]};

            Graphu64_InterpolateQuaternionArc(out, t->frameBlend, &first, &second);
        } else {
            out->x = a[0] + t->frameBlend * (b[0] - a[0]);
            out->y = a[1] + t->frameBlend * (b[1] - a[1]);
            out->z = a[2] + t->frameBlend * (b[2] - a[2]);
            out->w = a[3] + t->frameBlend * (b[3] - a[3]);
        }
    }
}

static inline void quatToMtx(PoseMatrix m, CQuatern *q, CVector3 *t) {
    f32 xx = q->x * q->x;
    f32 yy = q->y * q->y;
    f32 zz = q->z * q->z;
    f32 ww = q->w * q->w;
    f32 xy = 2.0f * q->x * q->y;
    f32 wz = 2.0f * q->w * q->z;
    f32 xz = 2.0f * q->x * q->z;
    f32 wy = 2.0f * q->w * q->y;
    f32 yz = 2.0f * q->y * q->z;
    f32 wx = 2.0f * q->w * q->x;

    m[0][0] = ww + xx - yy - zz;
    m[0][1] = xy + wz;
    m[0][2] = xz - wy;
    m[0][3] = 0.0f;
    m[1][0] = xy - wz;
    m[1][1] = ww - xx + yy - zz;
    m[1][2] = yz + wx;
    m[1][3] = 0.0f;
    m[2][0] = xz + wy;
    m[2][1] = yz - wx;
    m[2][2] = ww - xx - yy + zz;
    m[2][3] = 0.0f;
    m[3][0] = t->x;
    m[3][1] = t->y;
    m[3][2] = t->z;
    m[3][3] = 1.0f;
}

/** Converts a float to a 32 bit word, truncating toward zero and saturating at the word limits. */
static u32 R_F32ToU32(f32 value) {
    if (isnan(value)) return 0x7FFFFFFFu;
    if (value >= 4294967296.0f) return 0xFFFFFFFFu;
    if (value <= -2147483648.0f) return 0x80000000u;
    return value < 0.0f ? (u32)(s32)value : (u32)value;
}

static inline void packMtx(u32 *out, PoseMatrix m) {
    u32 *hi = out;
    u32 *lo = out + 8;
    u32 e1;
    u32 e2;

        e1 = R_F32ToU32(m[0][0]);
        e2 = R_F32ToU32(m[0][1]);
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[0][2]);
        e2 = 0;
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[1][0]);
        e2 = R_F32ToU32(m[1][1]);
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[1][2]);
        e2 = 0;
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[2][0]);
        e2 = R_F32ToU32(m[2][1]);
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[2][2]);
        e2 = 0;
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[3][0]);
        e2 = R_F32ToU32(m[3][1]);
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);
        e1 = R_F32ToU32(m[3][2]);
        e2 = 65536;
        *hi++ = (e1 & 0xFFFF0000u) | (e2 >> 16);
        *lo++ = (e1 << 16) | (e2 & 0xFFFFu);

}

enum { SHADOW_POSES = 16, SHADOW_BONES = 128 };

/** How far outside the view a fighter still casts a shadow into it, in world units. No shadow is thrown farther. */
static constexpr f32 SHADOW_REACH = 300.0f;

/** The bone matrices of the fighters that only cast, apart from the pool of the drawn ones, which they must not empty. */
static struct {
    const LevelActor *actor;
    s32 frame;
    _Alignas(16) u8 bones[2][SHADOW_BONES][64];
} s_shadowPoses[SHADOW_POSES];

/** The pose being built only casts: it draws no random number, spawns nothing and counts no twist down. */
static bool s_shadowOnly;

/** A view of the world is drawn. The step made every pose with its effects, so a pose built now, as on a paused frame,
 *  shows the same twists and changes nothing. */
static bool s_forPicture;

/** Marks the poses built from now on as made for a picture of the world alone. */
void Gobjinst_PoseForPicture(bool on);
void Gobjinst_PoseForPicture(bool on) {
    s_forPicture = on;
}

/**
 * Finds the bone storage of a fighter that only casts.
 *
 * @param actor The fighter.
 * @param count Its bones.
 * @return The storage of this frame, or NULL when every place is taken.
 */
static void *shadow_bones(const LevelActor *actor, s32 count) {
    s32 at = -1;

    if (count <= 0 || count > SHADOW_BONES) {
        return NULL;
    }
    for (s32 i = 0; i < SHADOW_POSES; i++) {
        if (s_shadowPoses[i].actor == actor) {
            at = i;
            break;
        }
        if (at < 0 && (s_shadowPoses[i].actor == NULL || s_shadowPoses[i].frame != g_gameFrameCounter)) {
            at = i;
        }
    }
    if (at < 0) {
        return NULL;
    }
    s_shadowPoses[at].actor = actor;
    s_shadowPoses[at].frame = g_gameFrameCounter;
    return s_shadowPoses[at].bones[(u32)g_lightingBufferIndex & 1u];
}

s32 Gobjinst_BuildActorPose(LevelActor *actor, void *modelPack, void *model) {
    PoseMatrix mtx[129];
    CVector3 pos;
    Shared_PoseContext ctx;
    AnimInfo tracks[2];
    Shared_PoseFlags f;
    PoseMatrix m;
    CVector3 trans;
    CVector3 posA;
    CVector3 posB;
    CQuatern rot;
    CQuatern rotA;
    CQuatern rotB;
    CVector3 scale;
    SharedPlayer *world;
    void **mem;
    struct Anim *animA;
    struct Anim *animB;
    s32 id0;
    s32 id1;
    s32 id2;
    s32 id3;
    s32 id4;
    s32 count;
    s32 kind;
    PoseMatrix *parent;
    u32 *out;
    s32 scaled;
    s32 ret;
    s32 skip;
    s32 isRoot;
    s32 isKind9;
    s32 i;
    PoseMatrix *cur;
    s32 flags;
    uint32_t modelKey;

    world = 0;
    modelKey = Geometry_ModelBlockKey(modelPack);
    ctx.parts = Geometry_ModelHitboxes(modelKey);
    if (ctx.parts == NULL) {
        actor->animationMatrices = 0;
        return 0;
    }
    count = ((Shared_PosePartTable *)(ctx.parts))->count;
#line 297
    if (count < 0 || count > 128) {
        actor->animationMatrices = 0;
        return 0;
    }
#line 297
    actor->animationMatrices = s_shadowOnly ? shadow_bones(actor, count) : Map_ReserveEntries(count);
    if (actor->animationMatrices == 0) {
        return 0;
    }
    ret = 0;
    isRoot = actor->flags & 1;
    isKind9 = ((Shared_PoseModel *)(actor->definition))->kind == 9;
#line 304
    mem = Cache_RequestResource(0, (u32)actor->resourceKey, (u32)actor->resourceKey, ((actor->stateE6 * 4) + 15) & ~7, 4, 0, 0, &g_actorRotationBlendAndResourceTuning + 4, 0);
    skip = ret;
    if (mem != 0) {
        animA = &actor->currentTrack;
        animB = &actor->previousTrack;
        Gastate_SwitchRequestedAnimation(animA, (uintptr_t)*mem, actor->resourceKey, 0, 0, 0);
        if (Gastate_IsAnimationResourceRetained(animA)) {
            if (actor->flags & 0x400) {
                Gastate_SwitchRequestedAnimation(animB, (uintptr_t)*mem, actor->resourceKey, 0, 0, 0);
                f.blend = Gastate_IsAnimationResourceRetained(animB);
            } else {
                f.blend = 0;
            }
            ((ctx.actor) = (actor));
#line 318
            ctx.handle = actor->animationMatrices;
            ctx.mtx = &mtx[1];
            ctx.model = model;
            ((ctx.modelPack) = (modelPack));
#line 322
            ((ctx.animA) = (animA));
#line 323
            ((ctx.animB) = (animB));
#line 324
            f.frame = (!isRoot || isKind9) && !skip;
            Gastate_PrepareAnimationFrames(&actor->currentTrack, &tracks[0]);
            Gastate_PrepareAnimationFrames(&actor->previousTrack, &tracks[1]);
            kind = ((Shared_PoseModel *)(actor->definition))->kind;
#line 328
            scaled = 0;
            scale.x = 1.0f;
            scale.y = 1.0f;
            scale.z = 1.0f;
            flags = actor->flags;
            if (flags & 0x300000) {
                if (flags & 0x100000) {
                    world = ((SharedPlayer *)(actor->behavior.animation));
#line 336
                    if (world->reserve != 1.0f) {
                        scaled = 1;
                        if (world->reserve > 1.0f) {
                            scale.x = world->reserve;
                            scale.y = world->reserve * 1.5f;
                        } else {
                            scale.x = world->reserve;
                            scale.y = world->reserve;
                            scale.z = world->reserve;
                        }
                    }
                    f.frame = 1;
                } else {
                    f.frame = 0;
                }
                if (Cinema_IsSequenceInWindow()) {
                    f.frame = 0;
                }
            }
            if (!Cinema_IsSequenceInWindow() && ((animA->active == 0 && animB->active == 0) || kind == 1)) {
                f.mode = 0;
            } else {
                f.mode = 1;
            }
            if (!(actor->flags & 0x200000) && (kind == 1 || kind == 11)) {
                if (g_gameSettings.flags & 0x100) {
                    id0 = 195;
                    id1 = 199;
                    id2 = 194;
                    id3 = 198;
                } else {
                    id0 = -1;
                    id1 = -1;
                    id2 = -1;
                    id3 = -1;
                }
                id4 = -1;
                if (g_gameSettings.flags & 0x20) {
                    id4 = 1;
                }
                if (g_gameSettings.flags & 0x80) {
                    scaled = 1;
                    Graphu64_ScaleVector(&scale, &scale, 0.5f);
                }
            } else {
                id0 = -1;
                id1 = -1;
                id2 = -1;
                id3 = -1;
                id4 = -1;
            }
            mtx[0][0][0] = (*(Mtx *)actor->transform).right.x * 65536.0f;
            mtx[0][1][0] = (*(Mtx *)actor->transform).up.x * 65536.0f;
            mtx[0][2][0] = (*(Mtx *)actor->transform).forward.x * 65536.0f;
            mtx[0][3][0] = (*(Mtx *)actor->transform).m30 * 65536.0f;
            mtx[0][0][1] = (*(Mtx *)actor->transform).right.y * 65536.0f;
            mtx[0][1][1] = (*(Mtx *)actor->transform).up.y * 65536.0f;
            mtx[0][2][1] = (*(Mtx *)actor->transform).forward.y * 65536.0f;
            mtx[0][3][1] = (*(Mtx *)actor->transform).m31 * 65536.0f;
            mtx[0][0][2] = (*(Mtx *)actor->transform).right.z * 65536.0f;
            mtx[0][1][2] = (*(Mtx *)actor->transform).up.z * 65536.0f;
            mtx[0][2][2] = (*(Mtx *)actor->transform).forward.z * 65536.0f;
            mtx[0][3][2] = (*(Mtx *)actor->transform).m32 * 65536.0f;
            mtx[0][0][3] = mtx[0][1][3] = mtx[0][2][3] = 0.0f;
            mtx[0][3][3] = 65536.0f;
            out = ((void *)(uintptr_t)(actor->animationMatrices));
            if (!out) {
                Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
                actor->animationMatrices = 0;
                return 0;
            }
#line 402
            i = 0;
            cur = &mtx[1];
            for (; i < count; cur++, out += 16, i++) {
                Shared_PosePartEntry *entry;
                s32 partFlags;

                ctx.index = i;
                entry = (Shared_PosePartEntry *)(void *)&((Shared_PosePartTable *)(ctx.parts))->data[i * ((Shared_PosePartTable *)(ctx.parts))->stride];
#line 411
                ((ctx.part) = (entry));
#line 412
                /* Only the root (-1) and earlier parts are posed, so any other parent in the pack is the root. */
                parent = &mtx[(entry->u.b.parent >= -1 && entry->u.b.parent < i ? entry->u.b.parent : -1) + 1];
                partFlags = entry->u.b.flags;
                trackPos(&tracks[0], i, &posA);
                trackRot(&tracks[0], i, &rotA, f.mode);
                if (f.blend) {
                    trackPos(&tracks[1], i, &posB);
                    trackRot(&tracks[1], i, &rotB, f.mode);
                    {
                        f32 t = actor->blend;

                        trans.x = posB.x + t * (posA.x - posB.x);
                        trans.y = posB.y + t * (posA.y - posB.y);
                        trans.z = posB.z + t * (posA.z - posB.z);
                    }
                    Graphu64_InterpolateQuaternionArc(&rot, actor->blend, &rotB, &rotA);
                } else {
                    trans = posA;
                    rot = rotA;
                }
                if (f.frame) {
                    f.frame = 0;
                    trans.x = trans.y = 0.0f;
                }
                quatToMtx(m, &rot, &trans);
                if (actor->behavior.updateAngle != 0) {
                    actor->behavior.updateAngle(m, &ctx);
                }
                Graphu64_MultiplyAffineMatrices(*cur, m, *parent);
                if (s_shadowOnly) {
                    /* The twists of a hit count down and draw random numbers, so they wait for a drawn pose. */
                } else if (actor->behavior.state12) {
                    s32 n = 0;
                    if (actor->behavior.state14[0] == i) {
                        n = 4;
                    }
                    if (actor->behavior.state14[1] == i) {
                        n = 3;
                    }
                    if (actor->behavior.state14[2] == i) {
                        n = 2;
                    }
                    if (actor->behavior.state14[3] == i) {
                        n = 1;
                    }
                    if (n != 0 && ((uintptr_t)(actor->behavior.updateAngle))!= 0) {
#line 455
                        twistPart(&actor->behavior, *cur, n, i, !s_forPicture && Game_AuthoredFrameDue());
                    }
                } else if (!s_forPicture && i != 0 && world != 0 && world->impactTwistPending != 0 && ((uintptr_t)(ctx.part))!= 0 &&
#line 458
                           ModelBoneFlags_AllowImpactTwist(((Shared_PosePartEntry *)(ctx.part))->u.b.flags)) {
#line 459
                    if ((actor->flags & 0x1000000) && ((uintptr_t)(actor->alternateAnimationMatrices))!= 0) {
#line 460
                        PoseMatrix bone;
                        CVector3 r = randVec();

                        Graphu64_ConvertMatrixToFloat(bone, ((u8 *)(actor->alternateAnimationMatrices))+ i * 64);
#line 464
                        Gobjinst_ApplyImpactBoneTwist(actor, &actor->behavior, bone, actor->position0, r, i);
                    }
                    world->impactTwistPending = 0;
                }
                if (actor->flags & 0x800000) {
                    Gobjinst_ApplyTimedMatrixWobble(actor, partFlags, *cur);
                }
                if (partFlags == id0) {
                    id0 = -1;
                    ScaleMatrixLocal(*cur, 2.0f, 2.0f, 2.0f);
                } else if (partFlags == id1) {
                    id1 = -1;
                    ScaleMatrixLocal(*cur, 2.0f, 2.0f, 2.0f);
                } else if (partFlags == id2) {
                    id2 = -1;
                    ScaleMatrixLocal(*cur, 2.0f, 2.0f, 2.0f);
                } else if (partFlags == id3) {
                    id3 = -1;
                    ScaleMatrixLocal(*cur, 2.0f, 2.0f, 2.0f);
                } else if (partFlags == id4) {
                    id4 = -1;
                    ScaleMatrixLocal(*cur, 3.0f, 3.0f, 3.0f);
                }
                if (scaled) {
                    CopyMatrix(m, *cur);
                    ScaleMatrixLocal(m, scale.x, scale.y, scale.z);
                    packMtx(out, m);
                } else {
                    packMtx(out, *cur);
                }
                {
                    const PoseMatrix *src = scaled ? &m : cur;
                    const float inv_fix = 1.0f / 65536.0f;
                    float bone_f32[16];
                    int r;
                    for (r = 0; r < 4; ++r) {
                        bone_f32[r * 4 + 0] = (*src)[r][0] * inv_fix;
                        bone_f32[r * 4 + 1] = (*src)[r][1] * inv_fix;
                        bone_f32[r * 4 + 2] = (*src)[r][2] * inv_fix;
                        bone_f32[r * 4 + 3] = (r == 3) ? 1.0f : 0.0f;
                    }
                    R_InterpGlobalRecord((uint64_t)(uintptr_t)actor, R_INTERP_ACTOR_BONE, (uint32_t)i,
                                         ((uint64_t)(uint32_t)actor->resourceKey << 16) | (uint32_t)count,
                                         (uintptr_t)out, bone_f32, R_INTERP_FLAG_NONE);
                }
            }
            if (f.blend) {
                Gastate_ReleaseAnimationResource(animB);
            }
            Gastate_ReleaseAnimationResource(animA);
            switch (kind) {
                case 4:
                    actor->eyeHeight = ((Shared_PoseModel *)(actor->definition))->verticalOffset;
#line 516
                    break;
                case 1:
                case 11: {
                    f32 h = Gobjinst_GetActorHeight(actor);

                    actor->eyeHeight = mtx[1][3][1] * (1.0f / 65536.0f) - actor->position0.y - h * 0.5f;
                    if (actor->eyeHeight < 0.0f) {
                        actor->eyeHeight = 0.0f;
                    }
                    if ((actor->flags & 0x20000000) && ((uintptr_t)(actor->model))!= 0 && (((StateFlags *)(actor->model))->flags & 0x40)) {
#line 526
                        f32 ground = Graphu64_GetTrianglePlaneHeight(((StateFlags *)(actor->model)), actor->position0.x, actor->position0.z);
#line 527
                        f32 d = actor->position0.y + actor->eyeHeight + h;

                        d -= ground;

                        if (d > 0.0f) {
                            mtx[1][3][1] -= d * 65536.0f;
                            actor->eyeHeight -= d;
                        }
                    }
                    break;
                }
                default:
                    actor->eyeHeight = 0.0f;
                    break;
            }
            if (actor->renderFlags != 0 && !s_shadowOnly && !s_forPicture) {
                s32 bit = 1 << actor->team;

                if (actor->behavior.handle & bit) {
                    Shared_PosePartTable *table = Geometry_ModelAttachments(modelKey);
                    s32 n = table != NULL ? table->count : 0;

                    if (n != 0) {
                        u8 *data = table->data;

                        Ghot_DispatchAttachmentEffects(data, n, &mtx[1], actor, ctx.parts);
                    }
                }
            }
            if (actor->state13B && !s_shadowOnly && !s_forPicture) {
                Fx_AddActorRibbonSamples((RibbonWorld *)(void *)&g_actorParticleScene, actor, (char *)&mtx[1]);
#line 558
            }
            if (!(actor->flags & 8)) {
                pos = actor->position0;
                pos.y += actor->eyeHeight;
                pos.y += Gobjinst_GetActorHeight(actor) * 0.5f;
                Scene_SampleWorldLighting(&g_world, &pos, (void *)&actor->lighting[g_lightingBufferIndex]);
            }
            ret = 1;
            actor->flags |= 0x200;
        }
        Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
    }
    if (!ret) {
        actor->animationMatrices = 0;
    }
    return ret;
}

#include "COMMON/VIEWFLAGS.H"
extern char s_actorModelVariantResourceTag[];

extern void *Gobjinst_RequestAnimatedModelVariant(LevelActor *, s32);
extern s32 Visdata_TestBoxAgainstFrustum(void *, void *);
extern void TextLoad_ResetTextureCache(void);
/**
 * Tells whether an actor outside the view can cast a shadow into it.
 *
 * @param object The actor.
 * @param camera The view.
 * @return True for a fighter no farther outside the view than a shadow is thrown.
 */
/* A platform hangs or moves over a floor, so its shadow falls further down than that of a fighter. */
enum { ACTOR_PLATFORM = 1602 };
static constexpr f32 PLATFORM_THROW = 540.0f;

extern void R_ModelElevated(bool on);

void Gobjinst_StepBegin(const LevelActor *object) {
    const float place[3] = {object->position0.x, object->position0.y, object->position0.z};
    float step[3];
    R_InterpGlobalRecordPlace((uint64_t)(uintptr_t)object, 0, place);
    (void)R_InterpGlobalStep((uint64_t)(uintptr_t)object, step);
    Geometry_StepSet(step);
}

/** Runs the drawer of an actor on its way. The models of an actor glide by the poses published under its name, and its
 * effects and contact shadow by its step. A platform is level geometry that moves and takes the step alone. A preview
 * keeps the name its menu gave it. */
static void draw_actor(LevelActor *object, ActorRenderSettings *context) {
    const bool platform = object->type == ACTOR_PLATFORM;
    GeometryPoseName outer = {0};
    Geometry_PoseNameGet(&outer);
    Gobjinst_StepBegin(object);
    if (platform) {
        R_ModelElevated(true);
    } else if (!outer.preview) {
        Geometry_PoseOwner(object);
    }
    object->behavior.draw(object, &object->behavior, context);
    if (platform) {
        R_ModelElevated(false);
    }
    Geometry_PoseNameSet(&outer);
    Geometry_StepSet(NULL);
}

static bool casts_into_view(const LevelActor *object, GameplayCamera *camera) {
    const s32 kind = ((Shared_PoseModel *)(object->definition))->kind;
    CVector3 reach[2] = {object->bounds.min, object->bounds.max};

    const bool platform = object->type == ACTOR_PLATFORM;

    if ((kind != 1 && kind != 11 && !platform) || R_LightsShadowQuality() == R_SHADOW_OFF) {
        return false;
    }
    reach[0].x -= SHADOW_REACH;
    reach[0].y -= platform ? PLATFORM_THROW : SHADOW_REACH;
    reach[0].z -= SHADOW_REACH;
    reach[1].x += SHADOW_REACH;
    reach[1].y += SHADOW_REACH;
    reach[1].z += SHADOW_REACH;
    return Visdata_TestBoxAgainstFrustum((char *)&camera->clipPlanes, reach) != 0;
}

/**
 * Draws a fighter outside the view for its shadow alone. The view clips the body away, and the match reads the actor as
 * if it had not been drawn.
 *
 * @param object The fighter.
 * @param camera The view.
 * @param model Its model section.
 */
static void draw_shadow_only(LevelActor *object, GameplayCamera *camera, void *model) {
    void *const variant = Gobjinst_RequestAnimatedModelVariant(object, object->team);
    ActorRenderSettings context;

    if (variant == NULL) {
        return;
    }
    const s32 flags = object->flags;
    const f32 eye = object->eyeHeight;
    void *const matrices = (void *)object->animationMatrices;
    const s32 handle = object->behavior.handle;
    const s8 team = object->team;

    /* A split screen may have posed it for another view, which is then the pose of its shadow. */
    s_shadowOnly = true;
    if (((u32)flags & 0x200u) != 0 || Gobjinst_BuildActorPose(object, *(void **)variant, model) != 0) {
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
        context.drawModel = 1;
        context.camera = camera;
        context.view = variant;
        context.pad = 0;
        draw_actor(object, &context);
    }
    s_shadowOnly = false;
    object->flags = flags;
    object->eyeHeight = eye;
    object->animationMatrices = matrices;
    object->behavior.handle = handle;
    object->team = team;
    Cache_UnlockResource(0, variant);
}

void Gobjinst_DrawVisibleCachedActor(LevelActor *object, GameplayCamera *camera) {
    void **mem;
    void *model;
    void *first;
    s32 visible;
    ActorRenderSettings context;


    if (!(object->flags & 0x40000) || object->behavior.draw == 0) {
        return;
    }
    if (!(object->flags & 0x2000)) {
        object->flags &= ~0x200;
        return;
    }
    mem = Cache_RequestResource(0, (u32)object->resource, (u32)object->resource, (u32)object->resourceFlags, 0, 0, 0, s_actorModelVariantResourceTag, 1);
    if (mem == 0) {
        return;
    }
    model = GetPackSection(((void *)(*(void **)mem)), 0);
#line 647
    if (g_gameSession.simFrozen != 0) {
        object->behavior.callback11C(object, &object->behavior);
        Graphu64_TransformBoundingBox((f32 (*)[4])object->transform, model, (ModelBoundingBox *)&object->bounds);
#line 650
    }
    visible = 1;
    if (!(object->flags & 0x200000)) {
        visible = 0;
        if (object->model == NULL || (camera->floorSurface & ((Node75 *)(object->model))->mask)) {
            if (camera->clipBounds[1].x > object->bounds.min.x && camera->clipBounds[0].x < object->bounds.max.x &&
                camera->clipBounds[1].z > object->bounds.min.z && camera->clipBounds[0].z < object->bounds.max.z &&
                camera->clipBounds[1].y > object->bounds.min.y && camera->clipBounds[0].y < object->bounds.max.y &&
                Visdata_TestBoxAgainstFrustum((char *)&((GameplayCamera *)camera)->clipPlanes, &object->bounds) != 0) {
                visible = 1;
            }
        }
    }
    if (visible == 0) {
        if (casts_into_view(object, camera)) {
            draw_shadow_only(object, camera, model);
        }
        Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
        return;
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
    first = Gobjinst_RequestAnimatedModelVariant(object, object->team);
    if (first == 0) {
        Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
        return;
    }
    if (!(object->flags & 0x200) &&
        !Gobjinst_BuildActorPose((LevelActor *)object, ((void *)(*(void **)first)), model)) {
#line 686
        Cache_UnlockResource(0, first);
        Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
        return;
    }
    context.drawModel = visible;
    ((context.camera) = (camera));
    ((context.view) = (first));
    context.pad = 0;
    draw_actor(object, &context);
#line 710
    Cache_UnlockResource(0, first);
    Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
