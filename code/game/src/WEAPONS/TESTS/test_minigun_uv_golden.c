/**
 * @module Golden test of the Minigun viewmodel texture mapping.
 *
 * The skew on the barrel housing came from vertices that lost their per vertex texture coordinate override, so two
 * triangles that share a seam vertex read one coordinate where the cartridge gave each its own. The imported model
 * carries final float UVs and a split vertex at every seam, so the cure is a mesh whose texel density agrees over
 * each part. This test measures that density per triangle, UV area over surface area, and proves the measure by
 * failing a seam merged copy of the same housing and passing the split one against golden numbers.
 *
 * It is a unit of the game library built empty. A test target compiles it with MINIGUN_UV_GOLDEN_MAIN defined.
 */
#include <stdint.h>

#ifndef MINIGUN_UV_GOLDEN_MAIN
typedef int minigun_uv_golden_unit;
#else

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "qcommon/com_format.h"

/** One vertex of the housing: position and final normalized UV. */
typedef struct HousingVertex {
    float x, y, z;
    float u, v;
} HousingVertex;

/** Number of segments around the barrel housing ring of the fixture. */
enum { RING = 8, ROWS = 3, MAX_TRIANGLES = RING * (ROWS - 1) * 2 };

/** Largest allowed ratio between the densest and the sparsest triangle of a part. */
#define DENSITY_SPREAD_LIMIT 1.5f

/**
 * The golden texel density of the housing: UV area over surface area of every triangle. A segment is 1 / 8 of the
 * u range by 1 / 2 of the v range, so 0.0625 of UV area over a chord of 2 * 10 * sin(pi / 8) = 7.6537 by a row of 3,
 * 22.961 of surface area, is 0.002722.
 */
#define GOLDEN_DENSITY 0.002722f

/**
 * Measures the texel density of one triangle: UV area over surface area.
 * @param a First vertex.
 * @param b Second vertex.
 * @param c Third vertex.
 * @return The density, or a negative value for a triangle with no surface area.
 */
static float triangle_density(const HousingVertex *a, const HousingVertex *b, const HousingVertex *c) {
    const float e1[3] = {b->x - a->x, b->y - a->y, b->z - a->z};
    const float e2[3] = {c->x - a->x, c->y - a->y, c->z - a->z};
    const float cx = e1[1] * e2[2] - e1[2] * e2[1];
    const float cy = e1[2] * e2[0] - e1[0] * e2[2];
    const float cz = e1[0] * e2[1] - e1[1] * e2[0];
    const float area3 = 0.5f * sqrtf(cx * cx + cy * cy + cz * cz);
    const float area2 = 0.5f * fabsf((b->u - a->u) * (c->v - a->v) - (c->u - a->u) * (b->v - a->v));
    return area3 > 1e-6f ? area2 / area3 : -1.0f;
}

/**
 * Checks the texel density of a triangle list: every density within the spread limit and the mean on the golden value.
 * @param vertices Vertices of the part.
 * @param indices Triangle list.
 * @param count Number of indices.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return 1 when the part maps cleanly, 0 otherwise.
 */
static int density_check(const HousingVertex *vertices, const uint16_t *indices, unsigned count, char *why, size_t capacity) {
    float lowest = 1e30f, highest = 0.0f, sum = 0.0f;
    unsigned measured = 0;
    for (unsigned i = 0; i + 2 < count; i += 3) {
        const float d = triangle_density(&vertices[indices[i]], &vertices[indices[i + 1]], &vertices[indices[i + 2]]);
        /* Every comparison with NaN is false, so a non-finite density would pass the checks below. */
        if (!isfinite(d) || d < 0.0f) {
            Com_Text(why, capacity, "triangle %u has no finite density", i / 3);
            return 0;
        }
        lowest = fminf(lowest, d);
        highest = fmaxf(highest, d);
        sum += d;
        ++measured;
    }
    if (measured == 0) {
        Com_Text(why, capacity, "the triangle list is empty");
        return 0;
    }
    if (lowest <= 0.0f || highest / lowest > DENSITY_SPREAD_LIMIT) {
        Com_Text(why, capacity, "texel density spread %.3f to %.3f exceeds %.2f", lowest, highest, DENSITY_SPREAD_LIMIT);
        return 0;
    }
    const float mean = sum / (float)measured;
    if (fabsf(mean - GOLDEN_DENSITY) > GOLDEN_DENSITY * 0.02f) {
        Com_Text(why, capacity, "mean density %.5f is not the golden %.5f", mean, GOLDEN_DENSITY);
        return 0;
    }
    return 1;
}

/**
 * Builds the housing fixture: a ring of quads around an axis, ROWS rows of RING segments, with the first and the last
 * position of a row as two vertices so the seam carries two UVs, as the imported model does.
 * @param vertices Receives (RING + 1) * ROWS vertices.
 * @param indices Receives the triangle list.
 * @param merged True to merge the seam into one vertex that keeps the last UV, the cartridge bug.
 * @return The number of indices written.
 */
static unsigned build_housing(HousingVertex *vertices, uint16_t *indices, int merged) {
    const float radius = 10.0f, height = 6.0f, pi = 3.14159265f;
    for (int r = 0; r < ROWS; ++r) {
        for (int k = 0; k <= RING; ++k) {
            const float angle = 2.0f * pi * (float)k / (float)RING;
            HousingVertex *v = &vertices[r * (RING + 1) + k];
            v->x = radius * cosf(angle);
            v->y = radius * sinf(angle);
            v->z = height * (float)r / (float)(ROWS - 1);
            v->u = (float)k / (float)RING;
            v->v = (float)r / (float)(ROWS - 1);
        }
    }
    unsigned n = 0;
    for (int r = 0; r + 1 < ROWS; ++r) {
        for (int k = 0; k < RING; ++k) {
            const uint16_t a = (uint16_t)(r * (RING + 1) + k), b = (uint16_t)(a + 1);
            const uint16_t c = (uint16_t)((r + 1) * (RING + 1) + k), d = (uint16_t)(c + 1);
            uint16_t last_b = b, last_d = d;
            if (merged && k == RING - 1) {
                last_b = (uint16_t)(r * (RING + 1));
                last_d = (uint16_t)((r + 1) * (RING + 1));
                vertices[last_b].u = vertices[b].u;
                vertices[last_d].u = vertices[d].u;
            }
            indices[n++] = a;
            indices[n++] = last_b;
            indices[n++] = c;
            indices[n++] = last_b;
            indices[n++] = last_d;
            indices[n++] = c;
        }
    }
    return n;
}

/**
 * Runs the golden checks: the split housing maps cleanly and the seam merged housing is refused.
 * @return 0 when both hold, 1 otherwise.
 */
int main(void) {
    HousingVertex vertices[(RING + 1) * ROWS];
    uint16_t indices[MAX_TRIANGLES * 3];
    char why[160];
    int failed = 0;

    unsigned count = build_housing(vertices, indices, 0);
    if (!density_check(vertices, indices, count, why, sizeof why)) {
        (void)fprintf(stderr, "split housing refused: %s\n", why);
        failed = 1;
    }
    count = build_housing(vertices, indices, 1);
    if (density_check(vertices, indices, count, why, sizeof why)) {
        (void)fprintf(stderr, "seam merged housing was accepted, the measure cannot see the skew\n");
        failed = 1;
    }
    if (!failed)
        puts("minigun uv golden: ok");
    return failed;
}

#endif
