/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_decals.h"

#include <math.h>
#include <string.h>

#include "r_rig.h"

/* The size of each kind, in metres: half the width of its picture and how far its box reaches from the hit plane. */
static constexpr float HALF_METRES[R_DECAL_KINDS] = {0.08f, 0.30f, 0.80f};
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
    uint32_t mask;
} Mark;

static Mark s_marks[R_DECAL_PLACES];
static MoTechDecalSlot s_slots[R_DECAL_PLACES];
static MoTechDecalRing s_ring;
static R_DecalGround s_ground;
static uint64_t s_tick;
static uint32_t s_random;
static uint8_t s_masks[R_DECAL_MASKS][R_DECAL_MASK_SIZE * R_DECAL_MASK_SIZE];
static bool s_masks_made;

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

/* Each mask is a splat: a solid middle with an edge that waves by its own two frequencies, and a few drops around it. */
static void make_masks(void) {
    uint32_t seed = 0x9E3779B9u;
    for (uint32_t m = 0; m < R_DECAL_MASKS; ++m) {
        const float phase_a = random_unit(&seed) * TURN, phase_b = random_unit(&seed) * TURN;
        const float lobes_a = (float)(3u + m), lobes_b = (float)(7u + 2u * m);
        float drops[6][3];
        for (int d = 0; d < 6; ++d) {
            const float angle = random_unit(&seed) * TURN, away = 0.62f + 0.2f * random_unit(&seed);
            drops[d][0] = cosf(angle) * away;
            drops[d][1] = sinf(angle) * away;
            drops[d][2] = 0.05f + 0.08f * random_unit(&seed);
        }
        for (uint32_t row = 0; row < R_DECAL_MASK_SIZE; ++row) {
            for (uint32_t column = 0; column < R_DECAL_MASK_SIZE; ++column) {
                const float x = ((float)column + 0.5f) / (float)R_DECAL_MASK_SIZE * 2.0f - 1.0f;
                const float y = ((float)row + 0.5f) / (float)R_DECAL_MASK_SIZE * 2.0f - 1.0f;
                const float angle = atan2f(y, x);
                const float edge =
                    0.62f + 0.12f * sinf(lobes_a * angle + phase_a) + 0.07f * sinf(lobes_b * angle + phase_b);
                float value = fminf(fmaxf((edge - hypotf(x, y)) / 0.18f, 0.0f), 1.0f);
                for (int d = 0; d < 6; ++d) {
                    const float near = (drops[d][2] - hypotf(x - drops[d][0], y - drops[d][1])) / 0.04f;
                    value = fmaxf(value, fminf(fmaxf(near, 0.0f), 1.0f));
                }
                const bool border = !row || !column || row == R_DECAL_MASK_SIZE - 1 || column == R_DECAL_MASK_SIZE - 1;
                s_masks[m][row * R_DECAL_MASK_SIZE + column] = border ? 0 : (uint8_t)(value * 255.0f);
            }
        }
    }
    s_masks_made = true;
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

bool R_Decals_Add(const float point[3], const float normal[3], R_DecalKind kind, float scale, const float color[4]) {
    if (!s_ground || !point || !normal || !color || (uint32_t)kind >= R_DECAL_KINDS)
        return false;
    if (!isfinite(scale) || scale <= 0.0f || !hit_ok(point, normal))
        return false;
    const MoTechVec3 n = motech_vec3_normalize(motech_vec3(normal[0], normal[1], normal[2]));
    if (motech_vec3_dot(n, n) == 0.0f)
        return false;
    const float half = HALF_METRES[kind] * UNITS * scale, depth = DEPTH_METRES[kind] * UNITS;
    /* A face folded around a corner reaches past the half size by no more than the depth. */
    const float reach = half + depth;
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
                               .half_width = half,
                               .half_height = half,
                               .depth = depth,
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
    mark->mask = next_random(&s_random) % R_DECAL_MASKS;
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
    *out = (R_DecalMark){.vertices = mark->vertices, .vertex_count = mark->vertex_count, .mask = mark->mask};
    memcpy(out->center, mark->center, sizeof out->center);
    memcpy(out->color, mark->color, sizeof out->color);
    out->color[3] *= strength;
    return true;
}

const uint8_t *R_Decals_Mask(uint32_t mask) {
    if (mask >= R_DECAL_MASKS)
        return nullptr;
    if (!s_masks_made)
        make_masks();
    return s_masks[mask];
}
