/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef WALK_GRID_H
#define WALK_GRID_H
/* A navigation graph for the spawn tests: 6 by 6 points, 160 units apart, each joined to the next by a walk. */
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"

enum { WALK_GRID_SIDE = 6, WALK_GRID_POINTS = WALK_GRID_SIDE * WALK_GRID_SIDE };
static struct {
    s32 stride, count;
    NavigationPoint list[WALK_GRID_POINTS];
} s_walkPoints;
static struct {
    s32 stride, count;
    NavigationPortal list[WALK_GRID_POINTS - 1];
} s_walkLinks;

static void WalkGrid_Lay(CVector3 corner) {
    s_walkPoints.stride = sizeof s_walkPoints.list[0];
    s_walkPoints.count = WALK_GRID_POINTS;
    s_walkLinks.stride = sizeof s_walkLinks.list[0];
    s_walkLinks.count = WALK_GRID_POINTS - 1;
    for (int i = 0; i < WALK_GRID_POINTS; ++i) {
        const int column = i % WALK_GRID_SIDE;
        const int row = i / WALK_GRID_SIDE;
        const float x = 160.0f * (float)column;
        const float z = 160.0f * (float)row;
        s_walkPoints.list[i] = (NavigationPoint){{corner.x + x, corner.y, corner.z + z}, 0};
        if (i > 0) s_walkLinks.list[i - 1] = (NavigationPortal){(u16)(i - 1), (u16)i, 1};
    }
    g_navigationGraph.points = &s_walkPoints;
    g_navigationGraph.m_nNavNodes = WALK_GRID_POINTS;
    g_navigationGraph.m_pusNavLinks = &s_walkLinks;
    g_navigationGraph.m_nNavLinks = WALK_GRID_POINTS - 1;
}
#endif
