#include <math.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/PLAYER_COMMAND.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/BOSS_STATE.H"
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
#include "AI/NAV/SIGHT.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/STALL.H"
#include "ANIM/RAY180.H"
#include "level/level_nav.h"
#include "PORT/BOSS_GAUGES.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "AI/NAV/PLAYER/PLAYER.H"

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

/** Seconds between two decisions of a bot. */
static const float THINK_SECONDS = 1.0f / 30.0f;

void Nav_ResetPlayerState(s32 *state) {
    s32 i;

    AiController *ai = (AiController *)(void *)state;
    ai->current = ai->previous = ai->fallback = ai->routeGoal = -1;
    ai->mode = 11;
    __builtin_memset(&ai->destination, 0, sizeof ai->destination);
    for (i = 0; i < 4; ++i) ai->queue[i] = -1;
    ai->node1BC = 0xFFFF;
    ai->handlerIndex = 0;
    ai->value1C8 = 0;
    ai->candidateCount = 1;
    ai->target = ai->preferred = ai->routeObject = 0;
    ai->routeState = -1;
    ai->patrolRoute = -1;
    ai->patrolRoutePosition = 0;
    for (i = 0; i < AI_CANDIDATE_SLOTS; i++) {
        ai->candidates[i] = 0;
        ai->candidateAccepted[i] = ai->candidateDistances[i] = 0;
    }
    ai->arrived = 0;
    Scaled_SetBehaviorTable(state, (char *)&g_playerDefaultBehaviorTable);
    Scaled_SetBehaviourState(state, 2);
    ai->aim = 0.0f;
    ai->fireRequested = 0;
    ai->actionFlagFrames = 0;
    ai->speed[2] = ai->speed[3] = ai->speed[0] = ai->speed[1] = ai->targetPosition.x = ai->targetPosition.y =
        ai->targetPosition.z = ai->aim;
    Nav_ResetWheelProbeState(state);
    Scaled_ResetBehaviorState(state);
    Scaled_ClearAuxiliaryBehaviorState(state);
    ai->frames = 0;
    ai->visible = 0;
    ai->jumpTimer = -1;
    ai->attackedSeconds = 0.0f;
    ai->lastAttacker = 0;
    ai->timer = 0;
    ai->actionDelay = 0;
    ai->alternateCountdown = 0;
    ai->actionDuration = 0;
    ai->pattern = 0;
    ai->distance2E0 = 0;
    ai->previousPortalLink = -1;
    ai->askedLift = ai->askedStrafe = 0.0f;
    ai->steppedAside = 0;
    ai->swapSeconds = 0.0f;
    ai->thinkSeconds = THINK_SECONDS; /* the first step decides */
    Nav_ResetStall(ai);
}

/* Nav_UpdateComputerPlayerStatus_Player.CPP */
/* Updates a computer player's brain for the frame: fixes its route start, runs its planner through Scaled_UpdateTargetPitch and its state callback, counts down its cooldown at 0x324, and for a displayed player sets the health meter from its health over the character's maximum (400 for kinds 11 and 12, 300 for 13 and 14, otherwise Player_GetMaxHealth_Player), as a percentage, rescaled for kind 14 by the difficulty g_difficulty; in the tutorial (g_matchRoundCounters) kind 11 also shows the timer and refills its ammunition, then the meter is drawn through OnScreen_SetFirstBarTarget or OnScreen_SetSecondBarTarget; finally it restarts a stalled player (state 0x12) through Scaled_HandlePlayerTimeout. */


extern void Scaled_UpdateTargetPitch(AiController *);
extern s32 Player_GetMaxHealth(SharedPlayer *);
extern void OnScreen_SetSecondBarTarget(char *, s32);
extern void ContPad_ClearControllerInput(char *);
extern void Scaled_HandlePlayerTimeout(AiController *);

/**
 * Sets the gauges of one boss from its health and, for Bastille, its shield. The first gauge is the
 * shield of Bastille or the health of a boss that fights in the first control mode, the second is
 * the health of every other boss.
 * @param boss A player with a gauge, in a boss fight.
 */
static void show_boss_gauges(SharedPlayer *boss) {
    const CGameStatus *fight = &g_gameSettings.counters;
    const s32 health = (s32)(floorf((f32)boss->health / 256.0f)); /* health is 24.8 fixed point */
    const s32 kind = (u8)boss->record->character;
    s32 maximum;
    if (kind == 11 || kind == 12) {
        maximum = 400;
    } else if (kind == 14 || kind == 13) {
        maximum = 300;
    } else {
        maximum = Player_GetMaxHealth(boss) / 256;
    }
    f32 meter = (f32)health / (f32)maximum * 100.0f;
    if (kind == 14) {
        if (meter == 0.0f) {
            meter = (f32)((3 - fight->m_nTalsetLives) * 33);
        } else {
            meter *= 0.33333334f;
            meter += (f32)((2 - fight->m_nTalsetLives) * 33);
        }
        if (meter < 0.0f) {
            meter = 0.0f;
        }
    }
    if (kind == 11) {
        OnScreen_SetFirstBarTarget((char *)&g_gameSession.hud, fight->m_nBastilleShield);
    }
    if (boss->record->controlMode == 1) {
        OnScreen_SetFirstBarTarget((char *)&g_gameSession.hud, (s32)meter);
    } else {
        OnScreen_SetSecondBarTarget((char *)&g_gameSession.hud, (s32)meter);
    }
}

void Nav_SettleBossGauges(const CPlayerPool *pool) {
    if (g_gameSettings.counters.enabled == 0) {
        return;
    }
    for (SharedPlayer *player = pool->m_ActiveList.head; player != nullptr; player = player->next) {
        if (player->record->controlMode != 0) {
            show_boss_gauges(player);
        }
    }
    OnScreen_SettleStatusBars(&g_gameSession.hud);
}

/**
 * Counts the waits of a bot down by the time of one decision.
 * @param brain The bot.
 */
static void count_waits(AiController *brain) {
    brain->attackedSeconds = fmaxf(0.0f, brain->attackedSeconds - THINK_SECONDS);
    brain->swapSeconds = fmaxf(0.0f, brain->swapSeconds - THINK_SECONDS);
}

void Nav_UpdateComputerPlayerStatus(AiController *brain) {
    SharedPlayer *player;

    if (((SharedPlayer *)brain->player)->computerControlled == 0) {
#line 108
        return;
    }
    /* A bot decides thirty times a second. Its last command stands in between. */
    if (!Game_TimerStep(&brain->thinkSeconds, Game_StepSeconds(g_frameElapsedTime), THINK_SECONDS)) {
        Player_CommandRepeat(brain->player);
        return;
    }
    if (brain->previous == -1) {
        brain->previous = brain->current;
    }
    Nav_EndStepAside(brain);
    Scaled_UpdateTargetPitch(brain);
    if (brain->behaviour->update != 0) {
#line 115
        brain->behaviour->update(brain->player);
#line 116
    }
    count_waits(brain);
    if (((SharedPlayer *)brain->player)->record->controlMode != 0 &&
        g_gameSettings.counters.enabled != 0) {
        CGameStatus *const fight = &g_gameSettings.counters;
        show_boss_gauges(brain->player);
        if (((SharedPlayer *)brain->player)->record->character == 11) {
            if (Boss_BastilleStunTick(fight)) {
                ContPad_ClearControllerInput((char *)((SharedPlayer *)brain->player)->tuning);
                brain->fireRequested = 0;
                brain->actionFlagFrames = 0;
            }
            if (Boss_BastilleRestore(fight, ((SharedPlayer *)brain->player)->health)) {
                Player_SetPlayerState(((SharedPlayer *)(brain->player)), ((void *)(brain->player)),
                                      2);
            }
        }
    }
    player = ((SharedPlayer *)(brain->player));
#line 170
    /* A human's seat respawns or ends its run by the human's own rules, also when the bot AI drives it. */
    if (((SharedPlayer *)player)->actionState == 18 && !Player_IsHumanSeat(player)) {
        ((SharedPlayer *)player)->lapTimer++;
        Scaled_HandlePlayerTimeout(brain);
    }
    Nav_WatchFight(brain);
    Nav_KeepApart(brain);
    Player_CommandPass(brain->player);
}

extern CNavData g_navigationGraph;
float Graphu64_GetPointDistance(void *, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
f32 Nav_SteerTowardPoint(AiController *, CVector3 *, f32, f32);
void Scaled_SetPitchFromAngle(AiController *, f32);
void Portal_DispatchActorBehavior(AiController *);
NavigationPoint *Portal_GetGraphPoint(CNavData *,s32);
void *Portal_GetStridedTableEntry(CNavData *,s32);
extern NavigationSearchNode *Portal_FindSearchNode(void *, s32);
s32 Portal_FindLinkIndex(CNavData *,s32,s32);
s32 Scaled_AdvanceNodeQueue(AiController *);
extern void *InstHdr_GetEnabledItemValue(SharedPlayer *);
extern f32 Gobjinst_GetActorRadius(LevelActor *);
extern f32 g_jumpLinkStartDistance;
extern f32 g_jumpLinkNegativeAimTolerance;
extern f32 g_jumpLinkPositiveAimTolerance;
extern f32 g_platformLinkStartDistance;
extern f32 g_platformBoardingDistance;
extern f32 g_platformRiderHorizontalTolerance;
extern f32 g_platformExitEndpointDistance;
extern f32 g_routeIntermediateNodeReach;
extern f32 g_routeFinalNodeReach;
/* Sends a bot that walks to a point of a pack arena round the corners of the floor. The way between two points is straight for a
 * bot on it, but a fight, a jump or a turn before the last point leaves him beside it, and then a wall or the frame of a door may
 * stand between him and the point. */
static void navigationKeepToFloor(AiController *controller) {
    const Level *level = Level_InPlay();
    const CVector3 *feet = &((const SharedPlayer *)controller->player)->actor.position0;
    const f32 from[3] = {feet->x, feet->y, feet->z};
    const f32 to[3] = {controller->destination.x, controller->destination.y, controller->destination.z};
    f32 aim[3];

    if (level != 0 && LevelNav_Toward(Level_Nav(level), from, to, aim)) {
        controller->destination = (CVector3){aim[0], aim[1], aim[2]};
    }
}

/* Leads a bot along the link it is on. One that walks keeps to the floor. One that still stands at the top of a drop goes on past the
 * point it drops to: the edge holds his body up to its reach past it, so he would come to stand right over that point and never
 * fall. In the air he goes to the point itself. */
static void navigationTakeLink(AiController *controller) {
    static const f32 leastDrop = 61.44f; /* two steps. A lower ledge is walked down */
    static const f32 further = 100.0f;
    CNavData *graph = &g_navigationGraph;
    const SharedPlayer *player = controller->player;
    const s32 to = controller->queue[0];
    const s32 from = controller->current == to ? controller->previous : controller->current;
    const s32 link = from == -1 ? -1 : Portal_FindLinkIndex(graph, from, to);
    const NavigationPortal *portal = link == -1 ? 0 : Portal_GetStridedTableEntry(graph, link);
    const s32 stands = ((u32)player->actor.motionState & 7U) != 0U;

    if (portal == 0 || !stands) {
        return;
    }
    if (portal->kind == 1) {
        navigationKeepToFloor(controller);
    }
    if (portal->kind == 3 && player->actor.position0.y - controller->destination.y > leastDrop) {
        const NavigationPoint *start = Portal_GetGraphPoint(graph, from);
        const f32 x = controller->destination.x - start->position.x;
        const f32 z = controller->destination.z - start->position.z;
        const f32 length = sqrtf(x * x + z * z);
        if (length > 1.0f) {
            controller->destination.x += x / length * further;
            controller->destination.z += z / length * further;
        }
    }
}

/* Lets a bot wait for a lift. */
static void navigationWaitForLift(AiController *controller, const NavigationSearchNode *node) {
    controller->destination = node->endpoint;
    controller->holdMovement = 1;
}

/* How near a bot comes to the next point before it turns to the one after it. The last point and a tight one it gets to. */
static f32 navigationReachOf(const AiController *controller, const NavigationPoint *point) {
    if (controller->queue[1] == -1 || ((u32)navigation_point_flags(point) & 0x100U) != 0U) {
        return g_routeFinalNodeReach;
    }
    return g_routeIntermediateNodeReach;
}

/* The link that the bot is on: the one it came over once it stands at its next point, else the one that leads there. */
static s32 navigationRouteLink(CNavData *graph, const AiController *controller) {
    const bool arrived = controller->queue[0] == controller->current;
    const s32 from = arrived ? controller->previous : controller->current;
    return Portal_FindLinkIndex(graph, from, controller->queue[0]);
}
/* Asks for the action of the link the bot stands at: a jump or a step on or off a lift. */
static void navigationPressAction(AiController *controller) {
    SharedPlayer *player = controller->player;
    player->actionFlags = (s32)((u32)player->actionFlags | 0x10U);
}

/* The run up to a jump: to the take off point, then turned to the landing point. Returns true while it lasts. */
static bool navigationAimJump(CNavData *graph, AiController *controller, CVector3 *pos,
                              const NavigationPoint *goal) {
    CVector3 delta;

    if (controller->linkTraversalPhase == 0) {
        NavigationPoint *start = Portal_GetGraphPoint(graph, controller->current);
        Graphu64_SubtractVectors(&delta, pos, &start->position);
        if (!(sqrtf(delta.x * delta.x + delta.z * delta.z) < g_jumpLinkStartDistance)) {
            controller->destination = start->position;
            return true;
        }
        controller->linkTraversalPhase = 1;
    }
    if (controller->linkTraversalPhase == 1) {
        controller->destination = goal->position;
        const f32 offset = Nav_SteerTowardPoint(controller, &controller->destination, 2.0f, 0.0f);
        if (offset < 0.0f ? g_jumpLinkNegativeAimTolerance < -offset : g_jumpLinkPositiveAimTolerance < offset) {
            controller->holdMovement = 1;
            return true;
        }
        controller->linkTraversalPhase = 2;
    }
    return false;
}

/* Takes a jump link one step a decision. Returns true when the route waits on it. */
static bool navigationJumpLink(CNavData *graph, AiController *controller, CVector3 *pos, s32 link) {
    const NavigationPoint *goal = Portal_GetGraphPoint(graph, controller->queue[0]);

    controller->jumpLinkActive = 1;
    if (link != controller->previousPortalLink) {
        controller->linkTraversalPhase = 0;
        controller->previousPortalLink = link;
    }
    if (navigationAimJump(graph, controller, pos, goal)) {
        return true;
    }
    switch (controller->linkTraversalPhase) {
    case 2:
    case 3:
    case 4:
        controller->destination = goal->position;
        controller->linkTraversalPhase++;
        return true;
    case 5:
        controller->destination = goal->position;
        navigationPressAction(controller);
        controller->linkTraversalPhase = 6;
        return true;
    case 6:
        if (((u32)((LevelActor *)controller->player)->motionState & 0x3000U) != 0U) {
            controller->linkTraversalPhase = 2;
        }
        controller->destination = goal->position;
        return false;
    default:
        return false;
    }
}

static bool navigationRidesLift(const AiController *controller) {
    const LevelActor *ground = InstHdr_GetEnabledItemValue(((SharedPlayer *)(controller->player)));

    return ground != 0 && ((const ActorMotionResource *)(ground->definition))->kind == 2;
}

static CVector3 *navigationPlatformPosition(CNavData *graph, const AiController *controller) {
    return &((LevelActor *)(Portal_FindSearchNode(graph, controller->current)->platform))->position0;
}

/* The walk to a lift and onto it. Returns true while the route waits on that. */
static bool navigationBoardLift(CNavData *graph, AiController *controller, CVector3 *pos) {
    CVector3 delta;

    if (controller->linkTraversalPhase == 0) {
        NavigationPoint *entry = Portal_GetGraphPoint(graph, controller->current);
        if (!(Graphu64_GetPointDistance(pos, entry) < g_platformLinkStartDistance)) {
            controller->destination = entry->position;
            return true;
        }
        controller->linkTraversalPhase = 1;
    }
    if (controller->linkTraversalPhase == 1) {
        NavigationSearchNode *node = Portal_FindSearchNode(graph, controller->current);
        if (Graphu64_GetPointDistance(&((LevelActor *)(node->platform))->position0, &node->endpoint) < g_platformBoardingDistance) {
            controller->destination = ((LevelActor *)(node->platform))->position0;
            navigationPressAction(controller);
            controller->linkTraversalPhase = 2;
            return true;
        }
        navigationWaitForLift(controller, node);
    }
    if (controller->linkTraversalPhase == 2) {
        const bool riding = navigationRidesLift(controller);
        Graphu64_SubtractVectors(&delta, pos, navigationPlatformPosition(graph, controller));
        if (!riding || !(sqrtf(delta.x * delta.x + delta.z * delta.z) < g_platformRiderHorizontalTolerance)) {
            controller->destination = *navigationPlatformPosition(graph, controller);
            return true;
        }
        controller->linkTraversalPhase = 3;
    }
    return false;
}

/* Takes a lift link: boards, rides and steps off where the platform stops. Returns true when the route waits on it. */
static bool navigationLiftLink(CNavData *graph, AiController *controller, CVector3 *pos) {
    if (navigationBoardLift(graph, controller, pos)) {
        return true;
    }
    if (controller->linkTraversalPhase != 3) {
        return false;
    }
    if (!navigationRidesLift(controller)) {
        controller->linkTraversalPhase = 0;
    }
    const NavigationPoint *point = Portal_GetGraphPoint(graph, controller->queue[0]);
    NavigationSearchNode *node = Portal_FindSearchNode(graph, controller->queue[0]);
    controller->destination = point->position;
    if (Graphu64_GetPointDistance(&((LevelActor *)(node->platform))->position0, &node->endpoint) < g_platformExitEndpointDistance) {
        navigationPressAction(controller);
        return false;
    }
    controller->holdMovement = 1;
    return true;
}

/* Works the link the bot is on. Returns true when the route waits on it. */
static bool navigationCrossLink(CNavData *graph, AiController *controller, CVector3 *pos, s32 link) {
    const NavigationPortal *portal = Portal_GetStridedTableEntry(graph, link);

    switch (portal->kind) {
    case 4:
        controller->kindFourLinkActive = 1;
        break;
    case 8:
        return navigationJumpLink(graph, controller, pos, link);
    case 5:
        return navigationLiftLink(graph, controller, pos);
    default:
        break;
    }
    controller->linkTraversalPhase = 0;
    return false;
}

/* Sets where the bot walks to next on its route, link by link. */
static void navigationFollowRoute(AiController *controller) {
    CNavData *graph = &g_navigationGraph;
    NavigationPoint *point;

    if (controller->mode == -1) {
        controller->routeComplete = 1;
        return;
    }
    controller->routeComplete = 0;
    controller->holdMovement = 0;
    controller->airPitchNode = 0;
    controller->jumpLinkActive = 0;
    controller->kindFourLinkActive = 0;
    if (controller->queue[0] == -1) {
        controller->routeComplete = 1;
        return;
    }
    point = Portal_GetGraphPoint(graph, controller->queue[0]);
    CVector3 *pos = &((SharedPlayer *)(controller->player))->actor.position0;
    const f32 distance = Graphu64_GetPointDistance(pos, point);
    controller->airPitchNode = (navigation_attributes(point) & 0x300000U) != 0;
    const s32 link = navigationRouteLink(graph, controller);
    if (link == -1) {
        controller->linkTraversalPhase = 0;
    } else if (navigationCrossLink(graph, controller, pos, link)) {
        return;
    }
    const f32 reach = navigationReachOf(controller, point);
    if (distance < reach && controller->current == controller->queue[0] && Scaled_AdvanceNodeQueue(controller) == 0) {
        return;
    }
    if (controller->queue[0] != -1) {
        point = Portal_GetGraphPoint(graph, controller->queue[0]);
        if ((u32)navigation_point_flags(point) & 2U) {
            controller->destination = controller->home;
            return;
        }
        controller->destination = point->position;
        navigationTakeLink(controller);
    }
}

/* Steers a bot along its route, or away from the place it stalled at, and watches that it gets on. */
void Nav_SteerAlongRoute(AiController *controller) {
    Nav_RejoinGraph(controller);
    if (Nav_SteerStallEscape(controller) == 0) {
        navigationFollowRoute(controller);
    }
    Nav_WatchRouteProgress(controller);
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
/**
 * Gives where the way a bot walks starts: at its node, or where it stands while it is on none. A bot is on none after its AI was
 * reset, and the graph holds no point for that.
 * @param graph The graph of the level.
 * @param controller The AI of the bot.
 * @return The start of the way.
 */
static CVector3 navigationWayStart(CNavData *graph, const AiController *controller) {
    if (controller->current == -1) {
        return ((const SharedPlayer *)controller->player)->actor.position0;
    }
    return Portal_GetGraphPoint(graph, controller->current)->position;
}

/* The forward inputs and angles one kind of steering uses. */
typedef struct NavigationPace {
    f32 fallDistance;
    f32 negativeFallAngle;
    f32 positiveFallAngle;
    f32 fallForward;
    f32 firstAirForward;
    f32 airForward;
    f32 descendingForward;
    f32 ascendingForward;
} NavigationPace;

/* Sets the inputs of a bot that walks. */
typedef void NavigationWalk(AiController *controller, SharedPlayer *player);

/* The part of a wanted heading that leads back onto the way from its start to the destination. */
static CVector3 navigationCrossTrack(const AiController *controller, const CVector3 *desired) {
    CVector3 tangent = navigationWayStart(&g_navigationGraph, controller);

    tangent.x -= controller->destination.x;
    tangent.z -= controller->destination.z;
    navigationTurnLeft(&tangent);
    const f32 heading = atan2f(tangent.z, tangent.x);
    tangent.x = cosf(heading);
    tangent.z = sinf(heading);
    const f32 projection = desired->x * tangent.x + desired->y * tangent.y + desired->z * tangent.z;
    tangent.x *= projection;
    tangent.z *= projection;
    return tangent;
}

/* In the air a bot bound for a node in the water or on a climb pitches to it. */
static void navigationPitchInAir(AiController *controller, SharedPlayer *player, const CVector3 *delta, f32 forward) {
    const bool airborne = ((u32)player->actor.motionState & 0x3000U) != 0U;

    if (airborne && controller->airPitchNode) {
        Scaled_SetPitchFromAngle(controller, atan2f(delta->y, sqrtf(delta->x * delta->x + delta->z * delta->z)));
        player->liftInput = forward;
    }
}

static void navigationSteerFalling(AiController *controller, SharedPlayer *player, const CVector3 *delta,
                                   const NavigationPace *pace) {
    const f32 angle = Nav_SteerTowardPoint(controller, &controller->destination, 2.0f, 0.0f);

    if (angle < 0.0f ? -angle < pace->negativeFallAngle : angle < pace->positiveFallAngle) {
        player->liftInput = pace->fallForward;
    }
    navigationPitchInAir(controller, player, delta, pace->firstAirForward);
}

static void navigationDrive(AiController *controller, const NavigationPace *pace, NavigationWalk *walk) {
    CVector3 delta;

    if (controller->routeComplete != 0) {
        return;
    }
    SharedPlayer *player = controller->player;
    CVector3 *position = &player->actor.position0;
    const bool falling = ((u32)player->actor.motionState & 0x1000U) != 0U;
    Graphu64_SubtractVectors(&delta, &controller->destination, position);
    if (!falling) {
        walk(controller, player);
    } else if (pace->fallDistance < sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z)) {
        navigationSteerFalling(controller, player, &delta, pace);
    }
    navigationPitchInAir(controller, player, &delta, pace->airForward);
    if (player->actionState == 15) {
        if (position->y > controller->destination.y) {
            player->liftInput = pace->descendingForward;
        } else {
            player->liftInput = pace->ascendingForward;
        }
    }
    if (controller->holdMovement) {
        player->strafe = 0.0f;
        player->liftInput = 0.0f;
    }
}

static void navigationWalkRoute(AiController *controller, SharedPlayer *player) {
    const CVector3 *position = &player->actor.position0;
    CVector3 facing;
    CVector3 desired;

    Nav_SteerTowardPoint(controller, &controller->destination, 2.0f, 0.0f);
    f32 angle = player->actor.yaw + g_playerSteeringHeadingOffset;
    facing.x = sinf(angle);
    facing.y = 0.0f;
    facing.z = cosf(angle);
    angle = atan2f(controller->destination.z - position->z, controller->destination.x - position->x);
    desired.x = cosf(angle);
    desired.y = 0.0f;
    desired.z = sinf(angle);
    player->liftInput = desired.x * facing.x + desired.y * facing.y + desired.z * facing.z;
    const CVector3 back = navigationCrossTrack(controller, &desired);
    navigationTurnRight(&facing);
    player->strafe = back.x * facing.x + back.z * facing.z;
}

void Nav_UpdatePlayerSteering(AiController *controller) {
    const NavigationPace pace = {
        g_playerSteeringFallDistance,       g_playerSteeringNegativeFallAngle,
        g_playerSteeringPositiveFallAngle,  g_playerSteeringFallForward,
        g_playerSteeringFirstAirForward,    g_playerSteeringAirForward,
        g_playerSteeringDescendingPoseForward, g_playerSteeringAscendingPoseForward,
    };

    navigationDrive(controller, &pace, navigationWalkRoute);
}

f32 Nav_SteerTowardPoint(AiController *, CVector3 *, f32, f32);

extern f32 g_targetSteeringFallDistance;
extern f32 g_targetSteeringNegativeFallAngle;
extern f32 g_targetSteeringPositiveFallAngle;
extern f32 g_targetSteeringFallForward;
extern f32 g_targetSteeringFirstAirForward;
extern f32 g_targetSteeringHeadingOffset;
extern f32 g_targetSteeringAirForward;
extern f32 g_targetSteeringDescendingPoseForward;
extern f32 g_targetSteeringAscendingPoseForward;

/* Turns a bot on its way elsewhere to its target, or along a link it is crossing. It shoots at a target it passes, but not
 * from beyond what that target can see. */
static void navigationAimOnTheWay(AiController *controller) {
    static const f32 turnRate = 2.0f;
    LevelActor *target = controller->target;
    const bool crossing = controller->jumpLinkActive != 0 || controller->kindFourLinkActive != 0 ||
                          controller->linkTraversalPhase != 0;
    if (target == 0 || crossing) {
        Nav_SteerTowardPoint(controller, &controller->destination, turnRate, 0.0f);
        return;
    }
    Nav_SteerTowardPoint(controller, &target->position0, turnRate, 0.0f);
    if (Nav_WithinSight(controller->player, controller->target)) {
        Portal_DispatchActorBehavior(controller);
    }
}

/* Walks to the destination whatever way the bot faces: it may look at its target meanwhile. */
static void navigationWalkFacing(AiController *controller, SharedPlayer *player) {
    const CVector3 *position = &player->actor.position0;
    CVector3 facing;
    CVector3 desired;
    CVector3 steer;

    const f32 angle = player->actor.yaw + g_targetSteeringHeadingOffset;
    facing.x = sinf(angle);
    facing.y = 0.0f;
    facing.z = cosf(angle);
    desired.x = controller->destination.x - position->x;
    desired.z = controller->destination.z - position->z;
    desired.y = 0.0f;
    const CVector3 back = navigationCrossTrack(controller, &desired);
    steer.x = desired.x + back.x;
    steer.y = 0.0f;
    steer.z = desired.z + back.z;
    Graphu64_NormalizeVec3(&steer.x);
    player->liftInput = steer.x * facing.x + steer.y * facing.y + steer.z * facing.z;
    navigationTurnRight(&facing);
    player->strafe = steer.x * facing.x + steer.z * facing.z;
}

void Nav_UpdateTargetSteering(AiController *controller) {
    const NavigationPace pace = {
        g_targetSteeringFallDistance,       g_targetSteeringNegativeFallAngle,
        g_targetSteeringPositiveFallAngle,  g_targetSteeringFallForward,
        g_targetSteeringFirstAirForward,    g_targetSteeringAirForward,
        g_targetSteeringDescendingPoseForward, g_targetSteeringAscendingPoseForward,
    };

    navigationAimOnTheWay(controller);
    navigationDrive(controller, &pace, navigationWalkFacing);
}

/* 80208000_3.CPP */
/* Steers a computer player toward a point: measures the heading error to the point through Barrel_GetSignedAngleToPoint plus an offset, wrapped to -pi..pi, and when it exceeds the turn rate in degrees sets the player's steering at 0x69C to full lock beyond 60 degrees or to a half, quarter, eighth or tenth of lock beyond 30, 10 and 4 degrees, in the error's direction; then passes the brain's speed sum (by the player's gear at 0x594) in radians and the turn rate to Scaled_SetPitchFromAngle_Player and returns the heading error. */

extern f32 Barrel_GetSignedAngleToPoint(SharedPlayer *, CVector3);
extern void Scaled_SetPitchFromAngle(AiController *, f32);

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
f32 Nav_SteerTowardPoint(AiController *brain, CVector3 *target, f32 rate, f32 offset) {
    f32 angle;
    f32 direction;
    f32 limit;
    f32 scale;

    angle = Barrel_GetSignedAngleToPoint(((SharedPlayer *)(brain->player)), *target) + offset;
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
            ((SharedPlayer *)brain->player)->stick = direction;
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
            ((SharedPlayer *)brain->player)->stick = direction * scale;
#line 675
        }
    }
    Scaled_SetPitchFromAngle(brain, (((SharedPlayer *)brain->player)->weapon.behavior.fireMode == 2 ? brain->speed[1] + brain->speed[3] : brain->speed[0] + brain->speed[2]) * 0.017453294f);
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



#if defined(__has_include)
#endif
/* end of guest layout checks */
