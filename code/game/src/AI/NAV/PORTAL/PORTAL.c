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
/* Give every platform-flagged (0x200) search node the nearest moving platform (object 0x642) and the
 * nearest point on it: a route platform (mode 4) offers each of its route points, any other platform
 * its base and its top (base + height, pushed out by radius along heading when radial). A node with
 * no platform loses its 0x200 flag. */
void Portal_AssignPlatformEndpoints(CNavData *graph) {
    LevelActor *platforms[30];
    CVector3 chosenPosition, start, end;
    NavigationSearchNode *node;
    NavigationPoint *point;
    LevelActor **slot;
    LevelActor *candidate, *actor, *chosen;
    Dest *motion;
    ActorMotionDefinition *definition;
    PlatformRoute *route;
    CVector3 *position;
    f32 distance, best;
    s32 count, i, j, k, n;

    for (k = 29; k >= 0; k--) {
        platforms[k] = 0;
    }
    count = 0;
    for (n = 0; n < g_world.actorCount && count < 30; n++) {
        candidate = &((struct LevelActor *)(g_world.actors))[n];
        if (candidate->type == 1602) {
            slot = &platforms[count];
            *slot = candidate;
            count++;
        }
    }
    for (node = ((NavigationSearchNode *)(graph->nodes)); node != 0; node = ((NavigationSearchNode *)(node->next))) {
#line 216
        point = navigationRecord(((NavigationBuffer *)(graph->points)), node->key);
#line 217
        if (((u32)navigation_point_flags(point) & 0x200U) != 0U) {
            chosen = 0;
            best = -1.0f;
            for (i = 0; i < count; i++) {
                actor = platforms[i];
                motion = (Dest *)&actor->behavior;
                definition = &((ActorMotionResource *)(actor->definition))->motion;
#line 224
                if (motion->state == 4) {
                    route = Scene_GetPlatformRoute(&g_world, motion->routeCursor.clip);
                    if (route != 0) {
                        for (j = 0; j < route->count; j++) {
                            position = Scene_GetPlatformRoutePoint(&g_world, motion->routeCursor.clip, j);
                            distance = Graphu64_GetPointDistance(point, position);
                            if (distance < best || best == -1.0f) {
                                chosen = platforms[i];
                                best = distance;
                                chosenPosition = *position;
                            }
                        }
                    }
                } else {
                    start = motion->positionA0;
                    end = motion->positionA0;
                    end.y += definition->height;
                    if (definition->radial != 0) {
                        end.x += definition->radius * sinf(definition->heading);
                        end.z += definition->radius * cosf(definition->heading);
                    }
                    distance = Graphu64_GetPointDistance(point, &start);
                    if (distance < best || best == -1.0f) {
                        chosen = platforms[i];
                        best = distance;
                        chosenPosition = start;
                    }
                    distance = Graphu64_GetPointDistance(point, &end);
                    if (distance < best || best == -1.0f) {
                        chosen = platforms[i];
                        best = distance;
                        chosenPosition = end;
                    }
                }
            }
            if (chosen != 0) {
                ((node->platform) = (chosen));
#line 261
                node->endpoint = chosenPosition;
            } else {
                ((node->platform) = (void *)(0));
#line 264
                navigation_point_clear_flags(point, 0x200);
            }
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
/* Picks the controller's next point: follows a queued point when the actor may take it, otherwise the nearest reachable neighbour
 * (special portals and drops first while within the starting height). */
void Portal_UpdateActorCurrentNode(CNavData *graph, SharedPlayer *actor, f32 frameStep) {
    s32 targets[64];
    s32 portalIds[64];
    CVector3 delta;
    NavigationPoint *point;
    NavigationPortal *portal;
    s32 climbing, swimming;
    s32 best, target;
    s32 count, found;
    s32 busy, hanging, release;
    s32 i;
    f32 dist, bestDist, height, dy;

    for (i = 0; i < 64; i++) {
        targets[i] = -1;
        portalIds[i] = -1;
    }
    found = 0;
    climbing = (s32)((u32)actor->actor.motionState & 0x2000U);
    swimming = (s32)((u32)actor->actor.motionState & 0x1000U);
    /* A bot that has no node yet has no links to walk from. */
    if (((struct AiController *)(((SharedPlayer *)actor)->aiController))->current < 0) {
        return;
    }
    Graphu64_SubtractVectors(&delta, navigationRecord(((NavigationBuffer *)(graph->points)), ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current), &actor->actor.position0);
#line 347
    if (climbing || swimming) {
        dist = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    } else {
        dist = delta.x * delta.x + delta.z * delta.z;
    }
    height = delta.y;
    bestDist = dist;
    if (height < 0.0f) {
        height = -height;
    }
    best = ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current;
#line 358
    if (((SharedPlayer *)actor)->computerControlled != 0 && ((struct AiController *)(((SharedPlayer *)actor)->aiController))->queue[0] != -1) {
#line 359
        busy = InstHdr_GetActorMotionState(actor);
        hanging = actor->actionState == 15;
        release = busy && !actor->onGround;
        if (busy || hanging || climbing) {
            if (!release) {
                target = ((struct AiController *)(((SharedPlayer *)actor)->aiController))->queue[0];
#line 365
                if (target == -1) {
                    target = ((struct AiController *)(((SharedPlayer *)actor)->aiController))->mode;
#line 367
                }
                point = navigationRecord(((NavigationBuffer *)(graph->points)), target);
#line 369
                Graphu64_SubtractVectors(&delta, &point->position, &actor->actor.position0);
                if (climbing || swimming || ((u32)navigation_point_flags(point) & 0x200U) != 0U) {
                    dist = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
                } else {
                    dist = delta.x * delta.x + delta.z * delta.z;
                }
                if (dist < bestDist) {
                    /* within five steps (5 x 61.44) up or down */
                    if (delta.y < 0.0f ? -delta.y < 5 * 61.44f : delta.y < 5 * 61.44f) {
                        ((struct AiController *)(((SharedPlayer *)actor)->aiController))->previous = ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current;
#line 379
                        ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current = target;
#line 380
                    }
                }
                return;
            }
            ((struct AiController *)(((SharedPlayer *)actor)->aiController))->queue[0] = -1;
#line 385
        }
    }
    count = navigationNeighbours(graph, ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current, targets, portalIds);
#line 388
    for (i = 0; i < count; i++) {
        target = targets[i];
        point = navigationRecord(((NavigationBuffer *)(graph->points)), target);
#line 391
        portal = navigationRecord(((NavigationBuffer *)(graph->m_pusNavLinks)), portalIds[i]);
#line 392
        if ((navigation_attributes(point) & 0x300000U) == 0U || swimming || climbing) {
            Graphu64_SubtractVectors(&delta, &point->position, &actor->actor.position0);
            if (climbing || swimming) {
                dist = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            } else {
                dist = delta.x * delta.x + delta.z * delta.z;
            }
            dy = delta.y;
            if (dy < 0.0f) {
                dy = -dy;
            }
            if (portal->kind == 3 || portal->kind == 10 || portal->kind == 5 || (!swimming && ((u32)navigation_point_flags(point) & 0x20U) != 0U)) {
                if (dy < height) {
                    if (!found) {
                        bestDist = -1.0f;
                        found = 1;
                    }
                    if (dist < bestDist || bestDist == -1.0f) {
                        if (!navigationBlocked(actor, graph, target, frameStep)) {
                            bestDist = dist;
                            best = target;
                        }
                    }
                }
            } else if (dist < bestDist) {
                if (!navigationBlocked(actor, graph, target, frameStep)) {
                    bestDist = dist;
                    best = target;
                }
            }
        }
    }
    if (((struct AiController *)(((SharedPlayer *)actor)->aiController))->current != best) {
#line 425
        ((struct AiController *)(((SharedPlayer *)actor)->aiController))->previous = ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current;
#line 426
    }
    ((struct AiController *)(((SharedPlayer *)actor)->aiController))->current = best;
#line 428
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
