/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Static light fixture inference and vertex de-baking for Enhanced lighting.
 *
 * The game bakes its static lighting into vertex colours. Enhanced mode wants those lights as real fixtures, and wants
 * the baked glow they left on nearby vertices taken back out, so a dynamic light does not shine twice on one wall.
 *
 * Inference reads a level's vertices once, at level load. It finds four kinds of fixture:
 *   PEAK     a cluster of vertices whose baked luminance is a bright peak,
 *   EMISSIVE a cluster of vertices the level marks emissive (a lamp panel, a screen, a fire),
 *   LAVA     a lava cluster of n64c_lava_lights.h,
 *   SKY      a cluster of vertices that open to the sky (a skylight, a window portal).
 * Vertices fold into a fixed grid of cells in world units. Sums are integers, so the result does not depend on the order
 * of the vertices, and the output is sorted by a total order, so one level always yields the same fixtures.
 *
 * Nothing here reads a clock, a frame count, a pixel size or a screen. It runs once per level, never per frame, so it
 * costs nothing at any frame rate and means the same at any resolution. Inference takes one scratch block and frees it before
 * it returns, and is linear in the vertex count (the de-bake is vertices times at most N64C_INFER_MAX_FIXTURES).
 *
 * De-baking subtracts the fixtures' share of each vertex's colour, then keeps a floor: a channel never drops below
 * min(its baked value, cfg.ao_floor). The dark part of a baked colour is the level's ambient occlusion (the corners and
 * creases the artist shaded), and it stays. */
#ifndef N64C_LIGHT_INFER_H
#define N64C_LIGHT_INFER_H

#include "n64c_lava_lights.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_INFER_MAX_FIXTURES = 64,
    N64C_INFER_KIND_CAP = 16,   /* fixtures of one kind in the output */
    N64C_INFER_TABLE_SLOTS = 512 /* grid cells one inference tracks, a power of two */
};

typedef enum {
    N64C_FIXTURE_LAVA,
    N64C_FIXTURE_EMISSIVE,
    N64C_FIXTURE_SKY,
    N64C_FIXTURE_PEAK,
    N64C_FIXTURE_KINDS
} N64cFixtureKind;

enum {
    N64C_INFER_VERTEX_EMISSIVE = 1u << 0,
    N64C_INFER_VERTEX_SKY = 1u << 1
};

typedef struct N64cInferVertex {
    float pos[3];
    uint8_t rgb[3]; /* the baked colour */
    uint8_t flags;  /* N64C_INFER_VERTEX_* */
} N64cInferVertex;

typedef struct N64cLightFixture {
    int kind; /* N64cFixtureKind */
    float pos[3];
    float radius;
    float color[3]; /* 0..1 */
    float intensity;
    int weight;     /* what ranked it within its kind */
} N64cLightFixture;

typedef struct N64cInferConfig {
    float cell;             /* the grid cell edge in world units */
    int peak_luma;          /* a vertex at or above this luminance (0..255) is a bright peak */
    int min_peak_vertices;  /* a PEAK cell needs this many peak vertices (one stray vertex is not a fixture) */
    int min_emissive_vertices;
    int min_sky_vertices;
    uint8_t sky_rgb[3];     /* the colour of the sky light */
    int ao_floor;           /* de-baking never lowers a channel below min(baked, ao_floor), 0..255 */
    float strength;         /* the share of a fixture's glow de-baking takes back, 0..1 */
} N64cInferConfig;

#define N64C_INFER_CELL_DEFAULT 64.0f
#define N64C_INFER_PEAK_LUMA_DEFAULT 200
#define N64C_INFER_AO_FLOOR_DEFAULT 88
#define N64C_INFER_STRENGTH_DEFAULT 0.85f

void n64c_infer_config_default(N64cInferConfig *cfg);

/* The luminance of a baked colour, 0..255 (Rec. 709 weights in integer arithmetic). */
int n64c_infer_luma(const uint8_t rgb[3]);

/* Infers the fixtures of a level from its vertices and its lava clusters (lava may be NULL). Writes at most capacity
 * fixtures (and never more than N64C_INFER_MAX_FIXTURES), ordered by kind (LAVA, EMISSIVE, SKY, PEAK), then by weight
 * descending, then by cell. Returns how many it wrote. */
int n64c_infer_fixtures(const N64cInferVertex *vertices, size_t count, const N64cLavaCluster *lava, int lava_count,
                        const N64cInferConfig *cfg, N64cLightFixture *out, int capacity);

/* The de-baked colour of one vertex, written to rgb (which holds the baked colour on entry). */
void n64c_debake_rgb(const float pos[3], uint8_t rgb[3], const N64cLightFixture *fixtures, int fixture_count,
                     const N64cInferConfig *cfg);
/* De-bakes every vertex in place. */
void n64c_debake_vertices(N64cInferVertex *vertices, size_t count, const N64cLightFixture *fixtures, int fixture_count,
                          const N64cInferConfig *cfg);

#ifdef __cplusplus
}
#endif

#endif /* N64C_LIGHT_INFER_H */
