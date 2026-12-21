/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Static light fixture inference and vertex de-baking for Enhanced lighting.
 *
 * The game bakes its static lighting into vertex colours. Enhanced mode wants those lights as real fixtures, and wants
 * the baked glow they left on nearby vertices taken back out, so a dynamic light does not shine twice on one wall.
 *
 * Inference reads a level's vertices once, at level load. It finds four kinds of fixture:
 *   PEAK     a cluster of vertices whose baked luminance is a bright peak,
 *   EMISSIVE a cluster of vertices the level marks emissive (a lamp panel, a screen, a fire),
 *   LAVA     a lava cluster of r_lava_lights.h,
 *   SKY      a cluster of vertices that open to the sky (a skylight, a window portal).
 * Vertices fold into a fixed grid of cells in world units. Sums are integers, so the result does not depend on the order
 * of the vertices, and the output is sorted by a total order, so one level always yields the same fixtures.
 *
 * Nothing here reads a clock, a frame count, a pixel size or a screen. It runs once per level, never per frame, so it
 * costs nothing at any frame rate and means the same at any resolution. Inference takes one scratch block and frees it before
 * it returns, and is linear in the vertex count (the de-bake is vertices times at most R_INFER_MAX_FIXTURES).
 *
 * De-baking subtracts the fixtures' share of each vertex's colour, then keeps a floor: a channel never drops below
 * min(its baked value, cfg.ao_floor). The dark part of a baked colour is the level's ambient occlusion (the corners and
 * creases the artist shaded), and it stays. */
#ifndef R_LIGHT_INFER_H
#define R_LIGHT_INFER_H

#include "r_lava_lights.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_INFER_MAX_FIXTURES = 64,
    R_INFER_KIND_CAP = 16,   /* fixtures of one kind in the output */
    R_INFER_TABLE_SLOTS = 512 /* grid cells one inference tracks, a power of two */
};

typedef enum {
    R_FIXTURE_LAVA,
    R_FIXTURE_EMISSIVE,
    R_FIXTURE_SKY,
    R_FIXTURE_PEAK,
    R_FIXTURE_KINDS
} R_FixtureKind;

#define R_INFER_VERTEX_EMISSIVE (1u << 0u)
#define R_INFER_VERTEX_SKY (1u << 1u)

typedef struct R_InferVertex {
    float pos[3];
    uint8_t rgb[3]; /* the baked colour */
    uint8_t flags;  /* R_INFER_VERTEX_* */
} R_InferVertex;

typedef struct R_LightFixture {
    int kind; /* R_FixtureKind */
    float pos[3];
    float radius;
    float color[3]; /* 0..1 */
    float intensity;
    int weight;     /* what ranked it within its kind */
} R_LightFixture;

typedef struct R_InferConfig {
    float cell;             /* the grid cell edge in world units */
    int peak_luma;          /* a vertex at or above this luminance (0..255) is a bright peak */
    int min_peak_vertices;  /* a PEAK cell needs this many peak vertices (one stray vertex is not a fixture) */
    int min_emissive_vertices;
    int min_sky_vertices;
    uint8_t sky_rgb[3];     /* the colour of the sky light */
    int ao_floor;           /* de-baking never lowers a channel below min(baked, ao_floor), 0..255 */
    float strength;         /* the share of a fixture's glow de-baking takes back, 0..1 */
} R_InferConfig;

#define R_INFER_CELL_DEFAULT 64.0f
#define R_INFER_PEAK_LUMA_DEFAULT 200
#define R_INFER_AO_FLOOR_DEFAULT 88
#define R_INFER_STRENGTH_DEFAULT 0.85f

void R_InferConfigDefault(R_InferConfig *cfg);

/* The luminance of a baked colour, 0..255 (Rec. 709 weights in integer arithmetic). */
int R_InferLuma(const uint8_t rgb[3]);

/* Infers the fixtures of a level from its vertices and its lava clusters (lava may be NULL). Writes at most capacity
 * fixtures (and never more than R_INFER_MAX_FIXTURES), ordered by kind (LAVA, EMISSIVE, SKY, PEAK), then by weight
 * descending, then by cell. Returns how many it wrote. */
int R_InferFixtures(const R_InferVertex *vertices, size_t count, const R_LavaCluster *lava, int lava_count,
                        const R_InferConfig *cfg, R_LightFixture *out, int capacity);

/* The de-baked colour of one vertex, written to rgb (which holds the baked colour on entry). */
void R_DebakeRgb(const float pos[3], uint8_t rgb[3], const R_LightFixture *fixtures, int fixture_count,
                     const R_InferConfig *cfg);
/* De-bakes every vertex in place. */
void R_DebakeVertices(R_InferVertex *vertices, size_t count, const R_LightFixture *fixtures, int fixture_count,
                          const R_InferConfig *cfg);

#ifdef __cplusplus
}
#endif

#endif /* R_LIGHT_INFER_H */
