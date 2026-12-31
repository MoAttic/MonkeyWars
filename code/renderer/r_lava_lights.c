/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The red glow of lava, as a few dynamic lights near the camera (r_lava_lights.h). */
#include "r_lava_lights.h"

#include "r_lights.h"
#include "sys/sys_public.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

/* The art of the glow: a deep volcanic crimson, broad and soft, wrapping round pillars and up walls. */
static const float k_lava_color[3] = {1.00f, 0.17f, 0.04f};
#define LAVA_FALLOFF 1.55f
#define LAVA_WRAP 0.46f
#define LAVA_SPEC 0.30f
/* Reach past the lava's own bounds, then the span the radius stays in (before the sidecar boost). */
#define LAVA_REACH 230.0f
#define LAVA_RADIUS_MIN 260.0f
#define LAVA_RADIUS_MAX 820.0f
/* Intensity grows with the lava's area in quarter cells, slowly, and stays tasteful. */
#define LAVA_INTENSITY_BASE 0.62f
#define LAVA_INTENSITY_GROWTH 0.20f
#define LAVA_INTENSITY_MAX 1.30f
/* The breathing: the intensity stays within this fraction of its mean. */
#define LAVA_BREATH 0.10f
/* A vertex farther out than this is broken geometry: its area would leave the range of a float and its cell that of an
 * int. */
#define LAVA_COORD_MAX 1.0e7f
/* The breathing clock wraps once a day, well inside float precision. */
#define LAVA_DAY_SECONDS 86400.0

typedef struct LavaAccum {
    int cell[3];
    float weighted[3]; /* sum of centroid x area */
    float area;
    float lo[3];
    float hi[3];
} LavaAccum;

static LavaAccum g_accum[R_LAVA_MAX_CLUSTERS];
static R_LavaCluster g_clusters[R_LAVA_MAX_CLUSTERS];
static short g_hash[R_LAVA_HASH_SLOTS]; /* cluster index + 1, 0 free */
static int g_count;
static int g_scanned;
static int g_merged;
static unsigned g_key;
static int g_have_key;

void R_LavaReset(void)
{
    memset(g_hash, 0, sizeof g_hash);
    g_count = 0;
    g_scanned = 0;
    g_merged = 0;
    g_key = 0u;
    g_have_key = 0;
}

int R_LavaNeedsScan(unsigned key)
{
    return !g_have_key || g_key != key;
}

void R_LavaScanBegin(unsigned key)
{
    R_LavaReset();
    g_key = key;
    g_have_key = 1;
}

static unsigned cell_hash(const int cell[3])
{
    unsigned h = (unsigned)cell[0] * 73856093u ^ (unsigned)cell[1] * 19349663u ^ (unsigned)cell[2] * 83492791u;
    return h & (R_LAVA_HASH_SLOTS - 1u);
}

static void accum_add(LavaAccum *acc, const float centroid[3], float area, const float lo[3], const float hi[3])
{
    for (int k = 0; k < 3; ++k) {
        acc->weighted[k] += centroid[k] * area;
        if (lo[k] < acc->lo[k]) acc->lo[k] = lo[k];
        if (hi[k] > acc->hi[k]) acc->hi[k] = hi[k];
    }
    acc->area += area;
}

/* The cluster of a full table nearest the polygon: one pass over at most R_LAVA_MAX_CLUSTERS clusters. */
static int nearest_cluster(const float centroid[3])
{
    int best = 0;
    float best_d2 = INFINITY;
    for (int i = 0; i < g_count; ++i) {
        const LavaAccum *acc = &g_accum[i];
        float d2 = 0.0f;
        for (int k = 0; k < 3; ++k) {
            const float c = acc->area > 0.0f ? acc->weighted[k] / acc->area : 0.0f;
            const float d = c - centroid[k];
            d2 += d * d;
        }
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

/* Written so a NaN fails the comparison. */
static bool coord_ok(float value) { return fabsf(value) <= LAVA_COORD_MAX; }

void R_LavaAddTriangle(const float a[3], const float b[3], const float c[3])
{
    if (!a || !b || !c)
        return;
    for (int k = 0; k < 3; ++k)
        if (!coord_ok(a[k]) || !coord_ok(b[k]) || !coord_ok(c[k]))
            return;
    const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
    const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
    const float cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
    const float area = 0.5f * sqrtf(cx * cx + cy * cy + cz * cz);
    if (!(area >= R_LAVA_MIN_AREA))
        return;
    float centroid[3], lo[3], hi[3];
    int cell[3];
    for (int k = 0; k < 3; ++k) {
        centroid[k] = (a[k] + b[k] + c[k]) * (1.0f / 3.0f);
        lo[k] = fminf(a[k], fminf(b[k], c[k]));
        hi[k] = fmaxf(a[k], fmaxf(b[k], c[k]));
        cell[k] = (int)(floorf(centroid[k] / R_LAVA_CELL));
    }
    ++g_scanned;

    unsigned slot = cell_hash(cell);
    for (int probe = 0; probe < R_LAVA_HASH_SLOTS; ++probe) {
        const int held = g_hash[slot];
        if (held == 0)
            break;
        LavaAccum *acc = &g_accum[held - 1];
        if (memcmp(acc->cell, cell, sizeof cell) == 0) {
            accum_add(acc, centroid, area, lo, hi);
            return;
        }
        slot = (slot + 1u) & (R_LAVA_HASH_SLOTS - 1u);
    }
    if (g_count < R_LAVA_MAX_CLUSTERS) {
        LavaAccum *acc = &g_accum[g_count];
        memset(acc, 0, sizeof *acc);
        memcpy(acc->cell, cell, sizeof cell);
        for (int k = 0; k < 3; ++k) {
            acc->lo[k] = lo[k];
            acc->hi[k] = hi[k];
        }
        accum_add(acc, centroid, area, lo, hi);
        g_hash[slot] = (short)(++g_count);
        return;
    }
    /* A full table: the lava still glows, from the nearest cluster. */
    accum_add(&g_accum[nearest_cluster(centroid)], centroid, area, lo, hi);
    ++g_merged;
}

void R_LavaScanEnd(void)
{
    for (int i = 0; i < g_count; ++i) {
        const LavaAccum *acc = &g_accum[i];
        R_LavaCluster *out = &g_clusters[i];
        float diag2 = 0.0f;
        for (int k = 0; k < 3; ++k) {
            out->pos[k] = acc->weighted[k] / acc->area;
            const float span = acc->hi[k] - acc->lo[k];
            diag2 += span * span;
        }
        out->area = acc->area;
        out->extent = 0.5f * sqrtf(diag2);
    }
}

const R_LavaCluster *R_LavaClusters(int *count)
{
    if (count) *count = g_count;
    return g_clusters;
}

int R_LavaScannedTriangles(void)
{
    return g_scanned;
}

int R_LavaMergedTriangles(void)
{
    return g_merged;
}

static float cluster_radius(const R_LavaCluster *c)
{
    const float r = c->extent + LAVA_REACH;
    if (r < LAVA_RADIUS_MIN)
        return LAVA_RADIUS_MIN;
    return r > LAVA_RADIUS_MAX ? LAVA_RADIUS_MAX : r;
}

int R_LavaSelect(float x, float y, float z, int out[R_LAVA_MAX_LIGHTS])
{
    float best_d[R_LAVA_MAX_LIGHTS] = {0};
    int n = 0;
    const bool seen_from = isfinite(x) && isfinite(y) && isfinite(z);
    if (!out || !seen_from)
        return 0;
    for (int i = 0; i < g_count; ++i) {
        const R_LavaCluster *c = &g_clusters[i];
        const float dx = c->pos[0] - x, dy = c->pos[1] + R_LAVA_LIFT - y, dz = c->pos[2] - z;
        const float edge = fmaxf(sqrtf(dx * dx + dy * dy + dz * dz) - c->extent, 0.0f);
        /* Out of the boosted reach of its own light, a cluster shows the camera nothing. */
        if (edge >= cluster_radius(c) * R_LIGHT_BOOST_RADIUS)
            continue;
        if (n == R_LAVA_MAX_LIGHTS && edge >= best_d[n - 1])
            continue;
        int at = n < R_LAVA_MAX_LIGHTS ? n++ : n - 1;
        while (at > 0 && best_d[at - 1] > edge) {
            best_d[at] = best_d[at - 1];
            out[at] = out[at - 1];
            --at;
        }
        best_d[at] = edge;
        out[at] = i;
    }
    return n;
}

void R_LavaClusterLight(const R_LavaCluster *cluster, int index, float t, R_LavaLight *out)
{
    if (!out)
        return;
    if (!cluster) {
        memset(out, 0, sizeof *out);
        return;
    }
    const float quarter_cell = R_LAVA_CELL * R_LAVA_CELL * 0.25f;
    const float area = cluster->area > 0.0f ? cluster->area : 0.0f;
    float intensity = LAVA_INTENSITY_BASE + LAVA_INTENSITY_GROWTH * log2f(1.0f + area / quarter_cell);
    if (intensity > LAVA_INTENSITY_MAX) intensity = LAVA_INTENSITY_MAX;
    /* Two slow waves out of step per cluster, so neighbouring pools never pulse together. */
    const float phase = (float)index * 2.399963f;
    const float tt = isfinite(t) ? fmodf(t, (float)LAVA_DAY_SECONDS) : 0.0f;
    const float wave = 0.6f * sinf(1.30f * tt + phase) + 0.4f * sinf(3.10f * tt + 2.0f * phase);
    out->pos[0] = cluster->pos[0];
    out->pos[1] = cluster->pos[1] + R_LAVA_LIFT;
    out->pos[2] = cluster->pos[2];
    out->radius = cluster_radius(cluster);
    out->color[0] = k_lava_color[0];
    out->color[1] = k_lava_color[1];
    out->color[2] = k_lava_color[2];
    out->intensity = intensity * (1.0f + LAVA_BREATH * wave);
    out->falloff = LAVA_FALLOFF;
    out->wrap = LAVA_WRAP;
    out->spec_scale = LAVA_SPEC;
    out->flags = R_LIGHT_LAVA;
}

int R_LavaEmit(float x, float y, float z, float t)
{
    int picked[R_LAVA_MAX_LIGHTS];
    if (g_count == 0 || !R_LightsPropsShine())
        return 0;
    const int n = R_LavaSelect(x, y, z, picked);
    for (int i = 0; i < n; ++i) {
        R_LavaLight l;
        R_LavaClusterLight(&g_clusters[picked[i]], picked[i], t, &l);
        R_LightsAddEx(l.pos[0], l.pos[1], l.pos[2], l.radius, l.color[0], l.color[1], l.color[2], l.intensity,
                           l.falloff, l.wrap, l.spec_scale, l.flags);
    }
    return n;
}

float R_LavaClock(void)
{
    static int started;
    static uint64_t start;
    const uint64_t now = Sys_Nanoseconds();
    if (!started) {
        start = now;
        started = 1;
    }
    /* Wrapped, so the waves stay smooth over a long session. */
    return (float)fmod((double)(now - start) * 1e-9, LAVA_DAY_SECONDS);
}
