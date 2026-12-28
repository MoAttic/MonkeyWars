/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The contact shadows. The defects this guards against are a shadow under Original lighting, a
 * shadow that keeps its size or darkness as its body rises, one that stays on the floor under a
 * body that stands on a platform, and one that does not follow a slope.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "WORLD/CONTACT_SHADOW.H"
#include "renderer/r_lights.h"

#include "../test_check.h"

static int s_mode, s_drawn;
static bool s_depth;
static f32 s_slope;
static f32 s_matrix[16];
static u8 s_color[4];
static char s_floor;

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}
int R_LightsMode(void) {
    return s_mode;
}
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z);
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)node, (void)z;
    return s_slope * x;
}
void BuildYawMatrix(void *matrix, f32 yaw);
void BuildYawMatrix(void *matrix, f32 yaw) {
    f32 *const m = matrix;
    (void)yaw;
    memset(m, 0, 16 * sizeof *m);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}
void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z) {
    f32 *const m = matrix;
    m[0] *= x, m[5] *= y, m[10] *= z;
}
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z);
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z) {
    f32 *const m = matrix;
    m[12] = x, m[13] = y, m[14] = z;
}
void Graphu64_ConvertMatrixToFixed(void *matrix, void *record);
void Graphu64_ConvertMatrixToFixed(void *matrix, void *record) {
    memcpy(record, matrix, 64);
}
s32 Graphu64_LimitVectorLength(void *vector, f32 longest);
s32 Graphu64_LimitVectorLength(void *vector, f32 longest) {
    (void)vector, (void)longest;
    return 0;
}
static float s_step[3], s_shown[3];
void Geometry_StepSet(const float step[3]) {
    for (int k = 0; k < 3; ++k)
        s_step[k] = step != NULL ? step[k] : 0.0f;
}
void Geometry_StepGet(float step[3]) {
    memcpy(step, s_step, sizeof s_step);
}

void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested) {
    memcpy(s_matrix, matrix, sizeof s_matrix);
    memcpy(s_color, color, sizeof s_color);
    Geometry_StepGet(s_shown);
    s_depth = depth_tested;
    ++s_drawn;
}

/** The shadows one body draws. */
static int draw(f32 height, void *floor, bool resting) {
    s_drawn = 0;
    ContactShadow_Add((CVector3){0.0f, height, 0.0f}, floor, resting, 60.0f);
    ContactShadow_Flush();
    return s_drawn;
}

static void check_gate(void) {
    s_mode = R_LIGHT_MODE_AUTHENTIC;
    Test_Check(draw(0.0f, &s_floor, true) == 0 && draw(100.0f, &s_floor, false) == 0 &&
                   draw(50.0f, NULL, true) == 0,
               "Original lighting draws no shadow");
    s_mode = R_LIGHT_MODE_DYNAMIC;
    Test_Check(draw(0.0f, &s_floor, true) == 1 && s_depth,
               "Dynamic lighting draws a depth tested shadow");
    s_drawn = 0;
    ContactShadow_Flush();
    Test_Check(s_drawn == 0, "a view forgets the shadows it drew");
}

static void check_height(void) {
    f32 size = INFINITY;
    int alpha = 256;
    for (int height = 0; height < 360; height += 40) {
        Test_Check(draw((f32)height, &s_floor, false) == 1, "a body in reach has a shadow");
        Test_Check(s_matrix[0] < size && s_matrix[0] == s_matrix[10] && s_color[3] < alpha,
                   "it shrinks and fades");
        Test_Check(fabsf(s_matrix[13] - 2.56f) < 0.001f, "it stays on the floor");
        size = s_matrix[0];
        alpha = s_color[3];
    }
    Test_Check(draw(0.0f, &s_floor, false) == 1 && s_matrix[0] == 60.0f && s_color[3] == 176,
               "full on the floor");
    Test_Check(draw(CONTACT_SHADOW_REACH, &s_floor, false) == 0, "none out of reach");
    Test_Check(draw(50.0f, NULL, false) == 0, "none with no surface below");
}

static void check_surface(void) {
    Test_Check(draw(200.0f, &s_floor, true) == 1 && s_color[3] == 176 &&
                   fabsf(s_matrix[13] - 202.56f) < 0.001f,
               "a body on a platform is shaded at its feet");
    s_slope = 0.5f;
    Test_Check(draw(0.0f, &s_floor, true) == 1 && s_matrix[1] == 30.0f && s_matrix[9] == 0.0f,
               "it follows a slope");
    s_slope = 0.0f;
}

/** A shadow glides with its body, though the view draws it after the step of the body ended. */
static void check_step(void) {
    static const float walk[3] = {3.0f, 0.0f, -4.0f};
    Geometry_StepSet(walk);
    ContactShadow_Add((CVector3){0.0f, 0.0f, 0.0f}, &s_floor, true, 60.0f);
    Geometry_StepSet(NULL);
    ContactShadow_Add((CVector3){9.0f, 0.0f, 0.0f}, &s_floor, true, 60.0f);
    s_drawn = 0;
    s_shown[0] = 1.0f;
    ContactShadow_Flush();
    Test_Check(s_drawn == 2 && s_shown[0] == 0.0f, "a still body leaves its shadow still");
    Geometry_StepSet(walk);
    (void)draw(0.0f, &s_floor, true);
    Test_Check(s_shown[0] == 3.0f && s_shown[2] == -4.0f && s_step[0] == 0.0f, "the shadow of a walker walks");
}

int main(void) {
    check_gate();
    check_height();
    check_surface();
    check_step();
    return 0;
}
