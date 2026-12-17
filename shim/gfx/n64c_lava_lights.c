/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The red glow of lava, as a few dynamic lights near the camera (n64c_lava_lights.h). */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* clock_gettime */
#endif
#include "n64c_lava_lights.h"

#include "n64c_lights.h"

#include <math.h>
#include <string.h>
#include <time.h>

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

typedef struct LavaAccum {
    int cell[3];
    float weighted[3]; /* sum of centroid x area */
    float area;
    float lo[3];
    float hi[3];
} LavaAccum;

static LavaAccum g_accum[N64C_LAVA_MAX_CLUSTERS];
static N64cLavaCluster g_clusters[N64C_LAVA_MAX_CLUSTERS];
static short g_hash[N64C_LAVA_HASH_SLOTS]; /* cluster index + 1, 0 free */
static int g_count;
static int g_scanned;
static int g_merged;
static unsigned g_key;
static int g_have_key;

void n64c_lava_reset(void)
{
    memset(g_hash, 0, sizeof g_hash);
    g_count = 0;
    g_scanned = 0;
    g_merged = 0;
    g_key = 0u;
    g_have_key = 0;
}

int n64c_lava_needs_scan(unsigned key)
{
    return !g_have_key || g_key != key;
}

void n64c_lava_scan_begin(unsigned key)
{
    n64c_lava_reset();
    g_key = key;
    g_have_key = 1;
}

static unsigned cell_hash(const int cell[3])
{
    unsigned h = (unsigned)cell[0] * 73856093u ^ (unsigned)cell[1] * 19349663u ^ (unsigned)cell[2] * 83492791u;
    return h & (N64C_LAVA_HASH_SLOTS - 1);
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

/* The cluster of a full table nearest the polygon: one pass over at most N64C_LAVA_MAX_CLUSTERS clusters. */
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

void n64c_lava_add_triangle(const float a[3], const float b[3], const float c[3])
{
    if (!a || !b || !c)
        return;
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(a[k]) || !isfinite(b[k]) || !isfinite(c[k]))
            return;
    }
    const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
    const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
    const float cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
    const float area = 0.5f * sqrtf(cx * cx + cy * cy + cz * cz);
    if (!(area >= N64C_LAVA_MIN_AREA))
        return;
    float centroid[3], lo[3], hi[3];
    int cell[3];
    for (int k = 0; k < 3; ++k) {
        centroid[k] = (a[k] + b[k] + c[k]) * (1.0f / 3.0f);
        lo[k] = fminf(a[k], fminf(b[k], c[k]));
        hi[k] = fmaxf(a[k], fmaxf(b[k], c[k]));
        cell[k] = (int)floorf(centroid[k] / N64C_LAVA_CELL);
    }
    ++g_scanned;

    unsigned slot = cell_hash(cell);
    for (int probe = 0; probe < N64C_LAVA_HASH_SLOTS; ++probe) {
        const int held = g_hash[slot];
        if (held == 0)
            break;
        LavaAccum *acc = &g_accum[held - 1];
        if (acc->cell[0] == cell[0] && acc->cell[1] == cell[1] && acc->cell[2] == cell[2]) {
            accum_add(acc, centroid, area, lo, hi);
            return;
        }
        slot = (slot + 1u) & (N64C_LAVA_HASH_SLOTS - 1);
    }
    if (g_count < N64C_LAVA_MAX_CLUSTERS) {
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

void n64c_lava_scan_end(void)
{
    for (int i = 0; i < g_count; ++i) {
        const LavaAccum *acc = &g_accum[i];
        N64cLavaCluster *out = &g_clusters[i];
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

const N64cLavaCluster *n64c_lava_clusters(int *count)
{
    if (count) *count = g_count;
    return g_clusters;
}

int n64c_lava_scanned_triangles(void)
{
    return g_scanned;
}

int n64c_lava_merged_triangles(void)
{
    return g_merged;
}

static float cluster_radius(const N64cLavaCluster *c)
{
    const float r = c->extent + LAVA_REACH;
    return r < LAVA_RADIUS_MIN ? LAVA_RADIUS_MIN : (r > LAVA_RADIUS_MAX ? LAVA_RADIUS_MAX : r);
}

int n64c_lava_select(float x, float y, float z, int out[N64C_LAVA_MAX_LIGHTS])
{
    float best_d[N64C_LAVA_MAX_LIGHTS] = {0};
    int n = 0;
    if (!isfinite(x) || !isfinite(y) || !isfinite(z))
        return 0;
    for (int i = 0; i < g_count; ++i) {
        const N64cLavaCluster *c = &g_clusters[i];
        const float dx = c->pos[0] - x, dy = c->pos[1] + N64C_LAVA_LIFT - y, dz = c->pos[2] - z;
        const float edge = fmaxf(sqrtf(dx * dx + dy * dy + dz * dz) - c->extent, 0.0f);
        /* Out of the boosted reach of its own light, a cluster shows the camera nothing. */
        if (edge >= cluster_radius(c) * N64C_LIGHT_BOOST_RADIUS)
            continue;
        if (n == N64C_LAVA_MAX_LIGHTS && edge >= best_d[n - 1])
            continue;
        int at = n < N64C_LAVA_MAX_LIGHTS ? n++ : n - 1;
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

void n64c_lava_light(const N64cLavaCluster *cluster, int index, float t, N64cLavaLight *out)
{
    const float quarter_cell = N64C_LAVA_CELL * N64C_LAVA_CELL * 0.25f;
    float intensity = LAVA_INTENSITY_BASE + LAVA_INTENSITY_GROWTH * log2f(1.0f + cluster->area / quarter_cell);
    if (intensity > LAVA_INTENSITY_MAX) intensity = LAVA_INTENSITY_MAX;
    /* Two slow waves out of step per cluster, so neighbouring pools never pulse together. */
    const float phase = (float)index * 2.399963f;
    const float tt = isfinite(t) ? t : 0.0f;
    const float wave = 0.6f * sinf(1.30f * tt + phase) + 0.4f * sinf(3.10f * tt + 2.0f * phase);
    out->pos[0] = cluster->pos[0];
    out->pos[1] = cluster->pos[1] + N64C_LAVA_LIFT;
    out->pos[2] = cluster->pos[2];
    out->radius = cluster_radius(cluster);
    out->color[0] = k_lava_color[0];
    out->color[1] = k_lava_color[1];
    out->color[2] = k_lava_color[2];
    out->intensity = intensity * (1.0f + LAVA_BREATH * wave);
    out->falloff = LAVA_FALLOFF;
    out->wrap = LAVA_WRAP;
    out->spec_scale = LAVA_SPEC;
    out->flags = N64C_LIGHT_LAVA;
}

int n64c_lava_emit(float x, float y, float z, float t)
{
    int picked[N64C_LAVA_MAX_LIGHTS];
    if (g_count == 0 || !n64c_lights_enabled())
        return 0;
    const int n = n64c_lava_select(x, y, z, picked);
    for (int i = 0; i < n; ++i) {
        N64cLavaLight l;
        n64c_lava_light(&g_clusters[picked[i]], picked[i], t, &l);
        n64c_lights_add_ex(l.pos[0], l.pos[1], l.pos[2], l.radius, l.color[0], l.color[1], l.color[2], l.intensity,
                           l.falloff, l.wrap, l.spec_scale, l.flags);
    }
    return n;
}

float n64c_lava_clock(void)
{
    static int started;
    static struct timespec start;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (!started) {
        start = now;
        started = 1;
    }
    /* Wrap once a day, well inside float precision, so the waves stay smooth over a long session. */
    const double s = (double)(now.tv_sec - start.tv_sec) + (double)(now.tv_nsec - start.tv_nsec) * 1e-9;
    return (float)fmod(s, 86400.0);
}
