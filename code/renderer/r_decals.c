/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_decals.h"

#include <math.h>
#include <string.h>

#include "r_rig.h"

/* How far the box of each kind reaches from the hit plane, in metres. */
static constexpr float DEPTH_METRES[R_DECAL_KINDS] = {0.15f, 0.25f, 0.35f};
static constexpr float LEAST_FACING = 0.35f;
static constexpr float LIFT_METRES = 0.004f;
static constexpr float UNITS = (float)R_RIG_UNITS_PER_METRE;
static constexpr float TURN = 6.2831853f;

typedef struct Mark {
    MoTechSceneVertex vertices[R_DECAL_VERTICES];
    size_t vertex_count;
    float center[3];
    float color[4];
    R_DecalKind kind;
    uint32_t variant;
} Mark;

static Mark s_marks[R_DECAL_PLACES];
static MoTechDecalSlot s_slots[R_DECAL_PLACES];
static MoTechDecalRing s_ring;
static R_DecalGround s_ground;
static uint64_t s_tick;
static uint32_t s_random;

static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

static float random_unit(uint32_t *state) {
    return (float)(next_random(state) >> 8u) / 16777216.0f;
}

void R_Decals_Reset(R_DecalGround ground) {
    s_ground = ground;
    s_tick = 0;
    s_random = 0x2545F491u;
    if (motech_decal_ring_init(&s_ring, s_slots, R_DECAL_PLACES, R_DECAL_LIMIT, R_DECAL_FADE_TICKS) != MOTECH_OK)
        s_ring = (MoTechDecalRing){0};
}

/* The top of a picture: a random direction in the plane of the hit. */
static MoTechVec3 turned_up(MoTechVec3 normal) {
    const MoTechVec3 aside = fabsf(normal.y) < 0.9f ? motech_vec3(0.0f, 1.0f, 0.0f) : motech_vec3(1.0f, 0.0f, 0.0f);
    const MoTechVec3 t = motech_vec3_normalize(motech_vec3_cross(aside, normal));
    const MoTechVec3 b = motech_vec3_cross(normal, t);
    const float angle = random_unit(&s_random) * TURN;
    return motech_vec3_add(motech_vec3_scale(t, cosf(angle)), motech_vec3_scale(b, sinf(angle)));
}

/* True for a hit with a finite place and direction. */
static bool hit_ok(const float point[3], const float normal[3]) {
    for (int k = 0; k < 3; ++k)
        if (!isfinite(point[k]) || !isfinite(normal[k]))
            return false;
    return true;
}

/* How far the picture of a shape goes from its hit. It is turned, so its corner can lie along any axis. */
static float shape_reach(const R_DecalShape *shape) {
    return hypotf(shape->half_width, shape->half_height) + DEPTH_METRES[shape->kind] * UNITS;
}

/* True for a known kind of a size above 0 that stays within the reach of a mark. A size that is no number fails. */
static bool shape_ok(const R_DecalShape *shape) {
    if ((uint32_t)shape->kind >= R_DECAL_KINDS)
        return false;
    const bool sized = shape->half_width > 0.0f && shape->half_height > 0.0f;
    return sized && shape_reach(shape) <= (float)R_DECAL_REACH;
}

bool R_Decals_Add(const float point[3], const float normal[3], const R_DecalShape *shape, const float color[4]) {
    if (!s_ground || !point || !normal || !shape || !color)
        return false;
    if (!shape_ok(shape) || !hit_ok(point, normal))
        return false;
    const MoTechVec3 n = motech_vec3_normalize(motech_vec3(normal[0], normal[1], normal[2]));
    if (motech_vec3_dot(n, n) == 0.0f)
        return false;
    /* A face folded around a corner of the level reaches past the picture by no more than the depth. */
    const float reach = shape_reach(shape);
    float low[3], high[3];
    for (int k = 0; k < 3; ++k) {
        low[k] = point[k] - reach;
        high[k] = point[k] + reach;
    }
    MoTechLevelMesh mesh;
    if (!s_ground(low, high, &mesh))
        return false;
    const MoTechDecal decal = {.center = motech_vec3(point[0], point[1], point[2]),
                               .normal = n,
                               .up = turned_up(n),
                               .half_width = shape->half_width,
                               .half_height = shape->half_height,
                               .depth = DEPTH_METRES[shape->kind] * UNITS,
                               .min_facing = LEAST_FACING,
                               .offset = LIFT_METRES * UNITS,
                               .color = {color[0], color[1], color[2], color[3]}};
    static MoTechSceneVertex pieces[R_DECAL_VERTICES];
    size_t count = 0;
    if (motech_decal_project(&mesh, &decal, pieces, R_DECAL_VERTICES, &count) != MOTECH_OK || !count)
        return false;
    uint32_t place = 0;
    if (motech_decal_ring_push(&s_ring, s_tick, &place) != MOTECH_OK)
        return false;
    Mark *mark = &s_marks[place];
    memcpy(mark->vertices, pieces, count * sizeof *pieces);
    mark->vertex_count = count;
    memcpy(mark->center, point, sizeof mark->center);
    memcpy(mark->color, color, sizeof mark->color);
    mark->kind = shape->kind;
    mark->variant = next_random(&s_random);
    return true;
}

void R_Decals_Advance(void) {
    ++s_tick;
}

bool R_Decals_Get(uint32_t place, R_DecalMark *out) {
    const float strength = motech_decal_ring_alpha(&s_ring, place, s_tick);
    if (!out || strength <= 0.0f)
        return false;
    const Mark *mark = &s_marks[place];
    *out = (R_DecalMark){.vertices = mark->vertices,
                         .vertex_count = mark->vertex_count,
                         .kind = mark->kind,
                         .variant = mark->variant};
    memcpy(out->center, mark->center, sizeof out->center);
    memcpy(out->color, mark->color, sizeof out->color);
    out->color[3] *= strength;
    return true;
}
