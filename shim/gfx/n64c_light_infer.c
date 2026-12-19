/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Static light fixture inference and vertex de-baking (n64c_light_infer.h). */
#include "n64c_light_infer.h"
#include "n64c_lights.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Positions fold into fixed point at 1/16 of a world unit, so a cell's sums are integers and add in any order. */
#define POS_SCALE 16.0f
#define POS_LIMIT 1000000.0f

typedef struct Cell {
    int used;
    int kind;
    int32_t key[3];
    int count;
    int64_t weight;
    int64_t pos[3]; /* weight times the fixed point position */
    int64_t rgb[3]; /* weight times the baked colour */
    int32_t lo[3], hi[3];
} Cell;

typedef struct Candidate {
    N64cLightFixture fixture;
    int32_t key[3];
} Candidate;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void n64c_infer_config_default(N64cInferConfig *cfg)
{
    memset(cfg, 0, sizeof *cfg);
    cfg->cell = N64C_INFER_CELL_DEFAULT;
    cfg->peak_luma = N64C_INFER_PEAK_LUMA_DEFAULT;
    cfg->min_peak_vertices = 2;
    cfg->min_emissive_vertices = 3;
    cfg->min_sky_vertices = 3;
    cfg->sky_rgb[0] = 150;
    cfg->sky_rgb[1] = 180;
    cfg->sky_rgb[2] = 255;
    cfg->ao_floor = N64C_INFER_AO_FLOOR_DEFAULT;
    cfg->strength = N64C_INFER_STRENGTH_DEFAULT;
}

int n64c_infer_luma(const uint8_t rgb[3])
{
    return (54 * rgb[0] + 183 * rgb[1] + 19 * rgb[2] + 128) >> 8;
}

static int32_t quantize(float v)
{
    return (int32_t)lroundf(clampf(v, -POS_LIMIT, POS_LIMIT) * POS_SCALE);
}

static int32_t cell_of(float v, float cell)
{
    return (int32_t)floorf(clampf(v, -POS_LIMIT, POS_LIMIT) / cell);
}

static uint32_t hash_cell(int kind, const int32_t key[3])
{
    uint32_t h = (uint32_t)key[0] * 73856093u ^ (uint32_t)key[1] * 19349663u ^ (uint32_t)key[2] * 83492791u;
    h ^= (uint32_t)(kind + 1) * 2654435761u;
    return h ^ (h >> 15);
}

static Cell *find_cell(Cell *table, int kind, const int32_t key[3])
{
    uint32_t slot = hash_cell(kind, key) & (N64C_INFER_TABLE_SLOTS - 1);
    for (int probe = 0; probe < N64C_INFER_TABLE_SLOTS; ++probe) {
        Cell *cell = &table[slot];
        if (!cell->used) {
            memset(cell, 0, sizeof *cell);
            cell->used = 1;
            cell->kind = kind;
            memcpy(cell->key, key, sizeof cell->key);
            for (int a = 0; a < 3; ++a) { cell->lo[a] = INT32_MAX; cell->hi[a] = INT32_MIN; }
            return cell;
        }
        if (cell->kind == kind && !memcmp(cell->key, key, sizeof cell->key)) return cell;
        slot = (slot + 1) & (N64C_INFER_TABLE_SLOTS - 1);
    }
    return NULL; /* the table is full: this cell is set aside */
}

static int clamp_weight(int64_t w) { return w > INT_MAX ? INT_MAX : (int)w; }

static int compare_candidates(const void *pa, const void *pb)
{
    const Candidate *a = pa, *b = pb;
    if (a->fixture.kind != b->fixture.kind) return a->fixture.kind < b->fixture.kind ? -1 : 1;
    if (a->fixture.weight != b->fixture.weight) return a->fixture.weight > b->fixture.weight ? -1 : 1;
    for (int i = 0; i < 3; ++i)
        if (a->key[i] != b->key[i]) return a->key[i] < b->key[i] ? -1 : 1;
    return 0;
}

static void fold_vertex(Cell *table, const N64cInferVertex *v, const N64cInferConfig *cfg)
{
    int kind, weight;
    const int luma = n64c_infer_luma(v->rgb);
    if (v->flags & N64C_INFER_VERTEX_SKY) {
        kind = N64C_FIXTURE_SKY;
        weight = 1;
    } else if (v->flags & N64C_INFER_VERTEX_EMISSIVE) {
        kind = N64C_FIXTURE_EMISSIVE;
        weight = luma > 0 ? luma : 1;
    } else if (luma >= cfg->peak_luma) {
        kind = N64C_FIXTURE_PEAK;
        weight = luma - cfg->peak_luma + 1;
    } else {
        return;
    }
    const int32_t key[3] = {cell_of(v->pos[0], cfg->cell), cell_of(v->pos[1], cfg->cell), cell_of(v->pos[2], cfg->cell)};
    Cell *cell = find_cell(table, kind, key);
    if (!cell) return;
    cell->count++;
    cell->weight += weight;
    for (int a = 0; a < 3; ++a) {
        const int32_t q = quantize(v->pos[a]);
        cell->pos[a] += (int64_t)q * weight;
        cell->rgb[a] += (int64_t)v->rgb[a] * weight;
        if (q < cell->lo[a]) cell->lo[a] = q;
        if (q > cell->hi[a]) cell->hi[a] = q;
    }
}

static int cell_min_count(int kind, const N64cInferConfig *cfg)
{
    switch (kind) {
    case N64C_FIXTURE_PEAK: return cfg->min_peak_vertices;
    case N64C_FIXTURE_EMISSIVE: return cfg->min_emissive_vertices;
    default: return cfg->min_sky_vertices;
    }
}

static void cell_fixture(const Cell *cell, const N64cInferConfig *cfg, Candidate *out)
{
    N64cLightFixture *f = &out->fixture;
    memset(out, 0, sizeof *out);
    f->kind = cell->kind;
    f->weight = clamp_weight(cell->weight);
    memcpy(out->key, cell->key, sizeof out->key);
    float extent = 0.0f;
    for (int a = 0; a < 3; ++a) {
        f->pos[a] = (float)((double)cell->pos[a] / (double)cell->weight) / POS_SCALE;
        const float half = (float)(cell->hi[a] - cell->lo[a]) / POS_SCALE * 0.5f;
        if (half > extent) extent = half;
    }
    f->radius = clampf(cfg->cell + extent * 2.0f, N64C_LIGHT_RADIUS_MIN, N64C_LIGHT_RADIUS_MAX);
    if (cell->kind == N64C_FIXTURE_SKY) {
        for (int a = 0; a < 3; ++a) f->color[a] = (float)cfg->sky_rgb[a] / 255.0f;
        f->intensity = 0.35f;
        return;
    }
    uint8_t mean[3];
    for (int a = 0; a < 3; ++a) {
        const int64_t m = cell->rgb[a] / cell->weight;
        mean[a] = (uint8_t)(m > 255 ? 255 : m);
        f->color[a] = (float)mean[a] / 255.0f;
    }
    const float level = clampf((float)n64c_infer_luma(mean) / 255.0f, 0.25f, 1.0f);
    f->intensity = level * (cell->kind == N64C_FIXTURE_EMISSIVE ? 1.0f : 0.8f);
}

int n64c_infer_fixtures(const N64cInferVertex *vertices, size_t count, const N64cLavaCluster *lava, int lava_count,
                        const N64cInferConfig *cfg, N64cLightFixture *out, int capacity)
{
    if (!out || capacity <= 0 || !cfg || !(cfg->cell > 0.0f)) return 0;
    if (capacity > N64C_INFER_MAX_FIXTURES) capacity = N64C_INFER_MAX_FIXTURES;

    /* One scratch block, off the stack (a level loads on a guest thread whose stack is small), freed before return. */
    Cell *table = calloc(N64C_INFER_TABLE_SLOTS, sizeof *table);
    Candidate *candidates = malloc((N64C_INFER_TABLE_SLOTS + N64C_LAVA_MAX_CLUSTERS) * sizeof *candidates);
    int candidate_count = 0;
    if (!table || !candidates) {
        free(table);
        free(candidates);
        return 0;
    }
    for (size_t i = 0; vertices && i < count; ++i) fold_vertex(table, &vertices[i], cfg);
    for (int s = 0; s < N64C_INFER_TABLE_SLOTS; ++s) {
        const Cell *cell = &table[s];
        if (cell->used && cell->count >= cell_min_count(cell->kind, cfg) && cell->weight > 0)
            cell_fixture(cell, cfg, &candidates[candidate_count++]);
    }
    for (int i = 0; lava && i < lava_count && i < N64C_LAVA_MAX_CLUSTERS; ++i) {
        N64cLavaLight light;
        Candidate *c = &candidates[candidate_count++];
        memset(c, 0, sizeof *c);
        n64c_lava_light(&lava[i], i, 0.0f, &light);
        c->fixture.kind = N64C_FIXTURE_LAVA;
        memcpy(c->fixture.pos, light.pos, sizeof light.pos);
        memcpy(c->fixture.color, light.color, sizeof light.color);
        c->fixture.radius = light.radius;
        c->fixture.intensity = light.intensity;
        c->fixture.weight = clamp_weight((int64_t)lava[i].area);
        for (int a = 0; a < 3; ++a) c->key[a] = quantize(light.pos[a]);
    }
    qsort(candidates, (size_t)candidate_count, sizeof candidates[0], compare_candidates);

    int written = 0, of_kind = 0, kind = -1;
    for (int i = 0; i < candidate_count && written < capacity; ++i) {
        if (candidates[i].fixture.kind != kind) { kind = candidates[i].fixture.kind; of_kind = 0; }
        if (of_kind++ >= N64C_INFER_KIND_CAP) continue;
        out[written++] = candidates[i].fixture;
    }
    free(table);
    free(candidates);
    return written;
}

void n64c_debake_rgb(const float pos[3], uint8_t rgb[3], const N64cLightFixture *fixtures, int fixture_count,
                     const N64cInferConfig *cfg)
{
    float glow[3] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; fixtures && i < fixture_count; ++i) {
        const N64cLightFixture *f = &fixtures[i];
        const float dx = pos[0] - f->pos[0], dy = pos[1] - f->pos[1], dz = pos[2] - f->pos[2];
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (!(f->radius > 0.0f) || d2 >= f->radius * f->radius) continue;
        const float t = 1.0f - sqrtf(d2) / f->radius;
        const float share = t * t * f->intensity;
        for (int a = 0; a < 3; ++a) glow[a] += share * f->color[a];
    }
    const float strength = clampf(cfg->strength, 0.0f, 1.0f);
    const int ao_floor = cfg->ao_floor < 0 ? 0 : (cfg->ao_floor > 255 ? 255 : cfg->ao_floor);
    for (int a = 0; a < 3; ++a) {
        const int baked = rgb[a];
        const int floor_value = baked < ao_floor ? baked : ao_floor;
        int removed = (int)lroundf(clampf(glow[a], 0.0f, 1.0f) * strength * 255.0f);
        if (removed > baked - floor_value) removed = baked - floor_value;
        rgb[a] = (uint8_t)(baked - removed);
    }
}

void n64c_debake_vertices(N64cInferVertex *vertices, size_t count, const N64cLightFixture *fixtures, int fixture_count,
                          const N64cInferConfig *cfg)
{
    if (!vertices || !cfg) return;
    for (size_t i = 0; i < count; ++i)
        n64c_debake_rgb(vertices[i].pos, vertices[i].rgb, fixtures, fixture_count, cfg);
}
