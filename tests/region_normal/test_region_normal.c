/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No polygon means straight up, whatever polygon the region cache held before. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PACKED.H"
#include "GREGION/GREGION.H"
#include "test_check.h"

#include <math.h>

extern CVector3 *Region_GetNodeNormal(CVector3 *out, Node75 *node);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern f32 Region_SetNodeGroupHeight(struct ModelTreeNode *node, f32 height);

/* A floor that climbs 45 degrees along x. */
static CVector3 corners[3] = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 10.0f}, {10.0f, 10.0f, 0.0f}};
static Node75 slope = {.prev = &corners[0], .cur = &corners[1], .next = &corners[2]};

static bool is_level(const CQuatern *turn)
{
    return turn->x == 0.0f && turn->y == 0.0f && turn->z == 0.0f && turn->w == 1.0f;
}

static bool is_up(const CVector3 *normal)
{
    return normal->x == 0.0f && normal->y == 1.0f && normal->z == 0.0f;
}

int main(void)
{
    CQuatern turn;
    CVector3 normal;

    Region_GetPolygonUpQuat(&turn, &slope);
    Test_Check(!is_level(&turn), "a slope tilts the up axis");
    Region_GetNodeNormal(&normal, &slope);
    Test_Check(!is_up(&normal), "a slope has a tilted normal");

    Region_GetPolygonUpQuat(&turn, nullptr);
    Test_Check(is_level(&turn), "no polygon after a slope gives no tilt");
    Test_Check(is_up(&g_regionCachedUnitNormal), "the cache holds the whole up vector");

    Region_GetPolygonUpQuat(&turn, &slope);
    Test_Check(!is_level(&turn), "the slope tilts again after no polygon");
    Region_GetNodeNormal(&normal, nullptr);
    Test_Check(is_up(&normal), "no polygon has the normal straight up");

    /* Moving the vertices of a group drops the plane cached for a polygon that shares them. */
    struct ModelTreeNode group = {.modelId = 1, .vertices = {&corners[0], &corners[1], &corners[2]}};

    Test_Check(Region_GetPolygonHeight(&slope, 10.0f, 0.0f) == 10.0f, "the slope is 10 high at its far corner");
    Region_GetNodeNormal(&normal, &slope);
    Region_SetNodeGroupHeight(&group, 5.0f);
    Test_Check(Region_GetPolygonHeight(&slope, 10.0f, 0.0f) == 5.0f, "a flattened polygon is level at its new height");
    Region_GetNodeNormal(&normal, &slope);
    Test_Check(is_up(&normal), "a flattened polygon has the normal straight up");

    Region_SetNodeGroupHeight(&group, NAN);
    Test_Check(corners[0].y == 5.0f && corners[2].y == 5.0f, "a height that is no number moves nothing");
    return 0;
}
