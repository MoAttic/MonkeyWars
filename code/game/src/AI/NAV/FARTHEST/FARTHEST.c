#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/SELF.H"
#include "TYPES.H"
#include "AI/SHARED_PICKUPGOALNODE.H"
#include "AI/ROUTE_RELATION_GRID.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "AI/NAV/FARTHEST.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"

/* 802106E0_17.CPP */
void *Portal_GetStridedTableEntry(CNavData *object, int index);
extern void *Portal_GetGraphPoint(void *, s32);
extern f32 Graphu64_GetSquaredDistance(f32 *, f32 *);

/* Choose the farthest reachable neighbor linked by kinds 1, 2 or 7
 * from the actor that this state is following. */
void Nav_SelectFarthestReachableNeighbor(AiController *object)
{
    s32 neighbors[64];
    s32 links[64];
    s32 *linkCursor;
    CVector3 position;
    SharedPlayer *actor;
    f32 *point;
    f32 distance;
    f32 farthest;
    s32 actor_node;
    register s32 best;
    s32 count;
    s32 i;
    Link *link;
    void *graph = &g_navigationGraph;

    actor = ((LevelActor *)object->target)->behavior.animation;
#line 43
    actor_node = ((AiController *)((SharedPlayer *)actor)->aiController)->current;
#line 44
    position = actor->actor.position0;
    for (i = 0; i < 64; i++) {
        neighbors[i] = -1;
        links[i] = -1;
    }
    linkCursor = links;
    farthest = g_navigationFarthestDistanceAndArrivalLimits[0];
    count = Portal_CollectIncidentLinks(graph, object->current, neighbors, linkCursor);
    best = -1;
    for (i = 0; i < count; i++) {
        link = Portal_GetStridedTableEntry(graph, links[i]);
        if ((link->type >= 1 && link->type <= 2) || link->type == 7) {
            point = Portal_GetGraphPoint(graph, neighbors[i]);
            if (Route_GetRouteRelation(graph, actor_node, neighbors[i])) {
                distance = Graphu64_GetSquaredDistance(&position.x, point);
                if (farthest < distance) {
                    farthest = distance;
                    best = i;
                }
            }
        }
    }
    object->mode = best;
}

/* 802106E0_20.CPP */
extern s32 Scaled_SetBehaviourState(void *, s32);
extern void Nav_UpdateTargetSteering(void *);

extern void Nav_RunBehaviorHandler(void *);

extern void Nav_SteerAlongRoute(void *);

extern f32 g_navigationRetreatDistanceLimit;

extern f32 g_navigationNearbyGoalDistanceLimit;



extern void Nav_AddGoalNode(void *, s32);



extern void Nav_UpdatePlayerSteering(void *controller);

extern void Nav_SelectPlayerState(void *controller);

extern f32 Scaled_DistanceToNode(s32 *, s32);

void Nav_InitCombatTargetApproach(struct SharedPlayer *actor) {
    void *brain;
    brain = ((SharedPlayer *)actor)->aiController;
#line 96
    ((AiController *)brain)->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    ((AiController *)brain)->behaviorResetFlag = 0;
}

void Nav_ApproachCombatTargetAlongRoute(SharedPlayer *actor)
{
    AiController *state;
    SharedPlayer *peer;
    SharedPlayer *peer_actor;
    AiController *peer_state;
    s32 value;

    state = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
#line 110
    peer = ((SharedPlayer *)(state->target));
#line 111
    if (peer == 0) {
        Nav_RunBehaviorHandler(state);
        return;
    }

    peer_actor = ((SharedPlayer *)(peer->actor.behavior.animation));
#line 117
    peer_state = ((AiController *)(peer_actor->aiController));
#line 118
    value = peer_state->current;
    state->mode = value;
    if (value != state->fallback) {
        state->fallback = value;
        if (!Route_GetRouteRelation(&g_navigationGraph, state->current, value)) {
            Scaled_SetBehaviourState(state, 1);
            return;
        }
    }

    Nav_RunBehaviorHandler(state);
    Nav_SteerAlongRoute(state);
    Nav_UpdateTargetSteering(state);
    if (Graphu64_GetSquaredDistance(&peer_actor->actor.position0.x,
                       &((SharedPlayer *)(state->player))->actor.position0.x) < g_navigationFarthestDistanceAndArrivalLimits[1] ||
#line 133
        state->current == state->mode) {
        Scaled_SetBehaviourState(state, state->combat);
    }
}

/** Reset the inner record via Scaled_ResetBehaviorState, then override two of its fields. */
void Nav_InitRetreatMovement(struct SharedPlayer *sharedPlayer) {
    LevelActor *actor = (LevelActor *)sharedPlayer;
    SharedPlayer *level1 = ((SharedPlayer *)actor);
#line 141
    AiController *inner = level1->aiController;
#line 142
    inner->handlerIndex = 0;
    Scaled_ResetBehaviorState(inner);
    inner->behaviorResetFlag = 0;
    inner->mode = -1;
}

void Nav_UpdateRetreatMovement(struct SharedPlayer *actorObject)
{
    AiController *brain;
    SharedPlayer *actor = actorObject;
    s32 previousDestination;

    brain = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
#line 155
    if (((uintptr_t)(brain->target))== 0) {
#line 156
        Nav_RunBehaviorHandler(brain);
        return;
    }

    previousDestination = brain->mode;
    if (previousDestination == -1) {
        Nav_SelectFarthestReachableNeighbor(brain);
        if (brain->mode == previousDestination ||
            brain->mode == brain->current) {
            Scaled_SetBehaviourState(brain, 4);
            return;
        }
    }

    if (g_navigationRetreatDistanceLimit < Graphu64_GetSquaredDistance(
            &((SharedPlayer *)(((SharedPlayer *)(brain->target))->actor.behavior.animation))->actor.position0.x,
#line 172
            &((SharedPlayer *)(brain->player))->actor.position0.x)) {
#line 173
        Scaled_SetBehaviourState(brain, brain->combat);
        return;
    }

    Nav_RunBehaviorHandler(brain);
    Nav_SteerAlongRoute(brain);
    Nav_UpdateTargetSteering(brain);
    if (brain->current == brain->mode) {
        brain->mode = -1;
    }
}

/** Reset the inner record's flag fields, then clear its state via Scaled_ResetBehaviorState. */
void Nav_InitNearbyUnrestrictedGoal(struct SharedPlayer *sharedPlayer) {
    LevelActor *actor = (LevelActor *)sharedPlayer;
    SharedPlayer *level1 = ((SharedPlayer *)actor);
#line 188
    AiController *inner = level1->aiController;
#line 189
    inner->handlerIndex = 0;
    inner->mode = -1;
    Scaled_ResetBehaviorState(inner);
    inner->behaviorResetFlag = 0;
}

void Nav_SeekNearbyUnrestrictedGoal(struct SharedPlayer *sharedPlayer)
{
    LevelActor *actor = (LevelActor *)sharedPlayer;
    AiController *state;
    CNavData *table;
    NavigationPoint *entry;
    f32 threshold;
    s32 index;
    s32 value;
    u32 flags;

    state = ((SharedPlayer *)actor)->aiController;
#line 206
    table = &g_navigationGraph;
    if (state->mode == -1) {
        Portal_ResetSearchState(table);
        Route_ClearGoalList(table);
        threshold = g_navigationNearbyGoalDistanceLimit;
        index = 0;
        if (table->m_nNavNodes > 0) {
            do {
                entry = Portal_GetGraphPoint(table, index);
                if (Graphu64_GetSquaredDistance(&((SharedPlayer *)(state->player))->actor.position0.x, entry) < threshold &&
#line 216
                    !(navigation_attributes(entry) & 0x04300000)) {
                    Nav_AddGoalNode(table, index);
                }
                index++;
            } while (index < table->m_nNavNodes);
        }
        Route_SearchPathByKey(table, state->current);
        Route_ReconstructSearchPath(table, &state->queue, 4);
        value = table->result;
        state->mode = value;
        state->routeGoal = value;
    }
    Nav_RunBehaviorHandler(state);
    Nav_SteerAlongRoute(state);
    Nav_UpdatePlayerSteering(state);
    flags = (((SharedPlayer *)(state->player))->actor.motionState & 0x3000) != 0;
#line 232
    if (state->current == state->mode &&
        !flags) {
        Nav_SelectPlayerState(state);
    }
}

void Nav_InitUnclaimedMarkerSearch(struct SharedPlayer *actor) {
    void *brain;
    brain = ((SharedPlayer *)actor)->aiController;
#line 241
    ((AiController *)brain)->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    ((AiController *)brain)->behaviorResetFlag = 0;
}

void Nav_SeekUnclaimedMarker(struct SharedPlayer *actorStorage) {
    void **rec;
    void *v0;

    LevelActor *object = actorStorage;
    SharedPlayer *actor = ((SharedPlayer *)(object->behavior.animation));
#line 252

    rec = ((void **)(actor->aiController));
#line 254
    v0 = Playerai_FindPlayerWithMarker((char *)&g_gameSession.menu[0]);
    if (v0 == *rec) {
#line 256
        Scaled_SetBehaviourState(rec, 10);
        return;
    }
    if (v0 != 0) {
        Scaled_SetBehaviourState(rec, 2);
        return;
    }
    Nav_RunBehaviorHandler(rec);
    Scaled_DistanceToNode(rec, rec[3]);
    Nav_SteerAlongRoute(rec);
    Nav_UpdateTargetSteering(rec);
}

/* 800C6E84_18.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Nav_SelectFarthestReachableNeighborConstantWords_de_eu_eu_x_us[4] = {
    -1.0f, 212336.62f, 849346.5f, 1048576.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/Nav_SelectFarthestReachableNeighborConstantWords_us_rev1.c */
const float g_Nav_SelectFarthestReachableNeighborConstantWords_us_rev1[1] = {
    -1.0f,
};

/* ROM-grounded data: src/Nav_ApproachCombatTargetAlongRouteConstantWords.c */
const float g_Nav_ApproachCombatTargetAlongRouteConstantWords[1] = {
    212336.62f,
};

/* ROM-grounded data: src/Nav_UpdateRetreatMovementConstantWords.c */
const float g_Nav_UpdateRetreatMovementConstantWords[1] = {
    849346.5f,
};

/* ROM-grounded data: src/Nav_SeekNearbyUnrestrictedGoalConstantWords.c */
const float g_Nav_SeekNearbyUnrestrictedGoalConstantWords[1] = {
    1048576.0f,
};
#endif
