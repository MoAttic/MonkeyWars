#include <math.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/PROBE.H"
#include "COMMON/MATH_HELPERS.H"
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"

/* 800C6E84_25.CPP */
/* ROM-grounded data: src/k_BarrelGetfacingsideOneWords_BarrelGetfacingside.c */
const float k_BarrelGetfacingsideOneWords[1] = {
    1.0f,
};
/* ROM-grounded data: src/k_BarrelGetfacingsideEncodedWords_BarrelGetfacingside.c */
const float k_BarrelGetfacingsideEncodedWords[1] = {
    1.5f,
};
/* ROM-grounded data: src/k_BarrelGetfacingsideEncodedWordsBlock1_BarrelGetfacingside.c */
const float k_BarrelGetfacingsideEncodedWordsBlock1[1] = {
    0.8f,
};

/* 80213ED4_4.CPP */
/* Picks an actor's target (the tracked enemy when the aim point is chosen, else the nearest permitted target from Cbarrel_SelectCombatTarget), classifies it into one of eight kinds, and fills the target record with the kind, target, height difference, position, direction and distance, both in full and flattened to the horizontal plane. */
extern void *Cbarrel_SelectCombatTarget(void *,void *,s32,s32), *Playerai_GetRouteCursorPoint(void *);
extern f32 Barrel_GetSignedAngleToPoint(void *, CVector3);
extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
static inline s32 Barrel_ClassifyAnchorTarget(LevelActor *self, Dest *ctx, LevelActor *target) {
    if (ctx->health == 0) {
        return 6;
    }
    if (target == NULL) {
        if (ctx->routeCursor.state != 0) {
            return 4;
        }
        return 3;
    }
    if (target == ((LevelActor *)(ctx->animation))) {
#line 44
        return 2;
    }
    if (*((s32 *)(target->definition)) == 5) {
#line 47
        return 5;
    }
    if (target->type == 1615) {
        return 7;
    }
    if (g_world.visibilityEnabled == 0) {
        if ((target->flags & 0x300000) && ((LevelActor *)(((SharedPlayer *)(target->behavior.animation))->controllerOwner))== self
#line 54
            && ((SharedPlayer *)(target->behavior.animation))->icons == 2) {
#line 55
            return 1;
        }
        if ((self->renderFlags & 2) && self->type != 202) {
            return 1;
        }
    }
    return 0;
}
void Barrel_FillAnchorTargetInfo(LevelActor *actor, Dest *tracker, CTargetInfo *targetInfo) {
    CVector3 pos;
    CVector3 delta;
    f32 height;
    s32 kind;
    LevelActor *target;
    Location *point;
    if ((tracker->kind1Slot == g_world.kind1Cursor) && !(((s32 *)(actor->definition))[1] & 0x400) && (!(tracker->flags & 0x80000) || (tracker->lockedTarget != NULL))) {
#line 71
        ((tracker->anchorTarget) = (Cbarrel_SelectCombatTarget(actor, tracker, 1, 0)));
#line 72
    }
    if ((*((s32 *)(actor->definition)) == 1) && (tracker->state == 11)
#line 74
        && Barrel_ClassifyAnchorTarget(actor, tracker, ((LevelActor *)(tracker->combatTarget))) == 4) {
#line 75
        target = ((LevelActor *)(tracker->combatTarget));
#line 76
        kind = 4;
    } else {
        target = ((LevelActor *)(tracker->anchorTarget));
#line 79
        kind = Barrel_ClassifyAnchorTarget(actor, tracker, target);
    }
    if (target != NULL) {
        pos = target->position0;
        height = Barrel_GetSignedAngleToPoint(actor, pos);
    } else {
        switch (kind) {
            case 4:
                point = Playerai_GetRouteCursorPoint(&tracker->routeCursor);
                pos = point->pos;
                if (point->flags & 1) {
                    height = point->heading * 0.0174532942f - actor->yaw;
                } else {
                    height = Barrel_GetSignedAngleToPoint(actor, pos);
                }
                break;
            case 3:
                pos = tracker->positionB0;
                height = tracker->height9C - actor->yaw;
                break;
            case 6:
                pos = actor->position0;
                height = 0.0f;
                break;
        }
    }
    Graphu64_WrapPeriodicValue(&height);
    Graphu64_SubtractVectors(&delta, &pos, &actor->position0);
    targetInfo->m_DeltaAngle = height;
    targetInfo->kind = kind;
    ((targetInfo->target) = (target));
#line 110
    targetInfo->m_vTargetPos = pos;
    targetInfo->m_vDeltaTargetPos = delta;
    targetInfo->m_DistFrom = sqrtf((delta.x * delta.x) + (delta.y * delta.y) + (delta.z * delta.z));
    delta.y = 0.0f;
    pos.y = 0;
    targetInfo->m_vXZTargetPos = pos;
    targetInfo->m_vXZDeltaTargetPos = delta;
    targetInfo->m_XZDistFrom = sqrtf((delta.x * delta.x) + (delta.y * delta.y) + (delta.z * delta.z));
}

extern s32 Gobjinst_ProbeActorMovement(LevelActor *, CVector3, char **);

/* Aim toward a point; when obstructed, try progressively wider left/right
 * directions and choose the first clear probe. */
extern f32 Gobjinst_GetActorRadius(LevelActor *);
static inline f32 Weapons_ProbeHeading(LevelActor *actor, CVector3 point) {
    f32 dx;
    f32 dz;
    f32 dist;
    f32 s;
    f32 c;
    f32 dot;
    f32 angle;

    dx = point.x - actor->position0.x;
    dz = point.z - actor->position0.z;
    dist = sqrtf(dx * dx + dz * dz);
    if (dist == 0.0f) {
        return 0.0f;
    }
    do {
        s = sinf(actor->yaw);
    } while (0);
    c = -cosf(actor->yaw);
    dot = (dx * -s + dz * c) / dist;
    dot = ((RW_MIN(dot, 1.0f)) < (-1.0f) ? (-1.0f) : (RW_MIN(dot, 1.0f)));
    angle = Graphu64_ArcCos(dot);
    if (!(dx * c + dz * s > 0.0f)) {
        angle = -angle;
    }
    return angle;
}
f32 Barrel_FindClearAimAngle(LevelActor *actor, CVector3 point, void *target, f32 distance) {
    CVector3 probe;
    char *hit;
    f32 heading = Weapons_ProbeHeading(actor, point);
    f32 cosine, sine, offset, angle, bias;
    s32 step, side, parity;
    if ((actor->flags & 0x200) && Gobjinst_ProbeActorMovement(actor, point, &hit)) {
        if (target != 0 && (void *)(g_currentActorInstance.actor) == target) return heading;
        parity = (((uintptr_t)(actor)) % 744U) & 1;
#line 162
        probe.y = actor->position0.y;
        for (step = 1; step < 6; step++) {
            offset = (f32)step * (RW_PI_F6 / 6.0f);
            for (side = 0; side < 2; side++) {
                angle = heading;
                if (side != parity) {
                    angle += offset;
                    bias = (RW_PI_F6 / 12.0f);
                } else {
                    angle -= offset;
                    bias = (-RW_PI_F6 / 12.0f);
                }
                cosine = sinf(actor->yaw + 3.1415927f + angle);
                probe.x = actor->position0.x + cosine * (distance * Gobjinst_GetActorRadius(actor));
                sine = cosf(actor->yaw + 3.1415927f + angle);
                probe.z = actor->position0.z + sine * (distance * Gobjinst_GetActorRadius(actor));
                if (!Gobjinst_ProbeActorMovement(actor, probe, 0)) {
                    angle += bias;
                    Graphu64_WrapPeriodicValue(&angle);
                    return angle;
                }
            }
        }
    }
    return heading;
}

extern void Graphu64_NormalizeVec3(CVector3 *);
extern f32 Gobjinst_GetActorHeight(void *);

/* Barrel_GetSignedAngleToPoint's body: the signed angle between the actor's facing and the direction to the point. */
static inline f32 angleTo(LevelActor *actor, CVector3 point) {
    f32 dx;
    f32 dz;
    f32 dist;
    f32 s;
    f32 c;
    f32 dot;
    f32 angle;

    dx = point.x - actor->position0.x;
    dz = point.z - actor->position0.z;
    dist = sqrtf(dx * dx + dz * dz);
    if (dist == 0.0f) {
        return 0.0f;
    }
    do {
        s = sinf(actor->yaw);
    } while (0);
    c = -cosf(actor->yaw);
    dot = (dx * -s + dz * c) / dist;
    dot = ((RW_MIN(dot, 1.0f)) < ((-1.0f)) ? ((-1.0f)) : (RW_MIN(dot, 1.0f)));
    angle = Graphu64_ArcCos(dot);
    if (!(dx * c + dz * s > 0.0f)) {
        angle = -angle;
    }
    return angle;
}

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

/* Whether the target faces the actor within a cone, and from which side. The target must be armed: a player with ammo
 * for its current weapon and the fire button held, an AI in anim type 0x10CC or later (kind 1) or in mode 0x3F
 * (kind 4). Targets 70 to 110 degrees off the actor's heading are skipped. The line from the actor (its height
 * clamped to the target's aim point) to the target is compared with the target's forward vector: 0 when the angle
 * between them is not under half the cone, else -1 or 1 for the side. */
s32 Barrel_GetFacingSide(LevelActor *self, void *unused, LevelActor *target, f32 cone) {
    CVector3 dir;
    CVector3 facing;
    CVector3 forward;
    CVector3 from;
    CVector3 to;
    SharedPlayer *controller;
    f32 low;
    f32 high;
    f32 angle;

    if (target == NULL) {
        return 0;
    }
    if (target->flags & 0x300000) {
        controller = ((SharedPlayer *)(target->behavior.animation));
#line 244
        if (Player_HasAmmoForMode(controller, controller->selectedWeapon) <= 0) {
            return 0;
        }
        if (!(controller->inputFlags & 0x2000)) {
            return 0;
        }
    } else {
        switch (*((s32 *)(target->definition))) {
#line 252
        case 1:
            if (target->behavior.result < 4300) {
                return 0;
            }
            break;
        case 4:
            if (target->behavior.state != 63) {
                return 0;
            }
            break;
        default:
            return 0;
        }
    }
    low = self->position0.y + self->eyeHeight;
    high = low + Gobjinst_GetActorHeight(self);
    to.x = target->position0.x;
    to.y = target->position0.y + target->eyeHeight + Gobjinst_GetActorHeight(target) * 0.9f;
    to.z = target->position0.z;
    from.x = self->position0.x;
    from.z = self->position0.z;
    if (high < to.y) {
        from.y = high;
    } else if (to.y < low) {
        from.y = low;
    } else {
        from.y = to.y;
    }
    angle = ABS(angleTo(self, to));
    if (angle > 70.0f * RW_PI_F6 / 180.0f && angle < 110.0f * RW_PI_F6 / 180.0f) {
        return 0;
    }
    Graphu64_SubtractVectors(&dir, &from, &to);
    Graphu64_NormalizeVec3(&dir);
    forward.x = 0.0f;
    forward.y = 0.0f;
    forward.z = 1.0f;
    Gobjinst_TransformVectorByActorAim(&facing, target, forward);
    if (Graphu64_ArcCos(dir.x * facing.x + dir.y * facing.y + dir.z * facing.z) < cone * 0.5f) {
        if (dir.x * -facing.z + dir.z * facing.x < 0.0f) {
            return -1;
        }
        return 1;
    }
    return 0;
}
