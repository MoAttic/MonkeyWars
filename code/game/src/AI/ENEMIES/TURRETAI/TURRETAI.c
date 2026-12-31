#include <math.h>
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/OBJ.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "AI/ENEMIES/TURRETAI.H"
#include "include_asm.h"

/* TURRETAI.CPP */
/* SN debug stream left in us-rev1 (src/ragewars_debug_stream_us_rev1.c, ROM 0xE7092..0xF6880): function records at the retail vram */

extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

void MultiplyQuaternions(void *, void *, void *);

void ScaleMatrixLocal(void *, f32, f32, f32);

s32 Graphu64_LimitVectorLength(f32 *, f32);

extern void TranslateMatrix(void *, f32, f32, f32);

void Graphu64_MultiplyAffineMatrices(f32 *, f32 *, f32 *);

void SwapMatrixUpForward(struct Mtx *);

static inline void alignment_from_rider(f32 *matrix, Dest *rider) {
    CQuatern q;
    CVector3 aim;
    aim.x = rider->tilt.x;
    aim.y = rider->tilt.y;
    aim.z = rider->tilt.z;
    q = CVector3_GetDirectionRotation2(&aim);
    MatrixFromQuaternion(&q.x, matrix);
}

CQuatern CVector3_GetDirectionRotation2(CVector3 *dir) {
    CQuatern q;
    CVector3 up;
    CVector3 axis;
    f32 angle;
    f32 turn;

    up = k_turretUpDirection;
    Graphu64_NormalizeVec3(&dir->x);
    /* A direction that is no number would index past the arc cosine table, so it turns nothing. */
    const bool unreal = !isfinite(dir->x) || !isfinite(dir->y) || !isfinite(dir->z);
    if (unreal || dir->y > k_turretVerticalAimUpperLimit) {
        q.x = q.y = q.z = 0.0f;
        q.w = k_turretIdentityQuaternionW;
    } else if (dir->y < k_turretVerticalAimLowerLimit) {
        angle = k_turretInvertedAimAngle;
        q.x = g_turretAimSine = sinf(angle);
        q.y = 0.0f;
        q.z = 0.0f;
        q.w = cosf(angle);
    } else {
        turn = Graphu64_ArcCos(dir->x * up.x + dir->y * up.y + dir->z * up.z);
        Graphu64_CrossVectors(&axis, &up, dir);
        Graphu64_NormalizeVec3(&axis.x);
        angle = turn * k_turretTurnAngleScale;
        g_turretAimSine = sinf(angle);
        q.x = axis.x * g_turretAimSine;
        q.y = axis.y * g_turretAimSine;
        q.z = axis.z * g_turretAimSine;
        q.w = cosf(angle);
    }
    return q;
}

void Turret_CalcOrientMtx(LevelActor *owner, Dest *rider) {
    CQuatern rotation;
    CQuatern combined;
    f32 model[16];
    f32 alignment[16];
    CTurretIntelligence *segment;
    f32 angleScale;
    f32 angle;
    f32 sine;

    segment = &((struct NavigationTrack *)(owner->definition))->segment;
#line 82
    alignment_from_rider(alignment, rider);
    if (segment->m_RotNode == -1) {
        angle = owner->yaw;
        angleScale = k_turretQuaternionAngleScale;
        sine = sinf(angle * angleScale);
        rotation.x = 0.0f;
        rotation.y = sine;
        g_turretAimSine = sine;
        rotation.z = 0.0f;
        rotation.w = cosf(owner->yaw * angleScale);
    } else {
        g_turretAimSine = sinf(rider->height9C * k_turretHeadingSineScale);
    }
    rotation.x = 0.0f;
    rotation.z = 0.0f;
    rotation.y = g_turretAimSine;
    rotation.w = cosf(rider->height9C * k_turretHeadingCosineScale);
    MultiplyQuaternions(&combined, &rotation, &owner->rotation);
    MatrixFromQuaternion(&combined.x, model);
    ScaleMatrixLocal(model, owner->scale.x, owner->scale.y, owner->scale.z);
    Graphu64_LimitVectorLength(&owner->position0.x, 20000.0f);
    TranslateMatrix((char *)model, owner->position0.x, owner->position0.y, owner->position0.z);
    Graphu64_MultiplyAffineMatrices(owner->transform, alignment, model);
    SwapMatrixUpForward((struct Mtx *)(void *)&owner->transform);
}

/* 800C6B18.CPP */
const float k_turretaiFloatConstantWords[5] = {
    0.5f, 6.283186f, 0.5f, 0.01f,
    0.01f,
};

/* 800C6B2C.CPP */
/* ROM-grounded data: src/turretai_float_constant_words_block1_us_rev1.c */
const float k_turretaiFloatConstantWordsBlock1[2] = {
    1.0f, -1.5707965f,
};
