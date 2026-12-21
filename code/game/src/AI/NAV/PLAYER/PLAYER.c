#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/VECTOR4F.H"
#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/REC.H"
#include "AI/NAV/NAV_UPDATECOMPUTERPLAYERSTATUS.H"
#include "COMMON/SHAREDPLAYER.H"

/* 80208000.CPP */
/* Resets a player controller: marks the active, requested and committed selections empty, sets the
   request kind to 0xB, clears the four link words at 0x14 to -1, resets the stage counters at 0x1BC
   and 0x1C8 and the target list, installs the default table g_playerDefaultBehaviorTable through Scaled_SetBehaviorTable and mode
   2 through Scaled_SetBehaviourState_Player, zeroes the tracking values from 0x23C to 0x260, runs the resets
   Nav_ResetWheelProbeState, Scaled_ResetBehaviorState and Scaled_ClearAuxiliaryBehaviorState, and clears the remaining state words. */

extern void Scaled_SetBehaviorTable(void *, char *);
extern void Scaled_SetBehaviourState(void *, s32);
extern void Nav_ResetWheelProbeState(void *);

extern void Scaled_ClearAuxiliaryBehaviorState(void *);

void Nav_ResetPlayerState(s32 *state) {
    s32 i;

    AiController *ai = (AiController *)state;
    _Static_assert(sizeof(Brain) == sizeof(AiController), "AI state stride");
    _Static_assert(__builtin_offsetof(Brain, behaviour) == __builtin_offsetof(AiController, behaviour), "AI behaviour");
    ai->current = ai->previous = ai->fallback = ai->routeGoal = -1;
    ai->mode = 11;
    __builtin_memset(&ai->destination, 0, sizeof ai->destination);
    for (i = 0; i < 4; ++i) ai->queue[i] = -1;
    ((Brain *)state)->unk1BC = 0xFFFF;
    ((Brain *)state)->state = 0;
    ((Brain *)state)->unk1C8 = 0;
    ai->candidateCount = 1;
    ai->target = ai->preferred = ai->routeObject = 0;
    ai->routeState = -1;
    ((Brain *)state)->unk224 = -1;
    ((Brain *)state)->unk228 = 0;
    for (i = 0; i < 10; i++) {
        ai->candidates[i] = 0;
        ai->candidateAccepted[i] = ai->candidateDistances[i] = 0;
    }
    ((Brain *)state)->unk238 = 0;
    Scaled_SetBehaviorTable(state, &g_playerDefaultBehaviorTable);
    Scaled_SetBehaviourState(state, 2);
    ((Brain *)state)->tracking[0] = 0.0f;
    ((Brain *)state)->w23C = 0;
    ((Brain *)state)->w240 = 0;
    ((Brain *)state)->tracking[3] = ((Brain *)state)->tracking[4] = ((Brain *)state)->tracking[1] =
        ((Brain *)state)->tracking[2] = ((Brain *)state)->tracking[5] = ((Brain *)state)->tracking[6] =
        ((Brain *)state)->tracking[7] = ((Brain *)state)->tracking[0];
    Nav_ResetWheelProbeState(state);
    Scaled_ResetBehaviorState(state);
    Scaled_ClearAuxiliaryBehaviorState(state);
    ((Brain *)state)->frames = 0;
    ((Brain *)state)->visible = 0;
    ((Brain *)state)->fireTimer = -1;
    ((Brain *)state)->cooldown = 0;
    ((Brain *)state)->unk328 = 0;
    ((Brain *)state)->timer = 0;
    ((Brain *)state)->unk2E4 = 0;
    ((Brain *)state)->unk2EC = 0;
    ((Brain *)state)->unk2E8 = 0;
    ((Brain *)state)->pattern = 0;
    ((Brain *)state)->distance = 0;
    ((Brain *)state)->unk32C = -1;
}

/* Nav_UpdateComputerPlayerStatus_Player.CPP */
/* Updates a computer player's brain for the frame: fixes its route start, runs its planner through Scaled_UpdateTargetPitch and its state callback, counts down its cooldown at 0x324, and for a displayed player sets the health meter from its health over the character's maximum (400 for kinds 11 and 12, 300 for 13 and 14, otherwise Player_GetMaxHealth_Player), as a percentage, rescaled for kind 14 by the difficulty g_difficulty; in the tutorial (g_matchRoundCounters) kind 11 also shows the timer and refills its ammunition, then the meter is drawn through OnScreen_SetFirstBarTarget or OnScreen_SetSecondBarTarget; finally it restarts a stalled player (state 0x12) through Scaled_HandlePlayerTimeout. */

extern unsigned char g_tutorialStatusBars[];
#define g_tutorialStatusBars STORAGE_VIEW(g_tutorialStatusBars, char[])

extern void Scaled_UpdateTargetPitch(Brain *);
extern s32 Player_GetMaxHealth(SharedPlayer *);
extern void OnScreen_SetSecondBarTarget(char *, s32);
extern void ContPad_ClearControllerInput(char *);
extern void Scaled_HandlePlayerTimeout(Brain *);

void Nav_UpdateComputerPlayerStatus(Brain *brain) {
    s32 health;
    s32 maximum;
    f32 meter;
    s32 kind;
    CGameStatus *tutorial;
    SharedPlayer *player;

    if (((Shared_ActorView *)brain->player)->remote == 0) {
#line 108
        return;
    }
    if (brain->route == -1) {
        brain->route = brain->start;
    }
    Scaled_UpdateTargetPitch(brain);
    if (((uintptr_t)(((AiBehaviourEntry *)(brain->behaviour))->update))!= 0) {
#line 115
        ((void (*)(SharedPlayer *, s32))(((AiBehaviourEntry *)(brain->behaviour))->update))(((SharedPlayer *)(brain->player)), 0);
#line 116
    }
    if (brain->cooldown > 0) {
        brain->cooldown--;
    }
    if (((struct Record *)(((Shared_ActorView *)brain->player)->controls))->display != 0) {
#line 121
        health = ((Shared_ActorView *)brain->player)->health >> 8;
#line 122
        kind = ((struct Record *)(((Shared_ActorView *)brain->player)->controls))->characterId;
#line 123
        if (kind == 11) {
            maximum = 400;
        } else if (kind == 12) {
            maximum = 400;
        } else if (kind == 14) {
            maximum = 300;
        } else if (kind == 13) {
            maximum = 300;
        } else {
            maximum = Player_GetMaxHealth(((SharedPlayer *)(brain->player))) >> 8;
#line 133
        }
        meter = (f32)health / (f32)maximum * 100.0f;
        if (((struct Record *)(((Shared_ActorView *)brain->player)->controls))->characterId == 14) {
#line 136
            if (meter == 0.0f) {
                meter = (3 - g_gameSettings.counters.m_nTalsetLives) * 33;
            } else {
                meter *= 0.33333334f;
                meter += (2 - g_gameSettings.counters.m_nTalsetLives) * 33;
            }
            if (meter < 0.0f) {
                meter = 0.0f;
            }
        }
        tutorial = &g_gameSettings.counters;
        if (tutorial->enabled != 0) {
            if (((struct Record *)(((Shared_ActorView *)brain->player)->controls))->characterId == 11) {
#line 149
                OnScreen_SetFirstBarTarget(g_tutorialStatusBars, (f32)tutorial->m_nBastilleShield);
                if (tutorial->m_nBastilleTimer > 0) {
                    tutorial->m_nBastilleTimer--;
                    ContPad_ClearControllerInput(((Shared_ActorView *)brain->player)->profile);
#line 153
                    brain->w23C = 0;
                    brain->w240 = 0;
                }
                if (tutorial->m_nBastilleTimer == 0 && ((Shared_ActorView *)brain->player)->health > 0) {
#line 157
                    tutorial->m_nBastilleShield = 100;
                    tutorial->m_nBastilleTimer = -1;
                    Player_SetPlayerState(((SharedPlayer *)(brain->player)), ((void *)(brain->player)), 2);
#line 160
                }
            }
            if (((struct Record *)(((Shared_ActorView *)brain->player)->controls))->display == 1) {
#line 163
                OnScreen_SetFirstBarTarget(g_tutorialStatusBars, meter);
            } else {
                OnScreen_SetSecondBarTarget(g_tutorialStatusBars, meter);
            }
        }
    }
    player = ((SharedPlayer *)(brain->player));
#line 170
    if (((Shared_ActorView *)player)->action == 18) {
        ((Shared_ActorView *)player)->stalledFrames++;
        Scaled_HandlePlayerTimeout(brain);
    }
}

extern CNavData g_navigationGraph;
float Graphu64_GetPointDistance(void *, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
f32 Nav_SteerTowardPoint(PlayerAimBrainView *, CVector3 *, f32, f32);
void Scaled_SetPitchFromAngle(PlayerAimBrainView *, f32);
void Portal_DispatchActorBehavior(AiController *);
float R_Sqrtf(float);
NavigationPoint *Portal_GetGraphPoint(CNavData *,s32);
void *Portal_GetStridedTableEntry(CNavData *,s32);
extern NavigationSearchNode *Portal_FindSearchNode(void *, s32);
s32 Portal_FindLinkIndex(CNavData *,s32,s32);
s32 Scaled_AdvanceNodeQueue(AiController *);
typedef struct GroundObject { char pad[0x18]; void *resource; } GroundObject;
GroundObject *InstHdr_GetEnabledItemValue(Player *);
extern f32 g_jumpLinkStartDistance;
extern f32 g_jumpLinkNegativeAimTolerance;
extern f32 g_jumpLinkPositiveAimTolerance;
extern f32 g_platformLinkStartDistance;
extern f32 g_platformBoardingDistance;
extern f32 g_platformRiderHorizontalTolerance;
extern f32 g_platformExitEndpointDistance;
extern f32 g_routeIntermediateNodeReach;
extern f32 g_routeFinalNodeReach;
void Nav_SteerAlongRoute(AiController *controller) {
    CNavData *graph = &g_navigationGraph;
    CVector3 delta;
    Player *player;
    NavigationPoint *point;
    NavigationPoint *goal;
    NavigationPoint *start;
    NavigationPoint *entry;
    NavigationPortal *portal;
    NavigationSearchNode *node;
    GroundObject *ground;
    CVector3 *pos;
    f32 distance;
    f32 offset;
    f32 reach;
    f32 gap;
    s32 from;
    s32 link;
    s32 riding;
    s32 moving;

    player = ((Player *)(controller->player));
#line 221
    if (controller->mode != -1) {
        controller->routeComplete = 0;
        controller->holdMovement = 0;
        controller->airPitchNode = 0;
        controller->jumpLinkActive = 0;
        controller->kindFourLinkActive = 0;
        if (controller->queue[0] != -1) {
                point = Portal_GetGraphPoint(graph, controller->queue[0]);
                pos = &((Player *)(controller->player))->pos;
#line 230
                distance = Graphu64_GetPointDistance(pos, point);
                controller->airPitchNode = (navigation_attributes(point) & 0x300000) != 0;
                if (controller->queue[0] == controller->current) {
                    link = Portal_FindLinkIndex(graph, controller->previous, controller->queue[0]);
                } else {
                    link = Portal_FindLinkIndex(graph, controller->current, controller->queue[0]);
                }
                if (link > 0) {
                    portal = Portal_GetStridedTableEntry(graph, link);
                    if (portal->kind == 4) {
                        controller->kindFourLinkActive = 1;
                    }
                    if (portal->kind == 8) {
                        Graphu64_GetPointDistance(pos, Portal_GetGraphPoint(graph, controller->current));
                        goal = Portal_GetGraphPoint(graph, controller->queue[0]);
                        controller->jumpLinkActive = 1;
                        if (link != controller->previousPortalLink) {
                            controller->linkTraversalPhase = 0;
                            controller->previousPortalLink = link;
                        }
                        if (controller->linkTraversalPhase == 0) {
                            start = Portal_GetGraphPoint(graph, controller->current);
                            Graphu64_SubtractVectors(&delta, pos, &start->position);
                            if (!(R_Sqrtf(delta.x * delta.x + delta.z * delta.z) < g_jumpLinkStartDistance)) {
                                controller->destination = start->position;
                                return;
                            }
                            controller->linkTraversalPhase = 1;
                        }
                        if (controller->linkTraversalPhase == 1) {
                            controller->destination = goal->position;
                            offset = Nav_SteerTowardPoint(controller, &controller->destination, 2.0f, 0.0f);
                            if (offset < 0.0f ? g_jumpLinkNegativeAimTolerance < -offset : g_jumpLinkPositiveAimTolerance < offset) {
                                controller->holdMovement = 1;
                                return;
                            }
                            controller->linkTraversalPhase = 2;
                        }
                        if (controller->linkTraversalPhase == 2) {
                            controller->destination = goal->position;
                            controller->linkTraversalPhase = 3;
                            return;
                        }
                        if (controller->linkTraversalPhase == 3) {
                            controller->destination = goal->position;
                            controller->linkTraversalPhase = 4;
                            return;
                        }
                        if (controller->linkTraversalPhase == 4) {
                            controller->destination = goal->position;
                            controller->linkTraversalPhase = 5;
                            return;
                        }
                        if (controller->linkTraversalPhase == 5) {
                            controller->destination = goal->position;
                            ((Shared_ActorView *)player)->actionFlags |= 0x10;
                            controller->linkTraversalPhase = 6;
                            return;
                        }
                        if (controller->linkTraversalPhase == 6) {
                            {
                            s32 jumping, falling;
                            moving = ((LevelActor *)controller->player)->motionState;
#line 293
                            jumping = moving & 0x2000;
                            falling = moving & 0x1000;
                            if (jumping || falling) {
                                controller->linkTraversalPhase = 2;
                            }
                            }
                            controller->destination = goal->position;
                        }
                    } else if (portal->kind == 5) {
                        if (controller->linkTraversalPhase == 0) {
                            entry = Portal_GetGraphPoint(graph, controller->current);
                            if (!(Graphu64_GetPointDistance(pos, entry) < g_platformLinkStartDistance)) {
                                controller->destination = entry->position;
                                return;
                            }
                            controller->linkTraversalPhase = 1;
                        }
                        if (controller->linkTraversalPhase == 1) {
                            node = Portal_FindSearchNode(graph, controller->current);
                            if (Graphu64_GetPointDistance(&((struct NavigationPlatform *)(node->platform))->pos, &node->endpoint) < g_platformBoardingDistance) {
#line 313
                                controller->destination = ((struct NavigationPlatform *)(node->platform))->pos;
#line 314
                                ((Shared_ActorView *)player)->actionFlags |= 0x10;
                                controller->linkTraversalPhase = 2;
                                return;
                            }
                            controller->destination = node->endpoint;
                            controller->holdMovement = 1;
                        }
                        if (controller->linkTraversalPhase == 2) {
                            riding = 0;
                            ground = InstHdr_GetEnabledItemValue(((Player *)(controller->player)));
#line 324
                            if (ground != 0) {
                                riding = ((ActorMotionResource *)(ground->resource))->kind == 2;
                            }
                            Graphu64_SubtractVectors(&delta, pos, &((struct NavigationPlatform *)(Portal_FindSearchNode(graph, controller->current)->platform))->pos);
#line 328
                            gap = R_Sqrtf(delta.x * delta.x + delta.z * delta.z);
                            if (riding != 0 && gap < g_platformRiderHorizontalTolerance) {
                                controller->linkTraversalPhase = 3;
                            } else {
                                controller->destination = ((struct NavigationPlatform *)(Portal_FindSearchNode(graph, controller->current)->platform))->pos;
#line 333
                                return;
                            }
                        }
                        if (controller->linkTraversalPhase == 3) {
                            riding = 0;
                            ground = InstHdr_GetEnabledItemValue(((Player *)(controller->player)));
#line 339
                            if (ground != 0) {
                                riding = ((ActorMotionResource *)(ground->resource))->kind == 2;
                            }
                            if (riding == 0) {
                                controller->linkTraversalPhase = 0;
                            }
                            point = Portal_GetGraphPoint(graph, controller->queue[0]);
                            node = Portal_FindSearchNode(graph, controller->queue[0]);
                            if (Graphu64_GetPointDistance(&((struct NavigationPlatform *)(node->platform))->pos, &node->endpoint) < g_platformExitEndpointDistance) {
#line 348
                                controller->destination = point->position;
                                ((Shared_ActorView *)player)->actionFlags |= 0x10;
                            } else {
                                controller->destination = point->position;
                                controller->holdMovement = 1;
                                return;
                            }
                        }
                    } else {
                        controller->linkTraversalPhase = 0;
                    }
                } else {
                    controller->linkTraversalPhase = 0;
                }
                if (controller->queue[1] == -1) {
                    reach = g_routeFinalNodeReach;
                } else {
                    reach = g_routeIntermediateNodeReach;
                    if (navigation_point_flags(point) & 0x100) {
                        reach = g_routeFinalNodeReach;
                    }
                }
                if (distance < reach && controller->current == controller->queue[0]) {
                    if (Scaled_AdvanceNodeQueue(controller) == 0) {
                        return;
                    }
                }
        } else {
            controller->routeComplete = 1;
            return;
        }
    } else {
        controller->routeComplete = 1;
        return;
    }
    if (controller->queue[0] != -1) {
        point = Portal_GetGraphPoint(graph, controller->queue[0]);
        if (navigation_point_flags(point) & 2) {
            controller->destination = controller->home;
            return;
        }
        controller->destination = point->position;
    }
}

extern f32 g_playerSteeringFallDistance;
extern f32 g_playerSteeringNegativeFallAngle;
extern f32 g_playerSteeringPositiveFallAngle;
extern f32 g_playerSteeringFallForward;
extern f32 g_playerSteeringFirstAirForward;
extern f32 g_playerSteeringHeadingOffset;
extern f32 g_playerSteeringAirForward;
extern f32 g_playerSteeringDescendingPoseForward;
extern f32 g_playerSteeringAscendingPoseForward;

static __inline__ void navigationTurnLeft(CVector3 *v) {
    v->y = v->x;
    v->x = -v->z;
    v->z = v->y;
    v->y = 0.0f;
}
static __inline__ void navigationTurnRight(CVector3 *v) {
    v->y = v->x;
    v->x = v->z;
    v->z = -v->y;
    v->y = 0.0f;
}
void Nav_UpdatePlayerSteering(AiController *controller) {
    CNavData *graph;
    CVector3 delta;
    CVector3 desired;
    CVector3 facing;
    CVector3 tangent;
    CVector3 *destination;
    CVector3 *position;
    Player *player;
    f32 value;
    f32 angle;
    f32 distance;
    f32 projection;
    s32 jumping;
    s32 falling;

    if (controller->routeComplete == 0) {
        destination = &controller->destination;
        jumping = ((LevelActor *)controller->player)->motionState & 0x2000;
#line 434
        player = ((Player *)(controller->player));
#line 435
        position = &player->pos;
        falling = ((LevelActor *)player)->motionState & 0x1000;
        Graphu64_SubtractVectors(&delta, destination, position);
        distance = R_Sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        graph = &g_navigationGraph;
        if (falling) {
            if (g_playerSteeringFallDistance < distance) {
                angle = Nav_SteerTowardPoint(controller, destination, 2.0f, 0.0f);
                if (angle < 0.0f ? -angle < g_playerSteeringNegativeFallAngle : angle < g_playerSteeringPositiveFallAngle) {
                    ((Shared_ActorView *)player)->forwardInput = g_playerSteeringFallForward;
                }
                if ((jumping || falling) && controller->airPitchNode) {
                    value = delta.y;
                    Scaled_SetPitchFromAngle(controller, XMath_EvaluateArcTangentTwo(value, R_Sqrtf(delta.x * delta.x + delta.z * delta.z)));
                    ((Shared_ActorView *)player)->forwardInput = g_playerSteeringFirstAirForward;
                }
            }
        } else {
            Nav_SteerTowardPoint(controller, destination, 2.0f, 0.0f);
            angle = ((LevelActor *)controller->player)->yaw + g_playerSteeringHeadingOffset;
#line 455
            facing.x = R_Sinf(angle);
            facing.y = 0.0f;
            facing.z = R_Cosf(angle);
            angle = XMath_EvaluateArcTangentTwo(controller->destination.z - position->z, controller->destination.x - position->x);
            desired.x = R_Cosf(angle);
            desired.y = 0.0f;
            desired.z = R_Sinf(angle);
            ((Shared_ActorView *)player)->forwardInput = desired.x * facing.x + desired.y * facing.y + desired.z * facing.z;
            if (graph != 0 && controller->current != -1) {
                angle = 0.0f;
            }
            tangent = Portal_GetGraphPoint(graph, controller->current)->position;
            tangent.x -= controller->destination.x;
            tangent.z -= controller->destination.z;
            navigationTurnLeft(&tangent);
            value = XMath_EvaluateArcTangentTwo(tangent.z, tangent.x);
            tangent.x = R_Cosf(value);
            tangent.z = R_Sinf(value);
            projection = desired.x * tangent.x + desired.y * tangent.y + desired.z * tangent.z;
            tangent.x *= projection;
            tangent.z *= projection;
            navigationTurnRight(&facing);
            tangent.z = tangent.x * facing.x + tangent.z * facing.z;
            ((Shared_ActorView *)player)->lateralInput = tangent.z;
        }
        if ((jumping || falling) && controller->airPitchNode) {
            value = delta.y;
            Scaled_SetPitchFromAngle(controller, XMath_EvaluateArcTangentTwo(value, R_Sqrtf(delta.x * delta.x + delta.z * delta.z)));
            ((Shared_ActorView *)player)->forwardInput = g_playerSteeringAirForward;
        }
        if (((Shared_ActorView *)controller->player)->action == 15) {
#line 486
            if (position->y > controller->destination.y) {
                ((Shared_ActorView *)player)->forwardInput = g_playerSteeringDescendingPoseForward;
            } else {
                ((Shared_ActorView *)player)->forwardInput = g_playerSteeringAscendingPoseForward;
            }
        }
        if (controller->holdMovement) {
            ((Shared_ActorView *)player)->lateralInput = 0.0f;
            ((Shared_ActorView *)player)->forwardInput = 0.0f;
        }
    }
}

f32 Nav_SteerTowardPoint(PlayerAimBrainView *, CVector3 *, f32, f32);

extern f32 g_targetSteeringFallDistance;
extern f32 g_targetSteeringNegativeFallAngle;
extern f32 g_targetSteeringPositiveFallAngle;
extern f32 g_targetSteeringFallForward;
extern f32 g_targetSteeringFirstAirForward;
extern f32 g_targetSteeringHeadingOffset;
extern f32 g_targetSteeringAirForward;
extern f32 g_targetSteeringDescendingPoseForward;
extern f32 g_targetSteeringAscendingPoseForward;

void Nav_UpdateTargetSteering(AiController *controller) {
    CNavData *graph;
    LevelActor *target;
    CVector3 delta;
    CVector3 desired;
    CVector3 facing;
    CVector3 tangent;
    CVector3 steer;
    CVector3 *destination;
    CVector3 *position;
    Player *player;
    f32 value;
    f32 angle;
    f32 distance;
    f32 projection;
    s32 jumping;
    s32 falling;

    target = ((LevelActor *)(controller->target));
#line 530
    if (target == 0 || controller->jumpLinkActive != 0 || controller->kindFourLinkActive != 0 || controller->linkTraversalPhase != 0) {
        Nav_SteerTowardPoint(controller, &controller->destination, 2.0f, 0.0f);
    } else {
        Nav_SteerTowardPoint(controller, &target->position0, 2.0f, 0.0f);
#line 534
        Portal_DispatchActorBehavior(controller);
    }
    if (controller->routeComplete == 0) {
        destination = &controller->destination;
        jumping = ((LevelActor *)controller->player)->motionState & 0x2000;
#line 539
        player = ((Player *)(controller->player));
#line 540
        position = &player->pos;
        falling = ((LevelActor *)player)->motionState & 0x1000;
        Graphu64_SubtractVectors(&delta, destination, position);
        distance = R_Sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        graph = &g_navigationGraph;
        if (falling) {
            if (g_targetSteeringFallDistance < distance) {
                angle = Nav_SteerTowardPoint(controller, destination, 2.0f, 0.0f);
                if (angle < 0.0f ? -angle < g_targetSteeringNegativeFallAngle : angle < g_targetSteeringPositiveFallAngle) {
                    ((Shared_ActorView *)player)->forwardInput = g_targetSteeringFallForward;
                }
                if ((jumping || falling) && controller->airPitchNode) {
                    value = delta.y;
                    Scaled_SetPitchFromAngle(controller, XMath_EvaluateArcTangentTwo(value, R_Sqrtf(delta.x * delta.x + delta.z * delta.z)));
                    ((Shared_ActorView *)player)->forwardInput = g_targetSteeringFirstAirForward;
                }
            }
        } else {
            angle = ((LevelActor *)controller->player)->yaw + g_targetSteeringHeadingOffset;
#line 559
            facing.x = R_Sinf(angle);
            facing.y = 0.0f;
            facing.z = R_Cosf(angle);
            desired.x = controller->destination.x - position->x;
            desired.z = controller->destination.z - position->z;
            desired.y = 0.0f;
            if (graph != 0 && controller->current != -1) {
                angle = 0.0f;
            }
            tangent = Portal_GetGraphPoint(graph, controller->current)->position;
            tangent.x -= controller->destination.x;
            tangent.z -= controller->destination.z;
            navigationTurnLeft(&tangent);
            value = XMath_EvaluateArcTangentTwo(tangent.z, tangent.x);
            tangent.x = R_Cosf(value);
            tangent.z = R_Sinf(value);
            projection = desired.x * tangent.x + desired.y * tangent.y + desired.z * tangent.z;
            tangent.x *= projection;
            tangent.z *= projection;
            steer.x = desired.x + tangent.x;
            steer.y = 0.0f;
            steer.z = desired.z + tangent.z;
            Graphu64_NormalizeVec3(&steer);
            ((Shared_ActorView *)player)->forwardInput = steer.x * facing.x + steer.y * facing.y + steer.z * facing.z;
            navigationTurnRight(&facing);
            ((Shared_ActorView *)player)->lateralInput = steer.x * facing.x + steer.z * facing.z;
        }
        if ((jumping || falling) && controller->airPitchNode) {
            value = delta.y;
            Scaled_SetPitchFromAngle(controller, XMath_EvaluateArcTangentTwo(value, R_Sqrtf(delta.x * delta.x + delta.z * delta.z)));
            ((Shared_ActorView *)player)->forwardInput = g_targetSteeringAirForward;
        }
        if (((Shared_ActorView *)controller->player)->action == 15) {
#line 592
            if (position->y > controller->destination.y) {
                ((Shared_ActorView *)player)->forwardInput = g_targetSteeringDescendingPoseForward;
            } else {
                ((Shared_ActorView *)player)->forwardInput = g_targetSteeringAscendingPoseForward;
            }
        }
        if (controller->holdMovement) {
            ((Shared_ActorView *)player)->lateralInput = 0.0f;
            ((Shared_ActorView *)player)->forwardInput = 0.0f;
        }
    }
}

/* 80208000_3.CPP */
/* Steers a computer player toward a point: measures the heading error to the point through Barrel_GetSignedAngleToPoint plus an offset, wrapped to -pi..pi, and when it exceeds the turn rate in degrees sets the player's steering at 0x69C to full lock beyond 60 degrees or to a half, quarter, eighth or tenth of lock beyond 30, 10 and 4 degrees, in the error's direction; then passes the brain's speed sum (by the player's gear at 0x594) in radians and the turn rate to Scaled_SetPitchFromAngle_Player and returns the heading error. */

extern f32 Barrel_GetSignedAngleToPoint(PlayerAimActorView *, CVector3);
extern void Scaled_SetPitchFromAngle(PlayerAimBrainView *, f32);

const float g_Nav_SteerAlongRouteConstantWords[9] = {
    5e+01f, 0.26179942f, 0.26179942f, 5e+01f,
    5e+01f, 5e+01f, 5e+01f, 1e+02f,
    3e+01f,
};
#if !(defined(VERSION_US_REV1))
const float g_Nav_UpdatePlayerSteeringConstantWords_de_eu_eu_x_us[9] = {
    1e+01f, 0.26179942f, 0.26179942f, 0.5f,
    1.0f, 3.1415927f, 1.0f, -1.0f,
    1.0f,
};
#endif
#if !(defined(VERSION_US_REV1))
const float g_Nav_UpdateTargetSteeringConstantWords_de_eu_eu_x_us[9] = {
    1e+01f, 0.26179942f, 0.26179942f, 0.5f,
    1.0f, 3.1415927f, 1.0f, -1.0f,
    1.0f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_Nav_UpdatePlayerSteeringConstantWords_us_rev1[9] = {
    1e+01f, 0.26179942f, 0.26179942f, 0.5f,
    1.0f, 3.1415927f, 1.0f, -1.0f,
    1.0f,
};
#endif
#if defined(VERSION_US_REV1)
const float g_Nav_UpdateTargetSteeringConstantWords_us_rev1[9] = {
    1e+01f, 0.26179942f, 0.26179942f, 0.5f,
    1.0f, 3.1415927f, 1.0f, -1.0f,
    1.0f,
};
#endif
f32 Nav_SteerTowardPoint(PlayerAimBrainView *brain, CVector3 *target, f32 rate, f32 offset) {
    f32 angle;
    f32 direction;
    f32 limit;
    f32 scale;

    angle = Barrel_GetSignedAngleToPoint(((PlayerAimActorView *)(brain->player)), *target) + offset;
#line 651
    if (angle > 3.141593f) {
        angle -= 6.283186f;
    } else if (angle < -3.141593f) {
        angle += 6.283186f;
    }
    direction = -1.0f;
    if (angle > 0.0f) {
        direction = 1.0f;
    }
    limit = rate * 0.017453294f;
    if (angle < 0.0f ? limit < -angle : limit < angle) {
        if (angle < 0.0f ? 1.0471977f < -angle : 1.0471977f < angle) {
            ((Shared_ActorView *)brain->player)->turnInput = direction;
#line 664
        } else {
            if (angle < 0.0f ? 0.52359885f < -angle : 0.52359885f < angle) {
                scale = 0.5f;
            } else if (angle < 0.0f ? 0.17453295f < -angle : 0.17453295f < angle) {
                scale = 0.25f;
            } else if (angle < 0.0f ? 0.06981318f < -angle : 0.06981318f < angle) {
                scale = 0.125f;
            } else {
                scale = 0.1f;
            }
            ((Shared_ActorView *)brain->player)->turnInput = direction * scale;
#line 675
        }
    }
    Scaled_SetPitchFromAngle(brain, (((Shared_ActorView *)brain->player)->weapon.gear == 2 ? brain->speed[1] + brain->speed[3] : brain->speed[0] + brain->speed[2]) * 0.017453294f);
#line 678
    return angle;
}

/* 800C6CA8.CPP */

/* 800C6CCC.CPP */

/* 800C6CF0.CPP */

/* 800C6D64.CPP */
const float g_Scaled_UpdateTargetPitchConstantWords[5] = {
    0.9f, 0.7f, -9e+01f, 9e+01f,
    57.295776f,
};

/* 800C6D78.CPP */
/* ROM-grounded data: src/g_Scaled_SetPitchFromAngleConstantWords_Player.c */
const float g_Scaled_SetPitchFromAngleConstantWords[1] = {
    0.6366197f,
};

/* 800C6D7C.CPP */
/* ROM-grounded data: src/g_Scaled_HasLineOfSightConstantWords_Player.c */
const float g_Scaled_HasLineOfSightConstantWords[1] = {
    102.399994f,
};

/* 800C6D80.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Scaled_GetDifficultyEngagementAdjustmentConstantWords_de_eu_eu_x_us[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_Scaled_GetDifficultyEngagementAdjustmentConstantWords_us_rev1_Player.c */
const float g_Scaled_GetDifficultyEngagementAdjustmentConstantWords_us_rev1[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

/* 800C6D8C.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Scaled_GetScaledAggressionConstantWords_de_eu_eu_x_us[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_Scaled_GetScaledAggressionConstantWords_us_rev1_Player.c */
const float g_Scaled_GetScaledAggressionConstantWords_us_rev1[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

/* 800C6D98.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Scaled_ScaleCharacterSettingByDifficultyConstantWords[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

#if defined(VERSION_US_REV1)
const float k_PlayerEncodedWordsBlock13[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

/* 800C6DA4.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Scaled_GetScaledAttackRangeConstantWords_de_eu_eu_x_us[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_Scaled_GetScaledAttackRangeConstantWords_us_rev1_Player.c */
const float g_Scaled_GetScaledAttackRangeConstantWords_us_rev1[3] = {
    0.01f, 0.9f, 1.1f,
};
#endif

/* 800C6DB0_2.CPP */
/* ROM-grounded data: src/g_Scaled_UpdateDifficultyAimJitterConstantWords_Player.c */
const float g_Scaled_UpdateDifficultyAimJitterConstantWords[2] = {
    0.26179942f, 0.26179942f,
};

#if defined(VERSION_US)
unsigned int k_PlayerEncodedWordsBlock15[2] = {
    0x001C0000, 0x00080008,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_PlayerEncodedWordsBlock17[2] = {
    0x00229F54, 0x3B800000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_PlayerEncodedWordsBlock16[2] = {
    0x1440FFFD, 0x00000000,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
