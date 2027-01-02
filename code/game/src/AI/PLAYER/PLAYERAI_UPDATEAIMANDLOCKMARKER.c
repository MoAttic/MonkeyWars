#include "COMMON/RUNTIME_GLOBALS.H"
#include <complex.h>
#include <math.h>
#include "COMMON/FIXED_STEP.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "input/in_look.h"
#include "TYPES.H"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "COMMON/VECTOR4F.H"
#include "stddef.h"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "WEAPONS/WEAPON_RACK.H"

#include "WEAPONS/AIM_TYPES.H"
#include "AI/PLAYER/PLAYERAI_UPDATEAIMANDLOCKMARKER.H"






extern const f32 g_playerAimSpringAcceleration;
extern const f32 g_playerAimSpringDamping;
extern const f32 g_playerAimProbeDistance;
extern const f32 g_playerAimLockProbeDistance;
extern const f32 g_playerAimLockDelay;
extern const f32 g_playerAimProbeRadius;
extern const f32 g_playerAimTargetSpringScale;
extern const f32 g_playerAimTargetHeightScale;
extern float g_frameElapsedTime;
#include "COMMON/RESOURCELOADSTATE.H"
#include "PORT/QUICKMATCH.H"
extern void CopyMatrix(void *, void *);
void Player_BuildPlayerViewTransform(void *, f32 *);
void Player_GetPlayerViewTranslation(void *, f32 *);
s32 CCollision_SweepPoint(char *, CVector3, CVector3, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
void Player_BuildAimMarkerMatrices(struct SharedPlayer *, CVector3 *, CVector3 *);
CQuatern Playerai_ComputeAimRotation(void *, LevelActor **, void *);
CQuatern Gobjinst_BuildActorAimQuaternion(char *);
s32 Playerai_CanLockTarget(SharedPlayer *, LevelActor *);
f32 Gobjinst_GetActorHeight(void *);
/* The frame of the eye the aim is cast from. */
struct AimEye {
    f32 matrix[16];
    CVector3 position;
};

static void find_aim_eye(SharedPlayer *player, struct AimEye *eye) {
    GameplayCamera *const view = player->view;
    if (view && view->bobSuppressed != 1) {
        CopyMatrix(eye->matrix, view->viewOrient);
        eye->position = view->position;
        return;
    }
    Player_BuildPlayerViewTransform(player, eye->matrix);
    Player_GetPlayerViewTranslation(player, &eye->position.x);
}

/* The point at a distance along the sight of the eye. */
static CVector3 point_ahead(struct AimEye *eye, f32 distance) {
    CVector3 forward = {.x = 0.0f, .y = 0.0f, .z = distance};
    CVector3 point;
    Graphu64_TransformPoint(eye->matrix, &forward, &point);
    return point;
}

/* Keeps what the sight hits first: its point, its normal and whatever stands there. */
static void trace_aim_point(SharedPlayer *player, struct AimEye *eye) {
    const CVector3 end = point_ahead(eye, g_playerAimProbeDistance);
    if (CCollision_SweepPoint((char *)player, eye->position, end, &g_particleCollisionProbeResult) == 0) {
        player->aimPoint = end;
        player->aimTarget = 0;
        return;
    }
    const CollisionResult *const hit = (const void *)g_collisionCurrentActor;
    player->aimPoint = hit->point;
    player->aimNormal = hit->normal;
    player->aimTarget = hit->actor;
}

/* The unit the marker sight falls on, or NULL when it falls on no unit that can fight. */
static LevelActor *sighted_fighter(SharedPlayer *player, struct AimEye *eye, CVector3 end) {
    if (CCollision_SweepPoint((char *)player, eye->position, end, &g_playerCollisionProbe) == 0) {
        return NULL;
    }
    LevelActor *const sighted = (LevelActor *)(((CollisionResult *)(g_collisionCurrentActor))->actor);
    if (sighted == NULL || sighted->kind != 1 || !((u32)sighted->flags & 0x300000u)) {
        return NULL;
    }
    return sighted;
}

/* Places the aim marker, on the sighted unit's depth when the sight meets one. */
static void place_aim_marker(SharedPlayer *player, struct AimEye *eye) {
    const CVector3 end = point_ahead(eye, g_playerAimLockProbeDistance);
    if (player->marker == 0) {
        player->aim = end;
        return;
    }
    LevelActor *const sighted = sighted_fighter(player, eye, end);
    if (sighted == NULL) {
        player->aim = player->aimPoint;
        Player_BuildAimMarkerMatrices(player, &player->aimPoint, &((CollisionResult *)(g_collisionCurrentActor))->normal);
        return;
    }
    CVector3 offset;
    Graphu64_SubtractVectors(&offset, &sighted->position0, &player->actor.position0);
    const f32 distance = sqrtf((offset.x * offset.x) + (offset.y * offset.y) + (offset.z * offset.z));
    CVector3 direction = {.x = 0.0f, .y = 0.0f, .z = g_playerAimLockProbeDistance};
    CVector3 ahead;
    CVector3 point;
    Graphu64_NormalizeVec3(&direction.x);
    Graphu64_ScaleVector(&ahead, &direction, distance);
    Graphu64_TransformPoint(eye->matrix, &ahead, &point);
    player->aim = point;
    Player_BuildAimMarkerMatrices(player, &point, &((CollisionResult *)(g_collisionCurrentActor))->normal);
}

static bool charges_marker(const SharedPlayer *player) {
    return player->selectedWeapon == 1 && player->weapon.behavior.fireMode == 2;
}

/* The pictures a weapon record names for its aim marker. */
struct AimIcons {
    void *name;
    s16 fields[5], idle, locked;
};

static const struct AimIcons *aim_icons(SharedPlayer *player) {
    return (const void *)Weapon_Info(player, player->selectedWeapon);
}

/* The pictures of the aim marker and how long it takes to lock. */
struct AimIconChoice {
    s32 idle;
    s32 locked;
    f32 switchDelay;
    bool locks;
};

static struct AimIconChoice pick_icons(SharedPlayer *player) {
    struct AimIconChoice choice = {0};
    if (charges_marker(player)) {
        choice.idle = 710;
    } else if (aim_icons(player) == NULL) {
        choice.idle = -1;
    } else {
        choice.idle = aim_icons(player)->idle;
    }
    choice.locked = choice.idle + 100;
    switch (player->selectedWeapon) {
    case 7:
    case 2:
        if (player->zoomed != 0) {
            choice.idle = player->selectedWeapon == 7 ? 740 : 700;
            choice.locked = -1;
        }
        break;
    case 1:
    case 18:
        choice.locks = true;
        choice.switchDelay = g_playerAimLockDelay;
        break;
    default:
        choice.locked = -1;
        break;
    }
    return choice;
}

/* Turns the weapon to the aim and finds the target under it. Returns NULL when no target locks. */
static LevelActor *turn_aim(SharedPlayer *player, const struct AimIconChoice *choice, CVector3 *targetPosition) {
    LevelActor *locked = NULL;
    if (choice->locks) {
        Playerai_ComputeAimRotation(player, &locked, targetPosition);
    }
    player->aimRotation = Gobjinst_BuildActorAimQuaternion((char *)player);
    return locked;
}

/* A weapon that does not lock still turns toward a target when the player asks for aim help. */
static void assist_aim(SharedPlayer *player, const struct AimIconChoice *choice) {
    if (choice->locks || ((Shared_PlayerSettingsRecord *)(player->record))->aimActive == 0) {
        return;
    }
    LevelActor *target;
    CVector3 targetPosition;
    const CQuatern toward = Playerai_ComputeAimRotation(player, &target, &targetPosition);
    if (target != NULL) {
        player->aimRotation = toward;
    }
}

/* Starts the springs of the marker at the point the player looks at. */
static void start_marker_springs(SharedPlayer *player, CVector3 desired) {
    const CVector3 still = {0};
    player->icons = 1;
    player->carriedPosition = desired;
    player->carriedVelocity = still;
    player->targetPosition = desired;
    player->smoothVelocity = still;
}

/* What a damped spring does in one step: the weights of the way it was off and of its speed. */
typedef struct SpringStep {
    f32 acceleration, damping;
    double frames;
    double c0, c1;
    bool solved;
} SpringStep;

/* A damped spring from a position toward a goal, run for the frame step. One authored frame maps the way past the goal e
 * and the velocity v to (e, v) = M (e, v), with M = {{1 - a, 1}, {-a d, d}}. A step of s authored frames takes the power
 * M^s = c0 I + c1 M over the two eigenvalues of M, so the spring stands the same after a time at any tick rate. The
 * velocity stays in units of an authored frame. The powers stand until the spring or the step changes. The
 * marker follows the view, which turns at the pace of the world for every player, so the springs take the step of the
 * world. */
static void solve_spring(SpringStep *step, f32 acceleration, f32 damping) {
    const double frames = (double)Game_StepScale(g_frameElapsedTime);
    const bool sameSpring = step->acceleration == acceleration && step->damping == damping;
    if (step->solved && sameSpring && step->frames == frames) {
        return;
    }
    const double a = (double)acceleration, d = (double)damping;
    const double half = (1.0 - a + d) * 0.5;
    const double complex spread = csqrt(half * half - d); /* the determinant of M is d */
    const double complex first = half + spread, second = half - spread;
    const double complex firstPower = cpow(first, frames), secondPower = cpow(second, frames);
    step->c1 = creal((firstPower - secondPower) / (first - second));
    step->c0 = creal((first * secondPower - second * firstPower) / (first - second));
    step->acceleration = acceleration;
    step->damping = damping;
    step->frames = frames;
    step->solved = true;
}

static void spring_toward(CVector3 *position, CVector3 *velocity, const CVector3 *goal, const SpringStep *step) {
    const double a = (double)step->acceleration, d = (double)step->damping;
    const double c0 = step->c0, c1 = step->c1;
    f32 *const at = &position->x;
    f32 *const speed = &velocity->x;
    const f32 *const to = &goal->x;
    for (int axis = 0; axis < 3; ++axis) {
        const double goalAt = (double)to[axis];
        const double e = (double)at[axis] - goalAt, v = (double)speed[axis];
        at[axis] = (f32)(goalAt + c0 * e + c1 * ((1.0 - a) * e + v));
        speed[axis] = (f32)(c0 * v + c1 * d * (v - a * e));
    }
}

/* Waits for the first lock delay before the marker starts to follow targets. */
static void arm_lock(SharedPlayer *player, LevelActor *locked, f32 delay) {
    if (locked == NULL || (LevelActor *)player->controllerOwner != locked) {
        player->controllerOwner = locked;
        player->controllerTimer = 0.0f;
    }
    player->controllerTimer += Player_WeaponFrameStep(player, g_frameElapsedTime);
    if (delay <= player->controllerTimer) {
        player->icons = 2;
        player->controllerTimer = 0.0f;
    }
}

/* The point of a locked target the marker settles on. */
static CVector3 lock_point(const SharedPlayer *player, LevelActor *target) {
    if (player->selectedWeapon == 18) {
        return target->behavior.attachmentPosition;
    }
    CVector3 point = target->position0;
    point.y = point.y + target->eyeHeight;
    point.y += Gobjinst_GetActorHeight(target) * g_playerAimTargetHeightScale;
    return point;
}

/* Holds the lock on a target and switches to a new one after it was sighted long enough. */
static LevelActor *follow_lock(SharedPlayer *player, LevelActor *sighted, f32 switchDelay) {
    if ((LevelActor *)player->candidateTarget != sighted) {
        player->candidateTarget = sighted;
        player->controllerTimer = 0.0f;
    } else {
        player->controllerTimer += Player_WeaponFrameStep(player, g_frameElapsedTime);
    }
    if (sighted != NULL && (LevelActor *)player->controllerOwner != sighted && switchDelay <= player->controllerTimer) {
        player->controllerOwner = sighted;
        player->controllerTimer = 0.0f;
    }
    LevelActor *const held = (LevelActor *)player->controllerOwner;
    if (held != NULL && Playerai_CanLockTarget(player, held) == 0) {
        player->icons = 1;
        player->controllerTimer = 0.0f;
    }
    return held;
}

/* Moves the lock on by one frame. Returns the point the marker settles on and names its picture when it holds a target. */
static CVector3 settle_marker(SharedPlayer *player, LevelActor *locked, f32 switchDelay, CVector3 desired, CVector3 goal,
                              s32 *picture) {
    switch (player->icons) {
    case 0:
        return desired;
    case 1:
        arm_lock(player, locked, switchDelay);
        return desired;
    case 2:
        break;
    default:
        return goal;
    }
    LevelActor *const held = follow_lock(player, locked, switchDelay);
    if (held == NULL) {
        return desired;
    }
    *picture = charges_marker(player) ? 711 : aim_icons(player)->locked;
    return lock_point(player, held);
}

/* Hides the marker of a weapon without a picture, and starts one that was hidden. */
static void show_marker(SharedPlayer *player, s32 picture, CVector3 desired) {
    if (picture == -1) {
        player->icons = 0;
    } else if (player->icons == 0) {
        start_marker_springs(player, desired);
    }
}

void Playerai_UpdateAimAndLockMarker(SharedPlayer *player) {
    static SpringStep s_targetSpring, s_carriedSpring; /* the same for every player of a tick */
    struct AimEye eye;
    const f32 springAcceleration = g_playerAimSpringAcceleration;
    const f32 springDamping = g_playerAimSpringDamping;

    find_aim_eye(player, &eye);
    trace_aim_point(player, &eye);
    place_aim_marker(player, &eye);
    const CVector3 desired = point_ahead(&eye, g_playerAimLockProbeDistance);
    const struct AimIconChoice choice = pick_icons(player);
    CVector3 targetPosition = desired;
    LevelActor *const locked = turn_aim(player, &choice, &targetPosition);
    CVector3 goal = desired;
    if (locked == NULL) {
        assist_aim(player, &choice);
        player->controllerOwner = 0;
    } else {
        goal = targetPosition;
    }
    show_marker(player, choice.idle, desired);
    const f32 smoothing = g_playerAimTargetSpringScale;
    solve_spring(&s_targetSpring, springAcceleration * smoothing * IN_TurnSpringScaleNow(), springDamping * smoothing);
    spring_toward(&player->targetPosition, &player->smoothVelocity, &goal, &s_targetSpring);
    if (locked == NULL) {
        player->target = choice.locked;
    } else {
        player->target = aim_icons(player)->locked + 100;
    }
    s32 carried = choice.idle;
    CVector3 settle = settle_marker(player, locked, choice.switchDelay, desired, goal, &carried);
    solve_spring(&s_carriedSpring, springAcceleration, springDamping);
    spring_toward(&player->carriedPosition, &player->carriedVelocity, &settle, &s_carriedSpring);
    player->carried = carried;
}
