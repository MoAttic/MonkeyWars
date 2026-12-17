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

/* 802106E0_17.CPP */
void *Portal_GetStridedTableEntry(struct NavigationLinkListView *object, int index);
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
    Player *actor;
    f32 *point;
    f32 distance;
    f32 farthest;
    s32 actor_node;
    register s32 best;
    s32 count;
    s32 i;
    Link *link;
    void *graph = &g_navigationGraph;

#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(GUEST_GET(object->target, struct TrackerAimActorView *)->player, Player *);
#else
#line 42
    actor = object->target->player;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    actor_node = GUEST_GET(actor->controller, struct AiController *)->current;
#else
#line 43
    actor_node = actor->controller->current;
#endif
#line 44
    position = actor->pos;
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

void Nav_InitCombatTargetApproach(void *actor) {
    void *brain;
#if __SIZEOF_POINTER__ > 4
    brain = GUEST_GET((((struct NavigationActorBrainView *) (GUEST_GET(((struct ActorPlayerControllerView *) ((s8 *) actor))->player, s8 *)))->brain), void *);
#else
#line 95
    brain = (((struct NavigationActorBrainView *) ((s8 *) ((struct ActorPlayerControllerView *) ((s8 *) actor))->player))->brain);
#endif
#line 96
    (((struct NavigationBrainView *) ((s8 *) brain))->state) = 0;
    Scaled_ResetBehaviorState(brain);
    (((struct NavigationBrainView *) ((s8 *) brain))->postRouteInitReset) = 0;
}

void Nav_ApproachCombatTargetAlongRoute(CloseAttackActor *actor)
{
    CloseAttackBrain *state;
    CloseAttackActor *peer;
    CloseAttackActor *peer_actor;
    CloseAttackBrain *peer_state;
    s32 value;

#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(GUEST_GET(actor->self, struct Self *)->brain, CloseAttackBrain *);
#else
#line 109
    state = actor->self->brain;
#endif
#line 110
#if __SIZEOF_POINTER__ > 4
    peer = GUEST_GET(state->target, CloseAttackActor *);
#else
#line 110
    peer = state->target;
#endif
#line 111
    if (peer == 0) {
        Nav_RunBehaviorHandler(state);
        return;
    }

#if __SIZEOF_POINTER__ > 4
    peer_actor = GUEST_GET(peer->self, CloseAttackActor *);
#else
#line 116
    peer_actor = peer->self;
#endif
#line 117
#if __SIZEOF_POINTER__ > 4
    peer_state = GUEST_GET(peer_actor->brain, CloseAttackBrain *);
#else
#line 117
    peer_state = peer_actor->brain;
#endif
#line 118
    value = peer_state->route;
    state->destination = value;
    if (value != state->node) {
        state->node = value;
        if (!Route_GetRouteRelation(&g_navigationGraph, state->route, value)) {
            Scaled_SetBehaviourState(state, 1);
            return;
        }
    }

    Nav_RunBehaviorHandler(state);
    Nav_SteerAlongRoute(state);
    Nav_UpdateTargetSteering(state);
    if (Graphu64_GetSquaredDistance(&peer_actor->pos.x,
#if __SIZEOF_POINTER__ > 4
                       &GUEST_GET(state->player, struct Self *)->pos.x) < g_navigationFarthestDistanceAndArrivalLimits[1] ||
#else
#line 132
                       &state->player->pos.x) < g_navigationFarthestDistanceAndArrivalLimits[1] ||
#endif
#line 133
        state->route == state->destination) {
        Scaled_SetBehaviourState(state, state->combat);
    }
}

/** Reset the inner record via Scaled_ResetBehaviorState, then override two of its fields. */
void Nav_InitRetreatMovement(LevelActor *actor) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *level1 = GUEST_GET(actor->controller, Shared_ActorView *);
#else
#line 140
    Shared_ActorView *level1 = actor->controller;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
    CloseAttackBrain *inner = GUEST_GET(level1->owner, CloseAttackBrain *);
#else
#line 141
    CloseAttackBrain *inner = level1->owner;
#endif
#line 142
    inner->state = 0;
    Scaled_ResetBehaviorState(inner);
    inner->reset2FC = 0;
    inner->destination = -1;
}

void Nav_UpdateRetreatMovement(void *actorObject)
{
    CloseAttackBrain *brain;
    CloseAttackActor *actor = actorObject;
    s32 previousDestination;

#if __SIZEOF_POINTER__ > 4
    brain = GUEST_GET(GUEST_GET(actor->self, struct Self *)->brain, CloseAttackBrain *);
#else
#line 154
    brain = actor->self->brain;
#endif
#line 155
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(brain->target)== 0) {
#else
#line 155
    if (brain->target == 0) {
#endif
#line 156
        Nav_RunBehaviorHandler(brain);
        return;
    }

    previousDestination = brain->destination;
    if (previousDestination == -1) {
        Nav_SelectFarthestReachableNeighbor((AiController *)brain);
        if (brain->destination == previousDestination ||
            brain->destination == brain->route) {
            Scaled_SetBehaviourState(brain, 4);
            return;
        }
    }

    if (g_navigationRetreatDistanceLimit < Graphu64_GetSquaredDistance(
#if __SIZEOF_POINTER__ > 4
            &GUEST_GET(GUEST_GET(brain->target, struct Self *)->self, struct Self *)->pos.x,
#else
#line 171
            &brain->target->self->pos.x,
#endif
#line 172
#if __SIZEOF_POINTER__ > 4
            &GUEST_GET(brain->player, struct Self *)->pos.x)) {
#else
#line 172
            &brain->player->pos.x)) {
#endif
#line 173
        Scaled_SetBehaviourState(brain, brain->combat);
        return;
    }

    Nav_RunBehaviorHandler(brain);
    Nav_SteerAlongRoute(brain);
    Nav_UpdateTargetSteering(brain);
    if (brain->route == brain->destination) {
        brain->destination = -1;
    }
}

/** Reset the inner record's flag fields, then clear its state via Scaled_ResetBehaviorState. */
void Nav_InitNearbyUnrestrictedGoal(LevelActor *actor) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *level1 = GUEST_GET(actor->controller, Shared_ActorView *);
#else
#line 187
    Shared_ActorView *level1 = actor->controller;
#endif
#line 188
#if __SIZEOF_POINTER__ > 4
    CloseAttackBrain *inner = GUEST_GET(level1->owner, CloseAttackBrain *);
#else
#line 188
    CloseAttackBrain *inner = level1->owner;
#endif
#line 189
    inner->state = 0;
    inner->destination = -1;
    Scaled_ResetBehaviorState(inner);
    inner->reset2FC = 0;
}

void Nav_SeekNearbyUnrestrictedGoal(Shared_Actor *actor)
{
    AiController *state;
    CNavData *table;
    NavigationPoint *entry;
    f32 threshold;
    s32 index;
    s32 value;
    u32 flags;

#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET((GUEST_GET(actor->entity, Player *))->controller, AiController *);
#else
#line 205
    state = ((Player *)actor->entity)->controller;
#endif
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
#if __SIZEOF_POINTER__ > 4
                if (Graphu64_GetSquaredDistance(&GUEST_GET(state->player, struct Self *)->pos.x, entry) < threshold &&
#else
#line 215
                if (Graphu64_GetSquaredDistance(&state->player->pos.x, entry) < threshold &&
#endif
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
#if __SIZEOF_POINTER__ > 4
    flags = (GUEST_GET(state->player, Player *)->movementFlags & 0x3000) != 0;
#else
#line 231
    flags = (state->player->movementFlags & 0x3000) != 0;
#endif
#line 232
    if (state->current == state->mode &&
        !flags) {
        Nav_SelectPlayerState(state);
    }
}

void Nav_InitUnclaimedMarkerSearch(void *actor) {
    void *brain;
#if __SIZEOF_POINTER__ > 4
    brain = GUEST_GET((((struct NavigationActorBrainView *) (GUEST_GET(((struct ActorPlayerControllerView *) ((s8 *) actor))->player, s8 *)))->brain), void *);
#else
#line 240
    brain = (((struct NavigationActorBrainView *) ((s8 *) ((struct ActorPlayerControllerView *) ((s8 *) actor))->player))->brain);
#endif
#line 241
    (((struct NavigationBrainView *) ((s8 *) brain))->state) = 0;
    Scaled_ResetBehaviorState(brain);
    (((struct NavigationBrainView *) ((s8 *) brain))->postRouteInitReset) = 0;
}

void Nav_SeekUnclaimedMarker(void *actorStorage) {
    s32 *rec;
    void *v0;

    ActorPlayerControllerView *object = actorStorage;
#if __SIZEOF_POINTER__ > 4
    NavigationActorWordBrainView *actor = GUEST_GET(object->player, NavigationActorWordBrainView *);
#else
#line 251
    NavigationActorWordBrainView *actor = object->player;
#endif
#line 252

#if __SIZEOF_POINTER__ > 4
    rec = GUEST_GET(actor->brainWords, s32 *);
#else
#line 253
    rec = actor->brainWords;
#endif
#line 254
    v0 = Playerai_FindPlayerWithMarker((char *)&g_playerViewRenderContext);
#if __SIZEOF_POINTER__ > 4
    if (v0 == GUEST_PTR(*rec, void *)) {
#else
#line 255
    if (v0 == (void *) *rec) {
#endif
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
