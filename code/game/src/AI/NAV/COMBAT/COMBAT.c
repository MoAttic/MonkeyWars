#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "TYPES.H"
#include "AI/NAV/NAV_UPDATERANGEDCOMBAT.H"
#include "AI/NAV/NAV_UPDATECLOSECOMBAT.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "AI/NAV/NAV_UPDATEVISIBLEPURSUIT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/NAV/NAV_INITPURSUITSTRAFE.H"

extern void Nav_RunBehaviorHandler(void *);
extern s32 Scaled_HasLineOfSight(void *, void *);
extern void Scaled_SetBehaviourState(void *, s32);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(void *);
extern f32 Scaled_UpdateDifficultyAimJitter(void *);
extern f32 Nav_SteerTowardPoint(void *, CVector3 *, f32, f32);
extern void Wheel_MeasureWheelClearance(void *, s32);
extern void Portal_DispatchActorBehavior(void *);

/* 802106E0_11.CPP */
/* Drives combat pursuit, retreat and strafing while refreshing target visibility, routes and fire timing. */


extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);
extern s32 Wheel_GetDirectionSector(f32);
extern s32 Route_GetRouteRelation(char *, s32, s32);

extern void Nav_SteerAlongRoute(AiController *),Nav_UpdatePlayerSteering(AiController *),Nav_SelectPlayerState(AiController *);
extern void *Portal_GetGraphPoint(void *, s32);

void Nav_UpdateRangedCombat(SharedPlayer *actor) {
 char *routes;int mine,theirs,dir; SharedPlayer *player;
    SharedPlayer *target;
    SharedPlayer *targetActor;
    SharedPlayer *playerValue;
    AiController *brain;
    CVector3 *targetPosition;
    f32 squaredDistance;
    f32 approachThreshold;
    f32 retreatThreshold;
    f32 strafeSpeed;
    f32 difficultySetting;
    f32 distance;
    f32 desiredSquaredDistance;
    s32 route;
    s32 movementTimer;
    s32 fireTimer;
    s32 unusedValue;
    s32 pattern;
    s32 unusedValue1;
    s32 unusedValue2;
    s32 unusedValue3;
    s32 unusedValue4;
    s32 unusedValue5;
    s32 unusedValue6;

    brain = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
#line 62
    Nav_RunBehaviorHandler(brain);
    target = ((SharedPlayer *)(brain->target));routes=&g_navigationGraph;
#line 64
    if (target != 0) {
        if (!((u32)brain->frames & 3U)) {
            brain->visible = Scaled_HasLineOfSight(brain, target);
        }
        brain->frames += 1;
        targetActor = ((SharedPlayer *)(((SharedPlayer *)(brain->target))->actor.behavior.animation));
#line 70
        mine=(int)((u32)((SharedPlayer *)(brain->player))->actor.motionState&0x3000U);theirs=((u32)targetActor->actor.motionState&0x3000U)!=0;
#line 71
        if (mine && !theirs) {
            Scaled_SetBehaviourState(brain,12);return;
        }
        route = ((AiController *)(targetActor->aiController))->current;
#line 75
        if ((u32)navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(routes, route)) & 0x400U) {
            ((brain->target) = (void *)(0));
#line 77
            Nav_SelectPlayerState(brain);
            return;
        }
        if (brain->visible != 0) {
            difficultySetting = Scaled_ScaleCharacterSettingByDifficulty(brain);
            movementTimer = brain->timer - 1;
            strafeSpeed = difficultySetting * 0.6f;
            brain->timer = movementTimer;
            if (movementTimer <= 0) {
                brain->timer=Graphu64_NextRandom()%4+12;
                brain->pattern = Graphu64_NextRandom() % 2;
                brain->distance2E0 = (Graphu64_NextRandom() % 250000) + 360000;
            }
            targetPosition = &targetActor->actor.position0;
            Nav_SteerTowardPoint(brain, targetPosition, 2.0f, Scaled_UpdateDifficultyAimJitter(brain));
            squaredDistance = Graphu64_GetSquaredDistance(targetPosition, &((SharedPlayer *)(brain->player))->actor.position0);
#line 93
            approachThreshold = squaredDistance + 10000.0f;
            distance = (f32) brain->distance2E0;
            if (approachThreshold < 0.0f) {
                if (distance < -approachThreshold) {
                    goto block_19;
                }
                goto block_23;
            }
            if (distance < approachThreshold) {
block_19:
                dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f);
#line 104
                player = ((SharedPlayer *)(brain->player));
#line 105
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
                    ((SharedPlayer *)(brain->player))->liftInput = 1.0f;
#line 110
                } else {
                    goto block_31;
                }
            } else {
block_23:
                retreatThreshold = squaredDistance - 10000.0f;
                desiredSquaredDistance = (f32) brain->distance2E0;
                if (retreatThreshold < 0.0f) {
                    if (-retreatThreshold < desiredSquaredDistance) {
                        goto block_27;
                    }
                    goto block_31;
                }
                if (retreatThreshold < desiredSquaredDistance) {
block_27:
                    dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw);
#line 126
                    player = ((SharedPlayer *)(brain->player));
#line 127
                    if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                        Wheel_MeasureWheelClearance(player, dir);
                    }
                    if (!(brain->clearance[dir] < 100.0f)) {
                        ((SharedPlayer *)(brain->player))->liftInput = -1.0f;
#line 132
                    } else {
                        goto block_31;
                    }
                } else {
block_31:
                    ((SharedPlayer *)(brain->player))->liftInput = 0.0f;
#line 138
                }
            }
            pattern = brain->pattern;
            if (pattern == 0) {
                dir = Wheel_GetDirectionSector((((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f) - 1.5707964f);
#line 143
                player = ((SharedPlayer *)(brain->player));
#line 144
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
                    ((SharedPlayer *)(brain->player))->strafe = -strafeSpeed;
#line 149
                } else {
                    goto block_41;
                }
            } else if (pattern == 1) {
                dir = Wheel_GetDirectionSector((((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f) + 1.5707964f);
#line 154
                player = ((SharedPlayer *)(brain->player));
#line 155
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (brain->clearance[dir] < 100.0f) {
block_41:
                    ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 161
                    brain->pattern = 2;
                } else {
                    ((SharedPlayer *)(brain->player))->strafe = strafeSpeed;
#line 164
                }
            } else {
                ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 167
            }
            brain->queue[0] = -1;
            fireTimer = brain->jumpTimer - 1;
            brain->jumpTimer = fireTimer;
            if ((fireTimer == 0) && ((Graphu64_NextRandom() % 100) < (s32) difficultySetting)) {
                playerValue = ((SharedPlayer *)(brain->player));
#line 173
                playerValue->actionFlags = (s32)((u32)playerValue->actionFlags | 0x10U);
            }
            if (brain->jumpTimer < 0) {
                brain->jumpTimer = ((Graphu64_NextRandom() % 2) + 2) * 15;
            }
            Portal_DispatchActorBehavior(brain);
        } else {
            brain->mode = route;
            Nav_SteerAlongRoute(brain);
            Nav_UpdatePlayerSteering(brain);
        }
        if (route != brain->fallback) {
            brain->fallback = route;
            if (Route_GetRouteRelation(routes, brain->current, route) == 0) {
                Scaled_SetBehaviourState(brain,1);
            }
        }
    }
}

/* 802106E0_12.CPP */
/* Drives close-range combat: pursuit, retreat and strafing around a target, bailing out when it gets too far away. */

void Nav_UpdateCloseCombat(SharedPlayer *actor) {
    char *routes;
    s32 mine, theirs, dir, route;
    SharedPlayer *player;
    SharedPlayer *target;
    AiController *brain;
    CVector3 *pos;
    f32 dist, near, far, range, speed, strafe;
    s32 pattern;

    brain = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
#line 207
    Nav_RunBehaviorHandler(brain);
    player = ((SharedPlayer *)(brain->target));
#line 209
    routes = &g_navigationGraph;
    if (player != 0) {
        if (!((u32)brain->frames & 3U)) {
            brain->visible = Scaled_HasLineOfSight(brain, player);
        }
        brain->frames += 1;
        target = ((SharedPlayer *)(((SharedPlayer *)(brain->target))->actor.behavior.animation));
#line 216
        mine = (s32)((u32)((SharedPlayer *)(brain->player))->actor.motionState & 0x3000U);
#line 217
        theirs = ((u32)target->actor.motionState & 0x3000U) != 0;
        if (mine && !theirs) {
            Scaled_SetBehaviourState(brain, 12);
            return;
        }
        route = ((AiController *)(target->aiController))->current;
#line 223
        if ((u32)navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(routes, route)) & 0x400U) {
            ((brain->target) = (void *)(0));
#line 225
            Nav_SelectPlayerState(brain);
            return;
        }
        if (brain->visible != 0) {
            speed = Scaled_ScaleCharacterSettingByDifficulty(brain);
            strafe = speed;
            if (--brain->timer <= 0) {
                brain->timer = Graphu64_NextRandom() % 4 + 2;
                brain->pattern = Graphu64_NextRandom() % 2;
                brain->distance2E0 = Graphu64_NextRandom() % 32400 + 10000;
            }
            pos = &target->actor.position0;
            Nav_SteerTowardPoint(brain, pos, 2.0f, Scaled_UpdateDifficultyAimJitter(brain));
            dist = Graphu64_GetSquaredDistance(pos, &((SharedPlayer *)(brain->player))->actor.position0);
#line 239
            if (dist > 377487.3f) {
                brain->combat = 5;
                Scaled_SetBehaviourState(brain, 6);
                return;
            }
            near = dist + 10000.0f;
            range = (f32)brain->distance2E0;
            if (near < 0.0f) {
                if (range < -near) {
                    goto fwd;
                }
                goto back_test;
            }
            if (range < near) {
fwd:
                dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f);
#line 255
                player = ((SharedPlayer *)(brain->player));
#line 256
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
                    ((SharedPlayer *)(brain->player))->liftInput = 1.0f;
#line 261
                } else {
                    goto stop;
                }
            } else {
back_test:
                far = dist - 10000.0f;
                range = (f32)brain->distance2E0;
                if (far < 0.0f) {
                    if (-far < range) {
                        goto back;
                    }
                    goto stop;
                }
                if (far < range) {
back:
                    dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw);
#line 277
                    player = ((SharedPlayer *)(brain->player));
#line 278
                    if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                        Wheel_MeasureWheelClearance(player, dir);
                    }
                    if (!(brain->clearance[dir] < 100.0f)) {
                        ((SharedPlayer *)(brain->player))->liftInput = -1.0f;
#line 283
                    } else {
                        goto stop;
                    }
                } else {
stop:
                    ((SharedPlayer *)(brain->player))->liftInput = 0.0f;
#line 289
                }
            }
            pattern = brain->pattern;
            if (pattern == 0) {
                dir = Wheel_GetDirectionSector((((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f) - 1.5707964f);
#line 294
                player = ((SharedPlayer *)(brain->player));
#line 295
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
                    ((SharedPlayer *)(brain->player))->strafe = -strafe;
#line 300
                } else {
                    goto halt;
                }
            } else if (pattern == 1) {
                dir = Wheel_GetDirectionSector((((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f) + 1.5707964f);
#line 305
                player = ((SharedPlayer *)(brain->player));
#line 306
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (brain->clearance[dir] < 100.0f) {
halt:
                    ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 312
                    brain->pattern = 2;
                } else {
                    ((SharedPlayer *)(brain->player))->strafe = strafe;
#line 315
                }
            } else {
                ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 318
            }
            brain->queue[0] = -1;
            if (--brain->jumpTimer == 0 && (Graphu64_NextRandom() % 100) < (s32)speed) {
                ((SharedPlayer *)(brain->player))->actionFlags = (s32)((u32)((SharedPlayer *)(brain->player))->actionFlags | 0x10U);
#line 322
            }
            if (brain->jumpTimer < 0) {
                brain->jumpTimer = ((Graphu64_NextRandom() % 1) + 2) * 15;
            }
            Portal_DispatchActorBehavior(brain);
        } else {
            brain->mode = route;
            Nav_SteerAlongRoute(brain);
            Nav_UpdatePlayerSteering(brain);
        }
        if (route != brain->fallback) {
            brain->fallback = route;
            if (Route_GetRouteRelation(routes, brain->current, route) == 0) {
                Scaled_SetBehaviourState(brain, 1);
            }
        }
    }
}

/* 802106E0_13.CPP */
/* Runs a computer player's chase state: refreshes its view through Nav_RunBehaviorHandler and, without a target, returns to roaming (state 2); otherwise re-checks the target's visibility every fourth frame through Nav_CheckTarget_de, backs off (state 12) when only it is on the upper layer, switches to close combat (state 7, sub-state 13) within 600 units, re-rolls its strafe pattern through Nav_RollRandom_de when its timer runs out, steers at the target through Nav_SteerAtTarget_de and strafes left or right at 0.4 of its speed while Wheel_MeasureWheelClearance reports room to walk, stopping otherwise, then drives through Portal_DispatchActorBehavior; losing sight of the target or failing to re-route to the target's new node through Route_GetRouteRelation also returns it to roaming. */


void Nav_UpdateVisiblePursuit(SharedPlayer *actor) {
    AiController *brain;
    s32 mine;
    SharedPlayer *target;
    s32 node;
    f32 speed;
    s32 dir;
    s32 roll;
    s32 theirs;

    brain = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
#line 356
    Nav_RunBehaviorHandler(brain);
    if (((uintptr_t)(brain->target))== 0) {
#line 358
        ((brain->target) = (void *)(0));
#line 359
        Scaled_SetBehaviourState(brain, 2);
        return;
    }
    if (!((u32)brain->frames & 3U)) {
        brain->visible = Scaled_HasLineOfSight(brain, ((void *)(brain->target)));
#line 364
    }
    brain->frames++;
    target = ((SharedPlayer *)(((SharedPlayer *)(brain->target))->actor.behavior.animation));
#line 367
    mine = (s32)((u32)((SharedPlayer *)(brain->player))->actor.motionState & 0x3000U);
#line 368
    theirs = ((u32)target->actor.motionState & 0x3000U) != 0;
    if (mine && !theirs) {
        Scaled_SetBehaviourState(brain, 12);
        return;
    }
    node = ((AiController *)(target->aiController))->current;
#line 374
    if (brain->visible != 0) {
        if (Graphu64_GetSquaredDistance(&target->actor.position0, &((SharedPlayer *)(brain->player))->actor.position0) < 360000.0f) {
#line 376
            brain->combat = 13;
            Scaled_SetBehaviourState(brain, 7);
            return;
        }
        speed = Scaled_ScaleCharacterSettingByDifficulty(brain) * 0.4f;
        if (--brain->timer <= 0) {
            brain->timer = Graphu64_NextRandom() % 4 + 12;
            brain->pattern = Graphu64_NextRandom() % 2;
            roll = Graphu64_NextRandom();
            if (roll / 2 * 2 == roll - 1) {
                brain->pattern = 2;
            }
        }
        Nav_SteerTowardPoint(brain, &target->actor.position0, 2.0f, Scaled_UpdateDifficultyAimJitter(brain));
        if (brain->pattern == 0) {
            dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f - 1.5707964f);
#line 392
            if (((SharedPlayer *)(brain->player))->playerIndex % 2 == g_lightingBufferIndex) {
#line 393
                Wheel_MeasureWheelClearance(((void *)(brain->player)), dir);
#line 394
            }
            if (brain->clearance[dir] < 100.0f) {
                goto stop;
            }
            ((SharedPlayer *)(brain->player))->strafe = -speed;
#line 399
        } else if (brain->pattern == 1) {
            dir = Wheel_GetDirectionSector(((SharedPlayer *)(brain->player))->actor.yaw - 3.1415927f + 1.5707964f);
#line 401
            if (((SharedPlayer *)(brain->player))->playerIndex % 2 == g_lightingBufferIndex) {
#line 402
                Wheel_MeasureWheelClearance(((void *)(brain->player)), dir);
#line 403
            }
            if (brain->clearance[dir] < 100.0f) {
            stop:
                ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 407
                brain->pattern = 2;
            } else {
                ((SharedPlayer *)(brain->player))->strafe = speed;
#line 410
            }
        } else {
            ((SharedPlayer *)(brain->player))->strafe = 0.0f;
#line 413
        }
        brain->queue[0] = -1;
        Portal_DispatchActorBehavior(brain);
    } else {
        ((brain->target) = (void *)(0));
#line 418
        Scaled_SetBehaviourState(brain, 2);
    }
    if (node != brain->fallback) {
        brain->fallback = node;
        if (Route_GetRouteRelation(&g_navigationGraph, brain->current, node) == 0) {
            ((brain->target) = (void *)(0));
#line 424
            Scaled_SetBehaviourState(brain, 2);
        }
    }
}

/* 802106E0_14.CPP */
void Nav_InitPursuitStrafe(struct SharedPlayer *closeAttackActor) {
    SharedPlayer *actor = closeAttackActor;
    SharedPlayer *level1 = ((SharedPlayer *)(actor->actor.behavior.animation));
#line 434
    AiController *inner = ((AiController *)(level1->aiController));
#line 435
    s32 r1, r2;

    inner->handlerIndex = 0;
    Scaled_ResetBehaviorState(inner);

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 12;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;
}
