#include "ENGINE/BITS.H"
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

extern char g_actorRotationBlendAndResourceTuning[8];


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

    v.x = (f32)(Graphu64_NextRandom() % 100);
    v.y = (f32)(Graphu64_NextRandom() % 100);
    v.z = (f32)(Graphu64_NextRandom() % 100);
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
        const bool leads = counts && part->state14[0] == i;
        if (leads && Game_TimerStep(&part->twistSeconds, (float)g_tickSeconds, (float)GAME_AUTHORED_SECONDS)) {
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
            out->x = (f32)initial[0] * (1.0f / 32767.0f);
            out->y = (f32)initial[1] * (1.0f / 32767.0f);
            out->z = (f32)initial[2] * (1.0f / 32767.0f);
            out->w = (f32)initial[3] * (1.0f / 32767.0f);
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
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[0][2]);
        e2 = 0;
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[1][0]);
        e2 = R_F32ToU32(m[1][1]);
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[1][2]);
        e2 = 0;
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[2][0]);
        e2 = R_F32ToU32(m[2][1]);
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[2][2]);
        e2 = 0;
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[3][0]);
        e2 = R_F32ToU32(m[3][1]);
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);
        e1 = R_F32ToU32(m[3][2]);
        e2 = 65536;
        *hi++ = ((u32)e1 & 0xFFFF0000U) | (e2 >> 16U);
        *lo++ = (e1 << 16U) | ((u32)e2 & 0xFFFFU);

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
        const bool unused = s_shadowPoses[i].actor == NULL || s_shadowPoses[i].frame != g_gameFrameCounter;
        if (at < 0 && unused) {
            at = i;
        }
    }
    if (at < 0) {
        return NULL;
    }
    s_shadowPoses[at].actor = actor;
    s_shadowPoses[at].frame = g_gameFrameCounter;
    return s_shadowPoses[at].bones[(u32)g_lightingBufferIndex & 1U];
}

/** What one pose build carries from part to part. */
typedef struct PoseBuild {
    LevelActor *actor;
    Shared_PoseContext ctx;
    AnimInfo tracks[2];
    Shared_PoseFlags flags;
    PoseMatrix mtx[129]; /* the root of the actor, then one for each part */
    s32 enlarged[5];     /* the part flags still to enlarge, -1 for none */
    CVector3 scale;
    s32 scaled;
    SharedPlayer *fighter;
    s32 count;
} PoseBuild;

/* A fighter keeps its place on the ground and takes the size its reserve gives it. */
static void pose_fighter(PoseBuild *build) {
    const LevelActor *actor = build->actor;
    if (!((u32)actor->flags & 0x300000U)) {
        return;
    }
    if (!((u32)actor->flags & 0x100000U)) {
        build->flags.frame = 0;
    } else {
        build->fighter = ((SharedPlayer *)(actor->behavior.animation));
        const f32 reserve = build->fighter->reserve;
        if (reserve != 1.0f) {
            build->scaled = 1;
            build->scale.x = reserve;
            build->scale.y = reserve;
            if (reserve > 1.0f) {
                build->scale.y = reserve * 1.5f;
            } else {
                build->scale.z = reserve;
            }
        }
        build->flags.frame = 1;
    }
    if (Cinema_IsSequenceInWindow()) {
        build->flags.frame = 0;
    }
}

/* The parts the cheats of the game enlarge, and the small size. */
static void pose_cheats(PoseBuild *build, s32 kind) {
    static const s32 largeParts[4] = {195, 199, 194, 198};
    for (s32 k = 0; k < 5; k++) {
        build->enlarged[k] = -1;
    }
    const bool creature = kind == 1 || kind == 11;
    if (((u32)build->actor->flags & 0x200000U) || !creature) {
        return;
    }
    if ((u32)g_gameSettings.flags & 0x100U) {
        for (s32 k = 0; k < 4; k++) {
            build->enlarged[k] = largeParts[k];
        }
    }
    if ((u32)g_gameSettings.flags & 0x20U) {
        build->enlarged[4] = 1;
    }
    if ((u32)g_gameSettings.flags & 0x80U) {
        build->scaled = 1;
        Graphu64_ScaleVector(&build->scale, &build->scale, 0.5f);
    }
}

/* The matrix of the actor, which every root part hangs from. */
static void pose_root(PoseBuild *build) {
    const Mtx *transform = (const Mtx *)build->actor->transform;
    PoseMatrix *root = &build->mtx[0];
    (*root)[0][0] = transform->right.x * 65536.0f;
    (*root)[1][0] = transform->up.x * 65536.0f;
    (*root)[2][0] = transform->forward.x * 65536.0f;
    (*root)[3][0] = transform->m30 * 65536.0f;
    (*root)[0][1] = transform->right.y * 65536.0f;
    (*root)[1][1] = transform->up.y * 65536.0f;
    (*root)[2][1] = transform->forward.y * 65536.0f;
    (*root)[3][1] = transform->m31 * 65536.0f;
    (*root)[0][2] = transform->right.z * 65536.0f;
    (*root)[1][2] = transform->up.z * 65536.0f;
    (*root)[2][2] = transform->forward.z * 65536.0f;
    (*root)[3][2] = transform->m32 * 65536.0f;
    (*root)[0][3] = (*root)[1][3] = (*root)[2][3] = 0.0f;
    (*root)[3][3] = 65536.0f;
}

/* The translation and rotation of a part, between the two clips while one blends into the other. */
static void blend_part(PoseBuild *build, s32 i, CVector3 *trans, CQuatern *rot) {
    CVector3 posA;
    CVector3 posB;
    CQuatern rotA;
    CQuatern rotB;

    trackPos(&build->tracks[0], i, &posA);
    trackRot(&build->tracks[0], i, &rotA, build->flags.mode);
    if (!build->flags.blend) {
        *trans = posA;
        *rot = rotA;
        return;
    }
    trackPos(&build->tracks[1], i, &posB);
    trackRot(&build->tracks[1], i, &rotB, build->flags.mode);
    const f32 t = build->actor->blend;
    trans->x = posB.x + t * (posA.x - posB.x);
    trans->y = posB.y + t * (posA.y - posB.y);
    trans->z = posB.z + t * (posA.z - posB.z);
    Graphu64_InterpolateQuaternionArc(rot, build->actor->blend, &rotB, &rotA);
}

/* The place of a part among the four a hit twists, strongest first, 0 for none. */
static s32 twist_rank(const Dest *behavior, s32 i) {
    s32 rank = 0;
    for (s32 k = 0; k < 4; k++) {
        if (behavior->state14[k] == i) {
            rank = 4 - k;
        }
    }
    return rank;
}

/* Twists the struck part by the hit that waits on the fighter. */
static void twist_by_impact(PoseBuild *build, s32 i) {
    LevelActor *actor = build->actor;
    PoseMatrix bone;
    const CVector3 turn = randVec();

    Graphu64_ConvertMatrixToFloat(bone, ((u8 *)(actor->alternateAnimationMatrices)) + (ptrdiff_t)i * 64);
    Gobjinst_ApplyImpactBoneTwist(actor, &actor->behavior, bone, actor->position0, turn, i);
}

/* Whether the fighter has a hit that waits for this part to twist. */
static bool takes_impact(const PoseBuild *build, s32 i) {
    const bool posed = !s_forPicture && i != 0 && build->fighter != 0;
    if (!posed || build->fighter->impactTwistPending == 0 || build->ctx.part == 0) {
        return false;
    }
    return ModelBoneFlags_AllowImpactTwist(((const Shared_PosePartEntry *)(build->ctx.part))->u.b.flags);
}

/* Applies the twists of hits to a part. They count down and draw random numbers, so they wait for a drawn pose. */
static void twist_hit_part(PoseBuild *build, s32 i, PoseMatrix cur) {
    LevelActor *actor = build->actor;
    if (s_shadowOnly) {
        return;
    }
    if (actor->behavior.state12) {
        const s32 rank = twist_rank(&actor->behavior, i);
        if (rank != 0 && ((uintptr_t)(actor->behavior.updateAngle)) != 0) {
            twistPart(&actor->behavior, cur, rank, i, !s_forPicture);
        }
        return;
    }
    if (!takes_impact(build, i)) {
        return;
    }
    if (((u32)actor->flags & 0x1000000U) && ((uintptr_t)(actor->alternateAnimationMatrices)) != 0) {
        twist_by_impact(build, i);
    }
    build->fighter->impactTwistPending = 0;
}

/* Enlarges a part once for the first cheat that names its flags. */
static void enlarge_part(s32 *enlarged, s32 partFlags, PoseMatrix cur) {
    for (s32 k = 0; k < 5; k++) {
        if (partFlags == enlarged[k]) {
            const f32 size = k == 4 ? 3.0f : 2.0f;
            enlarged[k] = -1;
            ScaleMatrixLocal(cur, size, size, size);
            return;
        }
    }
}

/* Packs the matrix of a part and publishes its pose. */
static void store_part(const PoseBuild *build, s32 i, PoseMatrix *cur, u32 *out) {
    PoseMatrix sized;
    PoseMatrix *shown = cur;
    const float inv_fix = 1.0f / 65536.0f;
    float bone_f32[16];
    int r;

    if (build->scaled) {
        CopyMatrix(sized, *cur);
        ScaleMatrixLocal(sized, build->scale.x, build->scale.y, build->scale.z);
        shown = &sized;
    }
    packMtx(out, *shown);
    for (r = 0; r < 4; ++r) {
        bone_f32[r * 4 + 0] = (*shown)[r][0] * inv_fix;
        bone_f32[r * 4 + 1] = (*shown)[r][1] * inv_fix;
        bone_f32[r * 4 + 2] = (*shown)[r][2] * inv_fix;
        bone_f32[r * 4 + 3] = (r == 3) ? 1.0f : 0.0f;
    }
    R_InterpGlobalRecord((uint64_t)(uintptr_t)build->actor, R_INTERP_ACTOR_BONE, (uint32_t)i,
                         ((uint64_t)(uint32_t)build->actor->resourceKey << 16U) | (uint32_t)build->count,
                         (uintptr_t)out, bone_f32, R_INTERP_FLAG_NONE);
}

static void pose_part(PoseBuild *build, s32 i, u32 *out) {
    LevelActor *actor = build->actor;
    Shared_PosePartTable *table = (Shared_PosePartTable *)(build->ctx.parts);
    Shared_PosePartEntry *entry = (Shared_PosePartEntry *)(void *)&table->data[(ptrdiff_t)i * table->stride];
    PoseMatrix *cur = &build->mtx[1 + i];
    PoseMatrix local;
    CVector3 trans;
    CQuatern rot;

    build->ctx.index = i;
    build->ctx.part = entry;
    /* Only the root (-1) and earlier parts are posed, so any other parent in the pack is the root. */
    const bool earlier = entry->u.b.parent >= -1 && entry->u.b.parent < i;
    PoseMatrix *parent = &build->mtx[(earlier ? entry->u.b.parent : -1) + 1];
    const s32 partFlags = entry->u.b.flags;
    blend_part(build, i, &trans, &rot);
    if (build->flags.frame) {
        build->flags.frame = 0;
        trans.x = trans.y = 0.0f;
    }
    quatToMtx(local, &rot, &trans);
    if (actor->behavior.updateAngle != 0) {
        actor->behavior.updateAngle(local, &build->ctx);
    }
    Graphu64_MultiplyAffineMatrices(*cur, local, *parent);
    twist_hit_part(build, i, *cur);
    if ((u32)actor->flags & 0x800000U) {
        Gobjinst_ApplyTimedMatrixWobble(actor, partFlags, *cur);
    }
    enlarge_part(build->enlarged, partFlags, *cur);
    store_part(build, i, cur, out);
}

/* The eye of a fighter or creature, kept above the floor it stands on. */
static void settle_creature_eye(LevelActor *actor, PoseMatrix *first) {
    const f32 height = Gobjinst_GetActorHeight(actor);

    actor->eyeHeight = (*first)[3][1] * (1.0f / 65536.0f) - actor->position0.y - height * 0.5f;
    if (actor->eyeHeight < 0.0f) {
        actor->eyeHeight = 0.0f;
    }
    if (((u32)actor->flags & 0x20000000U) && ((uintptr_t)(actor->model)) != 0 && ((u32)((StateFlags *)(actor->model))->flags & 0x40U)) {
        const f32 ground = Graphu64_GetTrianglePlaneHeight(((StateFlags *)(actor->model)), actor->position0.x, actor->position0.z);
        const f32 sunk = actor->position0.y + actor->eyeHeight + height - ground;

        if (sunk > 0.0f) {
            (*first)[3][1] -= sunk * 65536.0f;
            actor->eyeHeight -= sunk;
        }
    }
}

static void settle_eye(LevelActor *actor, s32 kind, PoseMatrix *first) {
    switch (kind) {
    case 4:
        actor->eyeHeight = ((Shared_PoseModel *)(actor->definition))->verticalOffset;
        break;
    case 1:
    case 11:
        settle_creature_eye(actor, first);
        break;
    default:
        actor->eyeHeight = 0.0f;
        break;
    }
}

/* Sends what the attachments of the model show for the flags of the actor. */
static void send_attachment_effects(PoseBuild *build, uint32_t modelKey) {
    LevelActor *actor = build->actor;
    if (actor->renderFlags == 0 || s_shadowOnly || s_forPicture) {
        return;
    }
    if (!BITS_HAS(actor->behavior.handle, 1U << (u32)actor->team)) {
        return;
    }
    Shared_PosePartTable *table = Geometry_ModelAttachments(modelKey);
    if (table != NULL && table->count != 0) {
        Ghot_DispatchAttachmentEffects(table->data, table->count, &build->mtx[1], actor, build->ctx.parts);
    }
}

/* What a posed actor shows: its eye, its attachments, its ribbons and the light it takes. */
static void finish_pose(PoseBuild *build, s32 kind, uint32_t modelKey) {
    LevelActor *actor = build->actor;
    settle_eye(actor, kind, &build->mtx[1]);
    send_attachment_effects(build, modelKey);
    if (actor->state13B && !s_shadowOnly && !s_forPicture) {
        Fx_AddActorRibbonSamples(&g_actorParticleScene, actor, (char *)&build->mtx[1]);
    }
    if (!((u32)actor->flags & 8U)) {
        CVector3 pos = actor->position0;
        pos.y += actor->eyeHeight;
        pos.y += Gobjinst_GetActorHeight(actor) * 0.5f;
        Scene_SampleWorldLighting(&g_world, &pos, (void *)&actor->lighting[g_lightingBufferIndex]);
    }
}

/* Picks the frames of the two clips and how the parts follow them. */
static void pose_tracks(PoseBuild *build, s32 kind) {
    LevelActor *actor = build->actor;
    const bool root = ((u32)actor->flags & 1U) != 0;
    const bool still = actor->currentTrack.active == 0 && actor->previousTrack.active == 0;
    const bool rests = still || kind == 1;

    build->flags.frame = !root || ((Shared_PoseModel *)(actor->definition))->kind == 9;
    Gastate_PrepareAnimationFrames(&actor->currentTrack, &build->tracks[0]);
    Gastate_PrepareAnimationFrames(&actor->previousTrack, &build->tracks[1]);
    pose_fighter(build);
    build->flags.mode = 1;
    if (!Cinema_IsSequenceInWindow() && rests) {
        build->flags.mode = 0;
    }
}

/* Poses every part from the clips of the resource. Tells whether the actor has a pose. */
static bool pose_parts(PoseBuild *build, void **mem, void *modelPack, void *model, uint32_t modelKey) {
    LevelActor *actor = build->actor;
    struct Anim *animA = &actor->currentTrack;
    struct Anim *animB = &actor->previousTrack;

    Gastate_SwitchRequestedAnimation(animA, (uintptr_t)*mem, actor->resourceKey, 0, 0, 0);
    if (!Gastate_IsAnimationResourceRetained(animA)) {
        return false;
    }
    build->flags.blend = 0;
    if ((u32)actor->flags & 0x400U) {
        Gastate_SwitchRequestedAnimation(animB, (uintptr_t)*mem, actor->resourceKey, 0, 0, 0);
        build->flags.blend = Gastate_IsAnimationResourceRetained(animB);
    }
    build->ctx.actor = actor;
    build->ctx.handle = actor->animationMatrices;
    build->ctx.mtx = &build->mtx[1];
    build->ctx.model = model;
    build->ctx.modelPack = modelPack;
    build->ctx.animA = animA;
    build->ctx.animB = animB;
    const s32 kind = ((Shared_PoseModel *)(actor->definition))->kind;
    build->scaled = 0;
    build->scale = (CVector3){1.0f, 1.0f, 1.0f};
    build->fighter = 0;
    pose_tracks(build, kind);
    pose_cheats(build, kind);
    pose_root(build);
    u32 *out = ((void *)(uintptr_t)(actor->animationMatrices));
    if (!out) {
        return false;
    }
    for (s32 i = 0; i < build->count; i++, out += 16) {
        pose_part(build, i, out);
    }
    if (build->flags.blend) {
        Gastate_ReleaseAnimationResource(animB);
    }
    Gastate_ReleaseAnimationResource(animA);
    finish_pose(build, kind, modelKey);
    return true;
}

s32 Gobjinst_BuildActorPose(LevelActor *actor, void *modelPack, void *model) {
    PoseBuild build;
    s32 ret = 0;
    const uint32_t modelKey = Geometry_ModelBlockKey(modelPack);

    build.actor = actor;
    build.ctx.parts = Geometry_ModelHitboxes(modelKey);
    if (build.ctx.parts == NULL) {
        actor->animationMatrices = 0;
        return 0;
    }
    build.count = ((Shared_PosePartTable *)(build.ctx.parts))->count;
    if (build.count < 0 || build.count > 128) {
        actor->animationMatrices = 0;
        return 0;
    }
    actor->animationMatrices = s_shadowOnly ? shadow_bones(actor, build.count) : Map_ReserveEntries(build.count);
    if (actor->animationMatrices == 0) {
        return 0;
    }
    void **mem = (void **)Cache_RequestResource(0, (u32)actor->resourceKey, (u32)actor->resourceKey, (u32)((actor->stateE6 * 4) + 15) & ~7U, 4, 0, 0, g_actorRotationBlendAndResourceTuning + 4, 0);
    if (mem != 0) {
        if (pose_parts(&build, mem, modelPack, model, modelKey)) {
            ret = 1;
            BITS_SET(actor->flags, 0x200U);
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

    const bool caster = kind == 1 || kind == 11 || platform;
    if (!caster || R_LightsShadowQuality() == R_SHADOW_OFF) {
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
    if (((u32)flags & 0x200U) != 0 || Gobjinst_BuildActorPose(object, *(void **)variant, model) != 0) {
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
        context.drawModel = 1;
        context.camera = camera;
        context.view = (void **)variant;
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

static bool span_in_view(f32 low, f32 high, f32 viewLow, f32 viewHigh) {
    return viewHigh > low && viewLow < high;
}

/** Tells whether the bounds of an actor reach into the box of a view and its frustum. */
static bool bounds_in_view(LevelActor *object, GameplayCamera *camera) {
    const bool across = span_in_view(object->bounds.min.x, object->bounds.max.x, camera->clipBounds[0].x, camera->clipBounds[1].x) &&
                        span_in_view(object->bounds.min.z, object->bounds.max.z, camera->clipBounds[0].z, camera->clipBounds[1].z);
    return across && span_in_view(object->bounds.min.y, object->bounds.max.y, camera->clipBounds[0].y, camera->clipBounds[1].y) &&
           Visdata_TestBoxAgainstFrustum((char *)&camera->clipPlanes, &object->bounds) != 0;
}

/** Tells whether an actor is drawn in a view. An actor of one flag is drawn in every view. */
static bool actor_in_view(LevelActor *object, GameplayCamera *camera) {
    if ((u32)object->flags & 0x200000U) {
        return true;
    }
    if (object->model != NULL && !BITS_HAS(camera->floorSurface, ((Node75 *)(object->model))->mask)) {
        return false;
    }
    return bounds_in_view(object, camera);
}

void Gobjinst_DrawVisibleCachedActor(LevelActor *object, GameplayCamera *camera) {
    void **mem;
    void *model;
    void *first;
    ActorRenderSettings context;


    if (!((u32)object->flags & 0x40000U) || object->behavior.draw == 0) {
        return;
    }
    if (!((u32)object->flags & 0x2000U)) {
        return;
    }
    mem = (void **)Cache_RequestResource(0, (u32)object->resource, (u32)object->resource, (u32)object->resourceFlags, 0, 0, 0, s_actorModelVariantResourceTag, 1);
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
    if (!actor_in_view(object, camera)) {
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
    if (!((u32)object->flags & 0x200U) &&
        !Gobjinst_BuildActorPose((LevelActor *)object, ((void *)(*(void **)first)), model)) {
#line 686
        Cache_UnlockResource(0, first);
        Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
        return;
    }
    context.drawModel = 1;
    ((context.camera) = (camera));
    ((context.view) = ((void **)first));
    context.pad = 0;
    draw_actor(object, &context);
#line 710
    Cache_UnlockResource(0, first);
    Cache_UnlockResource(0, (struct CacheResourceNode *)mem);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
