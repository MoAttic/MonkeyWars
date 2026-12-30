#include "COMMON/ACTORREC.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "AI/SHARED_PICKUPGOALNODE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "AI/NAV/PICKUP.H"
#include "COMMON/NAVIGATION_GRAPH.H"

/* 80208000_12.CPP */
/* Advances a committed selection's stage against the node list g_navigationGraph: finishes through
   Nav_FindSpecialLinkedCandidate when there are no stages at 0x1BC, counts once into 0x1C8 the list's kind-6 nodes whose
   id matches the selection id at 0x1C0, then runs Nav_AppendDirectionalRouteStage while the stage is within that count,
   Nav_InsertPickupRouteNode on the stage right after it and Nav_ComputeScaledPointCentroid on the one after that. */
/* Navigation selection/list/node canonical ownership remains unresolved. */

enum { NAV_PICKUP_STAGES = AI_CANDIDATE_SLOTS };
_Static_assert(sizeof(((AiController *)0)->stages) / sizeof(((AiController *)0)->stages[0]) == NAV_PICKUP_STAGES,
               "a selection's stages");

extern void *Portal_GetStridedTableEntry(CNavData *, s32);
extern s32 Nav_ComputeScaledPointCentroid(AiController *sel);
extern s32 Nav_FindSpecialLinkedCandidate(AiController *sel);

s32 Nav_AdvancePickupRouteSelection(AiController *sel)
{
    CNavData *list = &g_navigationGraph;
    Link *node;
    s32 i;

    if (list == 0) {
        return 1;
    }
    if (sel->node1BC == 0) {
        return Nav_FindSpecialLinkedCandidate(sel);
    }
    if (sel->word1C0 != -1 && sel->value1C8 == 0) {
        for (i = 0; i < list->m_nNavLinks; i++) {
            node = (Link *)Portal_GetStridedTableEntry((CNavData *)list, i);
            /* One stage per link, as many as the selection holds. */
            if (node->from == sel->word1C0 && node->type == 6 && sel->value1C8 < NAV_PICKUP_STAGES) {
                sel->value1C8++;
            }
        }
    }
    if (sel->node1BC > 0 && sel->node1BC < sel->value1C8 + 1) {
        return Nav_AppendDirectionalRouteStage(sel);
    }
    if (sel->node1BC == sel->value1C8 + 1) {
        return Nav_InsertPickupRouteNode(sel);
    }
    if (sel->node1BC == sel->value1C8 + 2) {
        return Nav_ComputeScaledPointCentroid(sel);
    }
    return 1;
}

/* 80208000_14.CPP */
/* Records the next stage of a selection: finds the kind-6 link from the selection's node in the route g_navigationGraph (stopping at the stage number at 0x1BC), stores its two node ids in that stage's entry, measures the distance from the selection's own node through Nav_MeasureNodeDistance_de and Graphu64_GetSquaredDistance, multiplies the unit directions from each attached object to the stage's node (Graphu64_NormalizeVector_de) into a facing term, and stores the distance scaled by that term (made positive for a single object) before advancing the stage count. Returns zero. */

extern CVector3 *Portal_GetGraphPoint(CNavData *, s32);
extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);

s32 Nav_AppendDirectionalRouteStage(AiController *sel) {
    CVector3 facing;
    CVector3 *node;
    s32 i;
    s32 stage;
    Link *link;
    f32 distance;
    f32 term;
    CNavData *route;

    node = 0;
    i = 0;
    stage = 0;
    route = &g_navigationGraph;
    for (; i < route->m_nNavLinks; i++) {
        link = Portal_GetStridedTableEntry(route, i);
        if (link->from == sel->word1C0 && link->type == 6) {
            node = Portal_GetGraphPoint(route, link->to);
            sel->stages[stage].from = link->from;
            sel->stages[stage].to = link->to;
            if (stage + 1 == sel->node1BC || stage + 1 == NAV_PICKUP_STAGES) {
                break;
            }
            stage++;
        }
    }
    if (node == 0) {
        /* No link leaves the selection's node, so there is no stage: give the selection up. */
        sel->value1C8 = 0;
        sel->node1BC += 20;
        return 1;
    }
    distance = Graphu64_GetSquaredDistance(node, Portal_GetGraphPoint(route, sel->mode));
    facing.x = facing.y = facing.z = 1.0f;
    for (i = 0; i < sel->candidateCount; i++) {
        if (sel->candidates[i] == 0) {
#line 91
            break;
        }
        sel->stageDirections[stage].x = node->x - ((SharedPlayer *)(sel->candidates[i]))->actor.position0.x;
#line 94
        sel->stageDirections[stage].y = node->y - ((SharedPlayer *)(sel->candidates[i]))->actor.position0.y;
#line 95
        sel->stageDirections[stage].z = node->z - ((SharedPlayer *)(sel->candidates[i]))->actor.position0.z;
#line 96
        Graphu64_NormalizeVec3(&sel->stageDirections[stage].x);
        facing.x *= sel->stageDirections[stage].x;
        facing.y *= sel->stageDirections[stage].y;
        facing.z *= sel->stageDirections[stage].z;
    }
    term = facing.x + facing.y + facing.z;
    if (sel->candidateCount == 1 && term < 0.0f) {
        term = -term;
    }
    sel->stages[stage].distance = term * distance;
    sel->node1BC++;
    return 0;
}

extern s32 Portal_FindLinkIndex(CNavData *list, s32 from, s32 to);
s32 Nav_InsertPickupRouteNode(AiController *sel) {
    CVector3 avg;
    NavigationSearchNode *info;
    CVector3 *node;
    CNavData *list;
    s32 next;
    s32 best;
    s32 i;
    s32 count;
    f32 inv;

    next = -1;
    best = sel->candidateCount;
    list = &g_navigationGraph;
    for (i = 0; i < sel->candidateCount; i++) {
        if (sel->stages[i].distance > 0.0f) {
            best = i;
        }
    }
    count = sel->candidateCount;
    if (best == count) {
        sel->value1C8 = 0;
        sel->node1BC += 20;
        return 1;
    }
    if (sel->stages[best].to < 0) {
        sel->value1C8 = 0;
        sel->node1BC += 20;
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (sel->queue[i] == sel->word1C0) {
            next = sel->queue[i + 1];
            break;
        }
    }
    if (next == -1 || Portal_FindLinkIndex(list, sel->word1C0, sel->stages[best].to) == -1 ||
        Portal_FindLinkIndex(list, next, sel->stages[best].to) == -1) {
        sel->value1C8 = 0;
        sel->node1BC += 20;
        return 1;
    }
    for (i = 3; i > 0; i--) {
        if (sel->queue[i - 1] == sel->word1C0) {
            sel->queue[i] = sel->stages[best].to;
            break;
        }
        sel->queue[i] = sel->queue[i - 1];
    }
    avg.x = avg.y = avg.z = 0.0f;
    for (i = 0; i < sel->candidateCount; i++) {
        avg.x += sel->stageDirections[i].x;
        avg.y += sel->stageDirections[i].y;
        avg.z += sel->stageDirections[i].z;
    }
    count = sel->candidateCount;
    inv = 1.0f / (f32)count;
    avg.x = avg.x * inv;
    avg.y = avg.y * inv;
    avg.z = avg.z * inv;
    info = Portal_FindSearchNode(list, sel->stages[best].to);
    avg.x = avg.x * info->wait;
    avg.y = avg.y * info->wait;
    avg.z = avg.z * info->wait;
    node = Portal_GetGraphPoint(list, sel->stages[best].to);
    sel->home.x = node->x + avg.x;
    sel->home.y = node->y + avg.y;
    sel->home.z = node->z + avg.z;
    sel->word1C4 = sel->stages[best].to;
    sel->node1BC++;
    return 0;
}
