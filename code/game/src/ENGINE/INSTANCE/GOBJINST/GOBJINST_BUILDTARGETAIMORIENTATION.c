#include <math.h>
#include "COMMON/PROBE.H"
#include "COMMON/OBJ.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ACTOR_CALLS.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDTARGETAIMORIENTATION.H"

/* Returns the rotation that turns an actor's aim toward a target point: a player's forward axis is its
 * aiming orientation from Gobjinst_BuildActorAimQuaternion applied to +z, anyone else looks along +z; the target is the
 * player's lock-on at 0x1F0 or else whatever Playerai_FindNearestPlayer finds at the point, and with no target the
 * identity is returned. Otherwise the forward axis turns about its cross product with the direction from
 * the point up to three quarters of the target's height, by half the angle between them, composed with the
 * player's aiming orientation; the sine is kept in g_turretAimSine. */







extern CQuatern Gobjinst_BuildActorAimQuaternion(char *);

extern void MatrixFromQuaternion(f32 *, f32 *);


extern char *Playerai_FindNearestPlayer(void *, CVector3);

extern f32 Gobjinst_GetActorHeight(char *);

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);


extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

extern void MultiplyQuaternions(CQuatern *, CQuatern *, CQuatern *);

extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);


static bool is_zero_vector(const CVector3 *vector) {
    return vector->x == 0.0f && vector->y == 0.0f && vector->z == 0.0f;
}

static CQuatern identity_turn(void) {
    CQuatern result;
    result.x = result.y = result.z = 0.0f;
    result.w = 1.0f;
    return result;
}

/* The fighter a lock holds, else the player nearest the point. */
static char *aim_target(char *locked, CVector3 point) {
    if (locked != 0) {
        return locked;
    }
    return Playerai_FindNearestPlayer(&g_gameSession.menu[0], point);
}

/* A target straight behind gives no cross product, so turn about an axis square to the forward one. */
static void face_behind(const CVector3 *forward, CVector3 *axis) {
    axis->y = forward->z;
    axis->z = -forward->y;
    if (axis->y == 0.0f && axis->z == 0.0f) {
        axis->y = 1.0f;
    }
    Graphu64_NormalizeVec3(&axis->x);
}

/* The turn from the forward direction to the direction of a target. */
static CQuatern turn_toward(CVector3 forward, CVector3 dir) {
    CVector3 axis;
    CQuatern turn;

    Graphu64_CrossVectors(&axis, &forward, &dir);
    Graphu64_NormalizeVec3(&axis.x);
    f32 angle = forward.x * dir.x + forward.y * dir.y + forward.z * dir.z;
    /* A NaN here would index the arc cosine table out of bounds. A target on the point has no direction. */
    if (!isfinite(angle) || is_zero_vector(&dir)) {
        return identity_turn();
    }
    if (angle < 0.0f && is_zero_vector(&axis)) {
        face_behind(&forward, &axis);
    }
    angle = Graphu64_ArcCos(angle) * 0.5f;
    const f32 scale = sinf(angle);
    turn.x = axis.x * scale;
    turn.y = axis.y * scale;
    turn.z = axis.z * scale;
    g_turretAimSine = scale;
    turn.w = cosf(angle);
    return turn;
}

CQuatern Gobjinst_BuildTargetAimOrientation(char *actor, CVector3 point) {
    CVector3 origin;
    CVector3 dir;
    CVector3 forward = {0.0f, 0.0f, 1.0f};
    CQuatern aim;
    CQuatern result;
    char *locked = 0;
    const bool armed = actor != 0 && *(u8 *)actor == 1;

    if (armed) {
        f32 matrix[16];
        CVector3 local = {0.0f, 0.0f, 1.0f};
        locked = ((char *)(((LevelActor *)(void *)(actor))->behavior.lockOn));
        aim = Gobjinst_BuildActorAimQuaternion(actor);
        MatrixFromQuaternion(&aim.x, matrix);
        Graphu64_TransformPoint(matrix, &local, &forward);
    }
    char *target = aim_target(locked, point);
    if (target == 0) {
        return identity_turn();
    }
    origin = ((LevelActor *)(void *)(target))->position0;
    origin.y += ((LevelActor *)(void *)(target))->eyeHeight;
    origin.y += Gobjinst_GetActorHeight(target) * 0.75f;
    Graphu64_SubtractVectors(&dir, &origin, &point);
    Graphu64_NormalizeVec3(&dir.x);
    CQuatern turn = turn_toward(forward, dir);
    if (armed) {
        MultiplyQuaternions(&result, &aim, &turn);
    } else {
        result = turn;
    }
    return result;
}

CQuatern Gobjinst_BuildActorDirectionTilt(LevelActor *input) {
    CVector3 source;
    CVector3 up;
    CVector3 axis;
    CQuatern result;
    f32 angle;
    f32 scale;
    int state;

    state = input->kind;
    if (state == 0) {
        goto default_source;
    }
    if (state < 0) {
        goto default_source;
    }
    if (state < 4) {
        goto input_source;
    }
default_source:
    source.x = 0.0f;
    source.y = g_actorBoneAimSourceY;
    source.z = 0.0f;
    goto source_ready;
input_source:
    source = input->floorDirection;
source_ready:

    up.x = 0.0f;
    up.y = g_actorBoneAimUpY;
    up.z = 0.0f;
    Graphu64_CrossVectors(&axis, &up, &source);
    Graphu64_NormalizeVec3(&axis.x);

    angle = (up.x * source.x) +
            (up.y * source.y) +
            (up.z * source.z);
    /* With no axis there is nothing to tilt about, and a NaN would index the arc cosine table out of bounds. */
    if (!isfinite(angle) || is_zero_vector(&axis)) {
        result.x = result.y = result.z = 0.0f;
        result.w = 1.0f;
        g_turretAimSine = 0.0f;
        return result;
    }
    angle = Graphu64_ArcCos(fminf(fmaxf(angle, -1.0f), 1.0f));
    angle *= g_actorBoneAimAngleScale;
    scale = sinf(angle);
    result.x = axis.x * scale;
    result.y = axis.y * scale;
    result.z = axis.z * scale;
    g_turretAimSine = scale;
    result.w = cosf(angle);

    return result;
}
