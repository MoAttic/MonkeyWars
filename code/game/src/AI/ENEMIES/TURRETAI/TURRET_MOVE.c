#include <math.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJ.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "AI/ENEMIES/TURRETAI/TURRET_MOVE.H"
#include "PORT/TRIAL_PARTNER.H"

/* Moves a rider along its path segment: limits the throttle change by the segment's length over its radius, then either rocks the throttle back and forth between 0 and 1 (mode 1, flipping direction at the ends) or steers it toward a target's projected distance along the segment (mode 2), eases the change through Graphu64_ApproachValue_TurretMove, clamps the throttle to 0..1 and places the rider at the segment's circle point for that throttle through Graphu64_InterpolateVector. */









extern f32 Graphu64_ApproachValue(f32, f32, f32, f32);


extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);

/* Picks a rider's nearest target: walks the player list g_transientPlayerList for players within the segment's range at 0x54 (squared distance through Graphu64_GetSquaredDistance) that are not the rider's own player, are active and, in team play (g_gameSettings.counters.teams), are on the other team, and are not the Trial pair of the player who deployed it (turret_foe), keeps those with a clear line of sight between their raised centres through CCollision_SweepPoint (or whose blocker is the player itself), and records the nearest in the rider at 0x80 and in the result with its distance through Gu_Sqrtf_TurretMove, clearing both when none qualifies. */










#include "COMMON/RUNTIME_GLOBALS.H"


extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);

extern f32 Gobjinst_GetActorHeight(SharedPlayer *);

extern s32 CCollision_SweepPoint(SharedPlayer *, CVector3, CVector3, char *);

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

/* Whether a turret fires at a player: never at whoever is on the side of its owner, the human of a Trial and the partner
 * included. A turret of the level has no owner and fires at all. */
static s32 turret_foe(const SharedPlayer *owner, const SharedPlayer *other) {
    if (owner == nullptr) {
        return 1;
    }
    if (Player_AreTrialPair(owner, other)) {
        return 0;
    }
    return g_gameSettings.counters.teams == 0 || owner->record->rank != other->record->rank;
}

/* Rocks the throttle between the ends of the segment, turning around at each. */
static f32 Turret_Rock(Dest *rider, f32 throttle, f32 limit) {
    const f32 step = rider->motionPhase == 1 ? -limit : limit;

    rider->charge = Graphu64_ApproachValue(rider->charge, step, 0.25f, g_frameElapsedTime);
    throttle += rider->charge;
    if (rider->motionPhase == 0) {
        if (throttle > 1.0f) {
            rider->charge = 0.0f;
            rider->motionPhase = 1;
        }
    } else if (throttle < 0.0f) {
        rider->charge = 0.0f;
        rider->motionPhase = 0;
    }
    return throttle;
}

/* Eases the throttle toward the point of the segment nearest the target. */
static f32 Turret_Chase(Dest *rider, const CTurretIntelligence *segment, SharedPlayer *target, f32 throttle,
                        f32 limit) {
    f32 goal = 0.0f;

    /* A track that only rises has no length to project onto: dividing by it leaves a throttle that is no number. */
    if (segment->segmentAngle != 0.0f && segment->segmentRadius != 0.0f) {
        CVector3 offset;
        CVector3 local;
        f32 matrix[16];
        Graphu64_SubtractVectors(&offset, &target->actor.position0, &rider->positionA0);
        BuildYawMatrix(matrix, -segment->segmentAngle);
        Graphu64_TransformPoint(matrix, &offset, &local);
        goal = local.z / segment->segmentRadius;
    }
    f32 step = goal - throttle;
    if (step > limit) {
        step = limit;
    } else if (step < -limit) {
        step = -limit;
    }
    rider->charge = Graphu64_ApproachValue(rider->charge, step, 0.25f, g_frameElapsedTime);
    return throttle + rider->charge;
}

void Turret_Move(LevelActor *owner, Dest *rider, s32 mode, SharedPlayer *target) {
    CTurretIntelligence *segment;
    f32 throttle;
    f32 limit;
    CVector3 position;

    segment = &((struct NavigationTrack *)(owner->definition))->segment;
#line 62
    throttle = rider->cueTimer;
    if (segment->segmentRadius != 0.0f || segment->segmentRise != 0.0f) {
        limit = segment->segmentLength / sqrtf(segment->segmentRadius * segment->segmentRadius + segment->segmentRise * segment->segmentRise);
    } else {
        limit = 0.0f;
    }
    switch (mode) {
    case 1:
        throttle = Turret_Rock(rider, throttle, limit);
        break;
    case 2:
        if (target != 0) {
            throttle = Turret_Chase(rider, segment, target, throttle, limit);
        }
        break;
    default:
        break;
    }
    if (throttle > 1.0f) {
        throttle = 1.0f;
    } else if (throttle < 0.0f) {
        throttle = 0.0f;
    }
    rider->cueTimer = throttle;
    position = rider->positionA0;
    position.x += segment->segmentRadius * sinf(segment->segmentAngle);
    position.y += segment->segmentRise;
    position.z += segment->segmentRadius * cosf(segment->segmentAngle);
    Graphu64_InterpolateVector(&rider->previousPosition, throttle, &rider->positionA0, &position);
}

void AI_DynTurretGetTargetInfo(SharedPlayer *player, Dest *rider, CTargetInfo *result) {
    f32 nearest;
    SharedPlayer *best;
    CTurretIntelligence *segment;
    SharedPlayer *other;
    f32 distance;
    f32 lift;
    s32 enemy;
    s32 valid;
    s32 blocked;
    CVector3 from;
    CVector3 to;

    nearest = 0.0f;
    best = 0;
    segment = (CTurretIntelligence *)(&(((struct NavigationTrack *)(player->actor.definition)))->segment);
#line 138
    other = ((SharedPlayer *)(g_transientPlayerList));
    if (other != 0) {
        lift = (0.5f);
        do {
            distance = Graphu64_GetSquaredDistance(&player->actor.position0, &other->actor.position0);
            if (distance < segment->range * segment->range) {
                enemy = 0;
                if (((SharedPlayer *)(player->actor.behavior.animation))!= other && other->health != 0) {
#line 146
                    enemy = turret_foe((SharedPlayer *)(player->actor.behavior.animation), other);
                }
                if (enemy) {
                    Graphu64_SubtractVectors(&to, &other->actor.position0, &player->actor.position0);
                    from.x = rider->tilt.x;
                    from.y = rider->tilt.y;
                    from.z = rider->tilt.z;
                    from = player->actor.position0;
                    from.y += Gobjinst_GetActorHeight(player) * lift;
                    to = other->actor.position0;
                    to.y += Gobjinst_GetActorHeight(other) * lift;
                    blocked = CCollision_SweepPoint(player, from, to, (char *)&g_particleCollisionProbeResult);
                    valid = 1;
                    if (blocked != 0) {
                        valid = g_collisionCurrentActor->actor == (LevelActor *)other;
                    }
                    const bool closer = best == 0 || distance < nearest;
                    if (valid && closer) {
                        best = other;
                        nearest = distance;
                    }
                }
            }
            other = ((SharedPlayer *)(((SharedPlayer *)other)->next));
#line 172
        } while (other != 0);
    }
    if (best != 0) {
        ((rider->anchorTarget) = (best));
#line 176
        result->m_XZDistFrom = sqrtf(nearest);
        ((result->target) = (best));
#line 178
    } else {
        ((result->target) = (void *)(0));
#line 180
        ((rider->anchorTarget) = (void *)(0));
#line 181
    }
}
