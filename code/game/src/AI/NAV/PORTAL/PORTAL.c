#include <math.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "include_asm.h"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AI/NAV/PORTAL_LINKNAVIGATIONOBJECTS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "AI/NAV/PORTAL/PORTAL.H"

/* 800C6E58.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Portal_SearchRelatedGoalPathConstantWords_de_eu_eu_x_us[2] = {
    -1.0f, -1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_Portal_SearchRelatedGoalPathConstantWords_us_rev1_Portal.c */
const float g_Portal_SearchRelatedGoalPathConstantWords_us_rev1[2] = {
    -1.0f, -1.0f,
};
#endif

/* 800C6E60.CPP */
/* ROM-grounded data: src/g_Portal_FindPortalRouteConstantWords_Portal.c */
const float g_Portal_FindPortalRouteConstantWords[1] = {
    1000000000.0f,
};

/* 800C6E64.CPP */
/* ROM-grounded data: src/g_Portal_SearchPortalRouteConstantWords_Portal.c */
const float g_Portal_SearchPortalRouteConstantWords[1] = {
    1e+07f,
};

/* 800C6E68.CPP */
#if !(defined(VERSION_US_REV1))
const float g_Portal_EstimateGoalDistanceConstantWords_de_eu_eu_x_us[2] = {
    -1.0f, -1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_Portal_EstimateGoalDistanceConstantWords_us_rev1_Portal.c */
const float g_Portal_EstimateGoalDistanceConstantWords_us_rev1[2] = {
    -1.0f, -1.0f,
};
#endif

/* 800C6E70.CPP */
/* ROM-grounded data: src/g_Portal_SearchPathConstantWords_Portal.c */
const float g_Portal_SearchPathConstantWords[3] = {
    -1.0f, -1.0f, 5.12e+04f,
};

/* 800C6E7C.CPP */
/* ROM-grounded data: src/g_Portal_InitSearchNodeConstantWords_Portal.c */
const float g_Portal_InitSearchNodeConstantWords[2] = {
    -1.0f, 15.0f,
};

/* 800C6E84_6.CPP */
/* ROM-grounded data: src/g_Portal_IsNodeMovementBlockedConstantWords_Portal.c */
const float g_Portal_IsNodeMovementBlockedConstantWords[1] = {
    61.44f,
};

/* 80208000_6.CPP */
/** Returns the difference between the constant after g_actionSettingsRandomRange and Scaled_GetDifficultyEngagementAdjustment's result, scaled by g_portalEngagementScale. */

extern f32 Scaled_GetDifficultyEngagementAdjustment(AiController *controller);

extern f32 g_portalEngagementBase;

/* Find the nearest world object matching each active target ID, clearing its active flag when no object is close enough. */

f32 Graphu64_GetPointDistance(void *firstPoint, void *secondPoint);

s32 Scene_GetModelIdAtIndex(void *world, int modelIndex);

/* Preserve the owning controller passed in a0 by the original MIPS. */
f32 Portal_GetEngagementDistance(AiController *controller) {
    return (g_portalEngagementBase - Scaled_GetDifficultyEngagementAdjustment(controller)) * g_portalEngagementScale;
}

void Portal_LinkNavigationObjects(CNavData *graph) {
    LevelActor *actors = g_world.actors;
    for (NavigationSearchNode *node = graph->nodes; node; node = node->next) {
        NavigationPoint *point = navigationRecord(graph->points, node->key);
        u32 id = navigation_point_object_id(point);
        if (((u32)navigation_point_flags(point) & 1U) == 0U || id == 1619) continue;

        LevelActor *nearest = 0;
        f32 best = g_navigationObjectLinkDistanceLimits[1];
        for (s32 i = 0; i < g_world.actorCount; ++i) {
            LevelActor *actor = &actors[i];
            u32 candidate = actor->type;
            if (id != 1614) {
                if (candidate != 1603 && candidate != 1604) continue;
                struct ActorModelIndexView *model = actor->definition;
                candidate = (u32)Scene_GetModelIdAtIndex(&g_world, model->modelIndex);
            }
            if (candidate != id) continue;
            f32 distance = Graphu64_GetPointDistance(&point->position, &actor->position0);
            if (distance < best || best == g_navigationObjectLinkDistanceLimits[0]) {
                best = distance;
                nearest = actor;
            }
        }
        node->object = best < g_navigationObjectLinkDistanceLimits[2] ? nearest : 0;
        if (!node->object) navigation_point_clear_flags(point, 1);
    }
}

extern PlatformRoute *Scene_GetPlatformRoute(void *, s32);
extern CVector3 *Scene_GetPlatformRoutePoint(void *, s32, s32);
/* The nearest platform point found so far for a search node. A distance of -1 means none yet. */
typedef struct PlatformChoice {
    LevelActor *platform;
    f32 distance;
    CVector3 position;
} PlatformChoice;

static void Portal_OfferEndpoint(PlatformChoice *choice, NavigationPoint *point, LevelActor *platform,
                                 CVector3 *position) {
    const f32 distance = Graphu64_GetPointDistance(point, position);

    if (distance < choice->distance || choice->distance == -1.0f) {
        choice->platform = platform;
        choice->distance = distance;
        choice->position = *position;
    }
}

/* A route platform offers each of its route points, any other its base and its top. */
static void Portal_OfferPlatform(PlatformChoice *choice, NavigationPoint *point, LevelActor *platform) {
    const Dest *motion = (const Dest *)&platform->behavior;
    const ActorMotionDefinition *definition = &((ActorMotionResource *)(platform->definition))->motion;

    if (motion->state == 4) {
        const PlatformRoute *route = Scene_GetPlatformRoute(&g_world, motion->routeCursor.clip);
        for (s32 i = 0; route != 0 && i < route->count; i++) {
            Portal_OfferEndpoint(choice, point, platform,
                                 Scene_GetPlatformRoutePoint(&g_world, motion->routeCursor.clip, i));
        }
        return;
    }
    CVector3 start = motion->positionA0;
    CVector3 end = motion->positionA0;
    end.y += definition->height;
    if (definition->radial != 0) {
        end.x += definition->radius * sinf(definition->heading);
        end.z += definition->radius * cosf(definition->heading);
    }
    Portal_OfferEndpoint(choice, point, platform, &start);
    Portal_OfferEndpoint(choice, point, platform, &end);
}

static s32 Portal_GatherPlatforms(LevelActor *platforms[static 30]) {
    s32 count = 0;

    for (s32 n = 0; n < g_world.actorCount && count < 30; n++) {
        LevelActor *candidate = &((struct LevelActor *)(g_world.actors))[n];
        if (candidate->type == 1602) {
            platforms[count++] = candidate;
        }
    }
    return count;
}

/* Give every platform-flagged (0x200) search node the nearest moving platform (object 0x642) and the
 * nearest point on it (the top is the base + height, pushed out by radius along heading when radial). A node with
 * no platform loses its 0x200 flag. */
void Portal_AssignPlatformEndpoints(CNavData *graph) {
    LevelActor *platforms[30] = {0};
    const s32 count = Portal_GatherPlatforms(platforms);

    for (NavigationSearchNode *node = ((NavigationSearchNode *)(graph->nodes)); node != 0;
         node = ((NavigationSearchNode *)(node->next))) {
        NavigationPoint *point = navigationRecord(((NavigationBuffer *)(graph->points)), node->key);
        if (((u32)navigation_point_flags(point) & 0x200U) == 0U) {
            continue;
        }
        PlatformChoice choice = {.platform = 0, .distance = -1.0f};
        for (s32 i = 0; i < count; i++) {
            Portal_OfferPlatform(&choice, point, platforms[i]);
        }
        if (choice.platform != 0) {
            ((node->platform) = (choice.platform));
            node->endpoint = choice.position;
        } else {
            ((node->platform) = (void *)(0));
            navigation_point_clear_flags(point, 0x200);
        }
    }
}

typedef struct NavigationCollisionQuery { s32 flags, word4, word8, wordC, word10, word14, word18; } NavigationCollisionQuery;
s32 InstHdr_GetActorMotionState(SharedPlayer *);
s32 Insthdr_GetModelCollisionFlag1(SharedPlayer *);
s32 Insthdr_IsInactiveOrCollisionOption4(SharedPlayer *);
s32 Insthdr_GetModelCollisionFlag8(SharedPlayer *);
s32 Unicol_MoveActorWithCollision(SharedPlayer *, CVector3, NavigationCollisionQuery *, f32);
void Graphu64_SubtractVectors(CVector3 *, void *, CVector3 *);

/* Collisions the actor would meet moving to a point (61.44 above it), without committing the move: the actor's 0x50-byte header is saved and
 * restored around the trial move. */
static __inline__ s32 navigationBlocked(SharedPlayer *actor, CNavData *graph, s32 index, f32 frameStep) {
    CVector3 position;
    NavigationCollisionQuery query;
    u8 saved[80];
    s32 mode, result;
    position = ((NavigationPoint *)navigationRecord(((NavigationBuffer *)(graph->points)), index))->position;
#line 287
    position.y += 61.44f;
    if (actor->actor.kind == 1 && ((u32)actor->actor.flags & 0x300000U) != 0U) {
        query = *(NavigationCollisionQuery *)&g_portalAlternateCollisionQuery;
    } else {
        mode = Insthdr_GetModelCollisionFlag1(actor);
        if (Insthdr_IsInactiveOrCollisionOption4(actor) == 0) {
            if (mode != 0) query = *(NavigationCollisionQuery *)&g_portalModeCollisionQuery;
            else query = *(NavigationCollisionQuery *)&g_portalAlternateCollisionQuery;
        } else if (Insthdr_GetModelCollisionFlag8(actor) == 0) query = *(NavigationCollisionQuery *)&g_portalNoModelFlagCollisionQuery;
        else query = *(NavigationCollisionQuery *)&g_portalDefaultCollisionQuery;
    }
    query.flags = 0x4000;
    __builtin_memcpy(saved, actor, sizeof(saved));
    result = Unicol_MoveActorWithCollision(actor, position, &query, frameStep);
    __builtin_memcpy(actor, saved, sizeof(saved));
    return result;
}
/* Collects the points one portal away from a point, with the portal joining each; returns how many. */
static __inline__ s32 navigationNeighbours(CNavData *graph, s32 current, s32 *targets, s32 *portals) {
    NavigationPortal *portal;
    s32 count = 0;
    s32 i;
    for (i = 0; i < graph->m_nNavLinks; i++) {
        portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), i);
#line 311
        if (portal->first == current && count < 64) {
            targets[count] = portal->second;
            portals[count] = i;
            count++;
        }
        if (portal->second == current && count < 64) {
            targets[count] = portal->first;
            portals[count] = i;
            count++;
        }
    }
    return count;
}
/* The nearest neighbour found so far and what the actor's movement allows. */
typedef struct NeighbourSearch {
    s32 best;
    f32 distance;
    f32 height;
    bool found;
    bool climbing;
    bool swimming;
} NeighbourSearch;

/* The squared distance of an offset, over the ground alone unless the height counts. */
static f32 Portal_OffsetSquared(const CVector3 *delta, bool full) {
    if (full) {
        return delta->x * delta->x + delta->y * delta->y + delta->z * delta->z;
    }
    return delta->x * delta->x + delta->z * delta->z;
}

/* Special portals and drop points are taken first while within the starting height. */
static bool Portal_IsPreferred(const NavigationPortal *portal, const NavigationPoint *point, bool swimming) {
    switch (portal->kind) {
    case 3:
    case 5:
    case 10:
        return true;
    default:
        return !swimming && ((u32)navigation_point_flags(point) & 0x20U) != 0U;
    }
}

static void Portal_WeighNeighbour(NeighbourSearch *search, CNavData *graph, SharedPlayer *actor, s32 target,
                                  s32 portalId, f32 frameStep) {
    NavigationPoint *point = navigationRecord(((NavigationBuffer *)(graph->points)), target);
    const NavigationPortal *portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), portalId);
    const bool full = search->climbing || search->swimming;
    CVector3 delta;

    if ((navigation_attributes(point) & 0x300000U) != 0U && !full) {
        return;
    }
    Graphu64_SubtractVectors(&delta, &point->position, &actor->actor.position0);
    const f32 distance = Portal_OffsetSquared(&delta, full);
    if (Portal_IsPreferred(portal, point, search->swimming)) {
        if (!(fabsf(delta.y) < search->height)) {
            return;
        }
        if (!search->found) {
            search->distance = -1.0f;
            search->found = true;
        }
        if (!(distance < search->distance || search->distance == -1.0f)) {
            return;
        }
    } else if (!(distance < search->distance)) {
        return;
    }
    if (!navigationBlocked(actor, graph, target, frameStep)) {
        search->distance = distance;
        search->best = target;
    }
}

/* A busy, hanging or climbing bot keeps to its queued point. Returns true when that settles this update. */
static bool Portal_FollowQueuedPoint(CNavData *graph, SharedPlayer *actor, const NeighbourSearch *search) {
    struct AiController *controller = actor->aiController;
    CVector3 delta;

    if (actor->computerControlled == 0 || controller->queue[0] == -1) {
        return false;
    }
    const s32 busy = InstHdr_GetActorMotionState(actor);
    const bool hanging = actor->actionState == 15;
    const bool release = busy && !actor->onGround;
    if (!busy && !hanging && !search->climbing) {
        return false;
    }
    if (release) {
        controller->queue[0] = -1;
        return false;
    }
    const s32 target = controller->queue[0];
    NavigationPoint *point = navigationRecord(((NavigationBuffer *)(graph->points)), target);
    Graphu64_SubtractVectors(&delta, &point->position, &actor->actor.position0);
    const bool full = search->climbing || search->swimming || ((u32)navigation_point_flags(point) & 0x200U) != 0U;
    /* within five steps (5 x 61.44) up or down */
    if (Portal_OffsetSquared(&delta, full) < search->distance && fabsf(delta.y) < 5 * 61.44f) {
        controller->previous = controller->current;
        controller->current = target;
    }
    return true;
}

/* Picks the controller's next point: follows a queued point when the actor may take it, otherwise the nearest reachable neighbour
 * (special portals and drops first while within the starting height). */
void Portal_UpdateActorCurrentNode(CNavData *graph, SharedPlayer *actor, f32 frameStep) {
    s32 targets[64];
    s32 portalIds[64];
    CVector3 delta;
    struct AiController *controller = actor->aiController;
    NeighbourSearch search = {
        .climbing = ((u32)actor->actor.motionState & 0x2000U) != 0U,
        .swimming = ((u32)actor->actor.motionState & 0x1000U) != 0U,
    };

    for (s32 i = 0; i < 64; i++) {
        targets[i] = -1;
        portalIds[i] = -1;
    }
    /* A bot that has no node yet has no links to walk from. */
    if (controller->current < 0) {
        return;
    }
    Graphu64_SubtractVectors(&delta, navigationRecord(((NavigationBuffer *)(graph->points)), controller->current),
                             &actor->actor.position0);
    search.distance = Portal_OffsetSquared(&delta, search.climbing || search.swimming);
    search.height = fabsf(delta.y);
    search.best = controller->current;
    if (Portal_FollowQueuedPoint(graph, actor, &search)) {
        return;
    }
    const s32 count = navigationNeighbours(graph, controller->current, targets, portalIds);
    for (s32 i = 0; i < count; i++) {
        Portal_WeighNeighbour(&search, graph, actor, targets[i], portalIds[i], frameStep);
    }
    if (controller->current != search.best) {
        controller->previous = controller->current;
    }
    controller->current = search.best;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
