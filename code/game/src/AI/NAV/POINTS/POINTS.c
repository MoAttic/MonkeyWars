#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORREC.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "TYPES.H"
#include "AI/NAV/POINTS/POINTS.H"

extern void *Portal_FindSearchNode(void *, s32);

extern void *Portal_GetGraphPoint(void *, s32);

/** Find the first of an object's four nodes that starts a type-6 link, record it and return 0; return 1 when none does. */

extern Link *Portal_GetStridedTableEntry(CNavData *, int);
extern CNavData g_navigationGraph;

s32 Nav_ComputeScaledPointCentroid(AiController *obj) {
    CVector3 sum;
    s32 i;
    f32 scale;
    NavigationSearchNode *info;
    CVector3 *base;
    void *global;

    sum.x = sum.y = sum.z = 0.0f;
    global = &g_navigationGraph;
    for (i = 0; i < obj->candidateCount; i++) {
        sum.x += obj->stageDirections[i].x;
        sum.y += obj->stageDirections[i].y;
        sum.z += obj->stageDirections[i].z;
    }
    if (obj->candidateCount == 0)
        return 1;

    scale = g_pointCentroidUnitScale / (f32)obj->candidateCount;
    sum.x *= scale;
    sum.y *= scale;
    sum.z *= scale;
    info = Portal_FindSearchNode(global, obj->word1C4);
    sum.x *= info->wait;
    sum.y *= info->wait;
    sum.z *= info->wait;
    base = Portal_GetGraphPoint(global, obj->word1C4);
    obj->home.x = base->x + sum.x;
    obj->home.y = base->y + sum.y;
    obj->home.z = base->z + sum.z;
    return 1;
}

int Nav_FindSpecialLinkedCandidate(AiController *obj) {
    int j;
    int i;
    Link *link;
    CNavData *graph = &g_navigationGraph;

    obj->word1C0 = -1;
    obj->value1C8 = 0;
    for (j = 0; j < 4; j++) {
        for (i = 0; i < graph->m_nNavLinks; i++) {
            link = Portal_GetStridedTableEntry(graph, i);
            if (link->from == obj->queue[j] && link->type == 6) {
                obj->node1BC++;
                obj->word1C0 = obj->queue[j];
                return 0;
            }
        }
    }
    return 1;
}
