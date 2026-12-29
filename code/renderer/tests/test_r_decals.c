/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the wrapped marks on a floor that meets a slope of 45 degrees: a mark covers both, lies within the artist's
 * lift of them and keeps its picture coordinates in range; a face whose normal is not within 0.35 of the hit's takes
 * nothing; a mark has the width and the height of its shape; and the ring fades the oldest mark out. */
#include "renderer/r_decals.h"
#include "renderer/r_rig.h"
#include "test_check.h"

#include <math.h>

/* A floor in y = 0 and a slope that rises from its edge at x = 0 toward -x. */
static MoTechVec3 corners[8] = {{0, 0, -100}, {0, 0, 100}, {200, 0, 100},     {200, 0, -100},
                                {0, 0, 100},  {0, 0, -100}, {-100, 100, -100}, {-100, 100, 100}};
static uint32_t indices[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
static uint16_t surfaces[4];

static bool corner_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    Test_Check(low[0] < high[0] && low[1] < high[1] && low[2] < high[2], "a box with a size");
    *out = (MoTechLevelMesh){corners, indices, surfaces, 8, 4};
    return true;
}

static bool no_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    (void)low, (void)high, (void)out;
    return false;
}

static const float red[4] = {0.4f, 0.0f, 0.0f, 0.8f};

/* Lays a mark of 30 by 20 game units times a scale. */
static bool add(const float point[3], const float normal[3], R_DecalKind kind, float scale) {
    const R_DecalShape shape = {.kind = kind, .half_width = 15.0f * scale, .half_height = 10.0f * scale};
    return R_Decals_Add(point, normal, &shape, red);
}

static uint32_t shown(void) {
    uint32_t count = 0;
    R_DecalMark mark;
    for (uint32_t i = 0; i < R_DECAL_PLACES; ++i)
        count += R_Decals_Get(i, &mark);
    return count;
}

static void check_wrap(void) {
    R_Decals_Reset(corner_ground);
    const float point[3] = {5.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    Test_Check(add(point, up, R_DECAL_BLOOD, 1.0f), "a mark beside the slope");
    R_DecalMark mark;
    Test_Check(R_Decals_Get(0, &mark) && mark.vertex_count % 3 == 0 && mark.kind == R_DECAL_BLOOD, "the first place");
    Test_Check(mark.color[0] == 0.4f && mark.color[3] == 0.8f, "the mark takes its tint");
    const float lift = 0.004f * R_RIG_UNITS_PER_METRE;
    bool on_floor = false, on_slope = false;
    for (size_t i = 0; i < mark.vertex_count; ++i) {
        const MoTechSceneVertex *v = &mark.vertices[i];
        Test_Check(v->u >= -0.001f && v->u <= 1.001f && v->v >= -0.001f && v->v <= 1.001f, "picture coordinates");
        const bool floor = fabsf(v->position.y - lift) < 0.001f && v->position.x >= -0.001f;
        const float out = 0.70710678f, x = v->position.x - lift * out, y = v->position.y - lift * out;
        const bool slope = fabsf(x + y) < 0.001f && y >= -0.001f;
        Test_Check(floor || slope, "no vertex floats off a surface or hangs past the corner");
        on_floor = on_floor || v->normal.y > 0.9f;
        on_slope = on_slope || v->normal.x > 0.5f;
    }
    Test_Check(on_floor && on_slope, "the mark runs up the slope");
    const float along[3] = {1.0f, 0.0f, 0.0f}, on[3] = {100.0f, 0.0f, 0.0f};
    R_Decals_Reset(corner_ground);
    Test_Check(!add(on, along, R_DECAL_BLOOD, 1.0f), "a face at a right angle to the hit takes nothing");
}

static void check_refusals(void) {
    const float point[3] = {50.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f}, down[3] = {0.0f, -1.0f, 0.0f};
    const float zero[3] = {0}, broken[3] = {NAN, 0.0f, 0.0f};
    R_Decals_Reset(corner_ground);
    Test_Check(!add(point, down, R_DECAL_BULLET, 1.0f), "a face that looks away takes no mark");
    Test_Check(!add(broken, up, R_DECAL_BULLET, 1.0f) && !add(point, broken, R_DECAL_BULLET, 1.0f),
               "a value that is not finite");
    Test_Check(!add(point, zero, R_DECAL_BULLET, 1.0f), "a normal of no length");
    Test_Check(!add(point, up, R_DECAL_KINDS, 1.0f), "no such kind");
    Test_Check(!add(point, up, R_DECAL_BLOOD, 0.0f) && !add(point, up, R_DECAL_BLOOD, -1.0f) &&
                   !add(point, up, R_DECAL_BLOOD, NAN),
               "no size");
    const R_DecalShape flat = {.kind = R_DECAL_BLOOD, .half_width = 10.0f}, wide = {R_DECAL_BLOOD, 500.0f, 10.0f};
    Test_Check(!R_Decals_Add(point, up, &flat, red) && !R_Decals_Add(point, up, &wide, red) &&
                   !R_Decals_Add(point, up, nullptr, red),
               "no height, a size past the reach of a mark and no shape");
    R_Decals_Reset(no_ground);
    Test_Check(!add(point, up, R_DECAL_BULLET, 1.0f), "no ground");
    R_Decals_Reset(nullptr);
    Test_Check(!add(point, up, R_DECAL_BULLET, 1.0f), "no ground source");
    Test_Check(shown() == 0, "a refusal lays nothing");
}

/* How far the only mark reaches along x from its middle. */
static float reach_of(float scale) {
    const float point[3] = {100.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    R_Decals_Reset(corner_ground);
    Test_Check(add(point, up, R_DECAL_BLOOD, scale), "a mark of a size");
    R_DecalMark mark;
    Test_Check(R_Decals_Get(0, &mark), "it shows");
    float reach = 0.0f;
    for (size_t i = 0; i < mark.vertex_count; ++i)
        reach = fmaxf(reach, hypotf(mark.vertices[i].position.x - point[0], mark.vertices[i].position.z));
    return reach;
}

static void check_scale(void) {
    const float whole = reach_of(1.0f);
    Test_Check(fabsf(whole - hypotf(15.0f, 10.0f)) < 0.01f * whole, "the corners of its width and its height");
    Test_Check(fabsf(reach_of(0.5f) - 0.5f * whole) < 0.01f * whole, "half the size");
    Test_Check(fabsf(reach_of(1.4f) - 1.4f * whole) < 0.01f * whole, "a larger mark");
}

/* The marks of one kind differ, so a picture with several frames shows more than one. */
static void check_variants(void) {
    const float point[3] = {100.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    R_DecalMark first, second;
    R_Decals_Reset(corner_ground);
    Test_Check(add(point, up, R_DECAL_BLOOD, 1.0f) && add(point, up, R_DECAL_BLOOD, 1.0f), "two marks");
    Test_Check(R_Decals_Get(0, &first) && R_Decals_Get(1, &second) && first.variant != second.variant, "of their own");
}

static void check_ring(void) {
    const float point[3] = {100.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    R_Decals_Reset(corner_ground);
    for (int i = 0; i < R_DECAL_LIMIT; ++i)
        Test_Check(add(point, up, R_DECAL_BULLET, 1.0f), "a mark below the limit");
    R_DecalMark mark;
    Test_Check(shown() == R_DECAL_LIMIT && R_Decals_Get(0, &mark) && mark.color[3] == 0.8f, "all at full strength");
    Test_Check(add(point, up, R_DECAL_SCORCH, 1.0f), "one past the limit");
    float last = 0.8f;
    for (int tick = 1; tick < R_DECAL_FADE_TICKS; ++tick) {
        R_Decals_Advance();
        Test_Check(R_Decals_Get(0, &mark) && mark.color[3] < last, "the oldest fades a step each tick");
        last = mark.color[3];
    }
    R_Decals_Advance();
    Test_Check(!R_Decals_Get(0, &mark) && shown() == R_DECAL_LIMIT, "and is gone");
    R_Decals_Reset(corner_ground);
    Test_Check(shown() == 0, "a reset drops every mark");
}

int main(void) {
    check_wrap();
    check_refusals();
    check_scale();
    check_variants();
    check_ring();
    return 0;
}
