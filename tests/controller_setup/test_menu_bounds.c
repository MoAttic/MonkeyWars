/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu code refuses ports and keyframe inputs out of range. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern u32 Menu_TestBit(u8 *bits, s32 index);
extern void Menu_AssignBit(u8 *bits, s32 n, s32 set);

static void check_ports(void) {
    Test_Check(Note_GetStatus(4) == -2 && Note_GetStatus(-1) == -2 && !Note_IsChannelReady(4), "a port out of range");
}

static void check_tracks(void) {
    SplineNode nodes[2] = {{.p = {1.0f, 2.0f, 3.0f}, .w = 0.0f}, {.p = {4.0f, 5.0f, 6.0f}, .s = 1.0f, .w = 1.0f}};
    CVector3 point = Track_EvaluateCameraSpline(nodes, 2, NAN);
    Test_Check(point.x == 1.0f && point.y == 2.0f && point.z == 3.0f, "a time that is no number takes the first node");
    point = Track_EvaluateCameraSpline(nodes, 2, INFINITY);
    Test_Check(point.x == 4.0f, "a time past the path takes the last node");
    point = Track_EvaluateCameraSpline(nodes, -1, 0.5f);
    Test_Check(point.x == 0.0f && point.y == 0.0f && point.z == 0.0f, "a path of no nodes is the origin");

    u8 bits[2] = {0, 0};
    Menu_AssignBit(bits, 9, 1);
    Menu_AssignBit(bits, -1, 1);
    Test_Check(bits[0] == 0 && bits[1] == 2 && Menu_TestBit(bits, 9) == 2 && Menu_TestBit(bits, -1) == 0,
               "a bit before the map is not touched");
}

int main(void) {
    check_ports();
    check_tracks();
    puts("menu_bounds: ok");
    return 0;
}
