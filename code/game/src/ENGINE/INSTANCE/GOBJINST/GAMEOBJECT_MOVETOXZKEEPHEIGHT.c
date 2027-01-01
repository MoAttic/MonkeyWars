#include "include_asm.h"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GROUP.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "CAMERA/GAMEOBJECT_MOVETOXZKEEPHEIGHT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "COMMON/ACTOR_CALLS.H"

/* 800C891C.CPP */
/* ROM-grounded data: rodata/unresolved/800C891C */
unsigned int g_actorCurrentInterpolationUnitUsRev1[1] = {
    0x3F7FFF58,
};

/* GameObject_ApplyMaterialCurrents_GameobjectMovetoxzkeepheight.CPP */
extern void Insthdr_ResetInstanceRenderIndices(signed char *prop);

extern f32 g_materialCurrentStrengthScales[];

extern s32 InstHdr_GetActorMotionState(LevelActor *);

extern f32 Graphu64_GetHorizontalAngle(CVector3 *);

extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);

 extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);

static inline s32 currentEnabled(LevelActor *actor) {
    if ((u32)actor->motionState & 0x3000U) return 1;
    if ((u32)actor->motionState & 0x4000U) return InstHdr_GetActorMotionState(actor);
    return 0;
}

/* The turn that reaches a heading the short way round from a yaw. */
static f32 nearest_turn(f32 from, f32 target) {
    const f32 wrapped = from > target ? target + 6.2831855f : target - 6.2831855f;
    if (from > target) {
        if ((wrapped - from) < (from - target)) return wrapped;
        return target;
    }
    if ((from - wrapped) < (target - from)) return wrapped;
    return target;
}

static f32 step_toward(f32 from, f32 target, f32 step) {
    f32 reached;
    if (from < target) {
        reached = from + step;
        if (target < reached) reached = target;
    } else {
        reached = from - step;
        if (reached < target) reached = target;
    }
    return reached;
}

/* Turns a rider toward the way a current flows. */
static void turn_rider(LevelActor *rider, const HorizontalMovementSurfaceView *material, CVector3 flow, f32 frameStep) {
    flow.y = 0.0f;
    const f32 heading = Graphu64_GetHorizontalAngle(&flow);
    f32 yaw = rider->yaw;
    f32 target = heading;
    if (heading != yaw) {
        Graphu64_WrapPeriodicValue(&yaw);
        Graphu64_WrapPeriodicValue(&target);
        target = nearest_turn(yaw, target);
        yaw = step_toward(yaw, target, (f32)material->strength * g_materialCurrentStrengthScales[1] * frameStep * 0.017453294f);
        Graphu64_WrapPeriodicValue(&yaw);
    }
    rider->yaw = yaw;
}

/* The flow of a surface with a current, which also spins and turns a fighter that rides it. */
static CVector3 directional_current(LevelActor *actor, const HorizontalMovementSurfaceView *material, f32 frameStep) {
    CVector3 flow;
    flow.x = (f32) material->x * 0.007874016f;
    flow.y = (f32) material->y * 0.007874016f;
    flow.z = (f32) material->z * 0.007874016f;
    const f32 strength = (f32) material->strength;
    f32 spin = (strength + 1.0f) * 0.00872664712369442f;
    Graphu64_ScaleVector(&flow, &flow, strength * 3.0f);
    const u16 flags = material->flags;
    if ((u32)flags & 0x600U) {
        if ((u32)flags & 0x400U) {
            spin = -spin;
        }
        if (actor->kind == 1) {
            actor->yaw = (f32) (actor->yaw + spin * Game_StepScale(frameStep));
        }
    }
    if (((u32)material->flags & 0x2000U) && (actor->kind == 1)) {
        turn_rider(actor, material, flow, frameStep);
    }
    return flow;
}

/* The share of its vertical drift a current takes in one authored frame. */
static const f32 k_riseBlend = 0.2f;

/* Raises an actor on the vertical part of a current. A flowing one sets its vertical speed. A still one adds to it on each
 * call, so there the sum over the step is the one the authored frames give: the fading drift sums to (1 - share) / share
 * times what it lost. */
static void rise_with_current(LevelActor *actor, f32 flowHeight, f32 frameStep) {
    if (flowHeight != 0.0f) {
        actor->position1.y = (f32) ((2.0f * (actor->motionAngles.y * 10.24f)) + 4.0f);
        return;
    }
    const f32 previous = actor->motionAngles.y;
    actor->motionAngles.y = (f32) (previous - previous * Game_StepBlend(k_riseBlend, frameStep));
    const f32 summed = (previous - actor->motionAngles.y) * ((1.0f - k_riseBlend) / k_riseBlend);
    actor->position1.y = (f32) (actor->position1.y + 2.0f * (summed * 10.24f) + 4.0f * Game_StepScale(frameStep));
}

void GameObject_ApplyMaterialCurrents(LevelActor *actor, HorizontalMovementSurfaceView *material, CVector3 *movement, s32 applyDirectionalCurrent, f32 frameStep) {
    CVector3 flow = {0.0f, 0.0f, 0.0f};
    s32 riderMotionFlags = 0;
    s32 actorCurrentEnabled = 0;

    if (actor->kind == 1) {
        actorCurrentEnabled = currentEnabled(actor);
        riderMotionFlags = (s32)((u32)actor->motionState & 3U);
    }
    const bool drifts = actorCurrentEnabled != 0 || ((u32)material->flags & 0x8000U);
    if (riderMotionFlags != 0 || !drifts) {
        actor->motionAngles.x = 0.0f;
        actor->motionAngles.y = 0.0f;
        actor->motionAngles.z = 0.0f;
        return;
    }
    if (((u32)material->flags & 0x100U) && (applyDirectionalCurrent != 0)) {
        flow = directional_current(actor, material, frameStep);
    }
    f32 blend = (f32) material->strength * g_materialCurrentStrengthScales[0] * frameStep;
    if (blend < 0.0f)
        blend = 0.0f;
    else if (blend > 1.0f)
        blend = 1.0f;
    CVector3 *current = &actor->motionAngles;
    Graphu64_InterpolateVector(current, blend, current, &flow);
    movement->x = (f32) (movement->x + actor->motionAngles.x);
    movement->z = (f32) (movement->z + actor->motionAngles.z);
    if ((u32)material->flags & 0x100U) {
        rise_with_current(actor, flow.y, frameStep);
        return;
    }
    actor->motionAngles.y += (flow.y - actor->motionAngles.y) * Game_StepBlend(k_riseBlend, frameStep);
}

/* Resets an object through Insthdr_ResetInstanceRenderIndices, then clears its words from 0x1C to 0x38 and at 0x40, 0x44
   and 0x4C, sets the word at 0x3C to -1 and stores g_resetActorFloorDirectionY in the float at 0x48. */

void GameObject_ResetActorMotion(void *levelActor) {
    float k;

    Insthdr_ResetInstanceRenderIndices(levelActor);
    k = g_resetActorFloorDirectionY;
    ((LevelActor *)levelActor)->position1.x = 0;
    ((LevelActor *)levelActor)->position1.y = 0;
    ((LevelActor *)levelActor)->position1.z = 0;
    ((LevelActor *)levelActor)->motionAngles.x = 0;
    ((LevelActor *)levelActor)->motionAngles.y = 0;
    ((LevelActor *)levelActor)->motionAngles.z = 0;
    ((((LevelActor *)levelActor)->attached) = (void *)(0));
#line 165
    ((LevelActor *)levelActor)->motionState = 0;
    ((LevelActor *)levelActor)->motionIndex = -1;
    ((LevelActor *)levelActor)->floorHeight = 0;
    ((LevelActor *)levelActor)->floorDirection.x = 0;
    ((LevelActor *)levelActor)->floorDirection.z = 0;
    ((LevelActor *)levelActor)->floorDirection.y = k;
}

extern f32 Region_GetPolygonHeight(void *, f32, f32);
extern s32 Unicol_MoveActorWithCollision(Shared_ParticleInstance *, CVector3, s32 *, f32);

void GameObject_MoveToXZKeepHeight(Shared_ParticleInstance *actor, f32 x, f32 z) {
    CVector3 saved;
    CVector3 position;
    s32 keep;
    f32 height;

    height = actor->pos.y - Region_GetPolygonHeight(((void *)(actor->region)), actor->pos.x, actor->pos.z);
    saved = actor->velocity;
    actor->velocity.x = actor->velocity.y = actor->velocity.z = 0.0f;
    position.x = x;
    position.y = actor->pos.y;
    position.z = z;
    keep = (s32)g_portalAlternateCollisionQuery.dwFlags;
    Unicol_MoveActorWithCollision(actor, position, (s32 *)&g_portalAlternateCollisionQuery, g_frameElapsedTime);
    g_portalAlternateCollisionQuery.dwFlags = (u32)keep;
    actor->velocity = saved;
    actor->pos.y = Region_GetPolygonHeight(((void *)(actor->region)), actor->pos.x, actor->pos.z) + height;
}
