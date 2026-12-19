/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: static light fixture inference and de-baking. Pure functions on small fixed inputs, so the whole file runs
 * well under 100 ms (the last test measures it). */
#include "../gfx/n64c_light_infer.h"
#include "../gfx/n64c_lava_lights.h"
#include "../gfx/n64c_lights.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

static N64cInferVertex vert(float x, float y, float z, int r, int g, int b, unsigned flags)
{
    N64cInferVertex v;
    memset(&v, 0, sizeof v);
    v.pos[0] = x; v.pos[1] = y; v.pos[2] = z;
    v.rgb[0] = (uint8_t)r; v.rgb[1] = (uint8_t)g; v.rgb[2] = (uint8_t)b;
    v.flags = (uint8_t)flags;
    return v;
}

static int count_kind(const N64cLightFixture *f, int n, int kind)
{
    int c = 0;
    for (int i = 0; i < n; ++i) c += f[i].kind == kind;
    return c;
}

static void test_bright_peak_needs_a_cluster(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    const N64cInferVertex v[] = {
        vert(10, 10, 10, 250, 240, 200, 0), vert(12, 10, 10, 250, 240, 200, 0), vert(11, 12, 10, 250, 240, 200, 0),
        vert(1000, 0, 0, 255, 255, 255, 0), /* a stray bright vertex alone is no fixture */
        vert(20, 10, 10, 60, 60, 60, 0),    /* dark vertices are no peak */
    };
    N64cLightFixture out[N64C_INFER_MAX_FIXTURES];
    const int n = n64c_infer_fixtures(v, 5, NULL, 0, &cfg, out, N64C_INFER_MAX_FIXTURES);
    CHECK(n == 1);
    CHECK(out[0].kind == N64C_FIXTURE_PEAK);
    CHECK(fabsf(out[0].pos[0] - 11.0f) < 0.1f && fabsf(out[0].pos[1] - 10.6667f) < 0.1f && fabsf(out[0].pos[2] - 10.0f) < 0.1f);
    CHECK(out[0].color[0] > out[0].color[2]); /* warm: the baked colour carries over */
    CHECK(out[0].radius >= N64C_LIGHT_RADIUS_MIN && out[0].radius <= N64C_LIGHT_RADIUS_MAX);
    CHECK(out[0].intensity > 0.0f && out[0].intensity <= 1.0f);
}

static void test_emissive_sky_and_lava(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    const N64cInferVertex v[] = {
        vert(300, 5, 0, 40, 40, 40, N64C_INFER_VERTEX_EMISSIVE), vert(310, 5, 0, 40, 40, 40, N64C_INFER_VERTEX_EMISSIVE),
        vert(300, 15, 0, 40, 40, 40, N64C_INFER_VERTEX_EMISSIVE), /* emissive even when dark */
        vert(-500, 400, 0, 30, 30, 30, N64C_INFER_VERTEX_SKY), vert(-490, 400, 0, 30, 30, 30, N64C_INFER_VERTEX_SKY),
        vert(-500, 400, 10, 30, 30, 30, N64C_INFER_VERTEX_SKY),
    };
    const N64cLavaCluster lava = {{500.0f, -20.0f, 500.0f}, 4000.0f, 200.0f};
    N64cLightFixture out[N64C_INFER_MAX_FIXTURES];
    const int n = n64c_infer_fixtures(v, 6, &lava, 1, &cfg, out, N64C_INFER_MAX_FIXTURES);
    CHECK(n == 3);
    /* Ordered by kind: lava, emissive, sky. */
    CHECK(out[0].kind == N64C_FIXTURE_LAVA && out[1].kind == N64C_FIXTURE_EMISSIVE && out[2].kind == N64C_FIXTURE_SKY);
    CHECK(out[0].color[0] > out[0].color[1] && out[0].color[1] > out[0].color[2]);
    CHECK(fabsf(out[0].pos[0] - 500.0f) < 1e-3f && fabsf(out[0].pos[2] - 500.0f) < 1e-3f && out[0].pos[1] > -20.0f);
    CHECK(fabsf(out[2].color[2] - 1.0f) < 1e-3f && fabsf(out[2].intensity - 0.35f) < 1e-3f);
}

static void test_order_independent_and_repeatable(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    N64cInferVertex v[48], r[48];
    for (int i = 0; i < 48; ++i) {
        v[i] = vert((float)(i % 8) * 37.5f - 120.0f, (float)(i / 8) * 11.0f, (float)((i * 7) % 13) * 5.0f,
                    (i % 3) ? 230 : 120, 220, 100 + i, (i % 11 == 0) ? N64C_INFER_VERTEX_EMISSIVE : 0);
    }
    for (int i = 0; i < 48; ++i) r[i] = v[47 - i];
    N64cLightFixture a[N64C_INFER_MAX_FIXTURES], b[N64C_INFER_MAX_FIXTURES], c[N64C_INFER_MAX_FIXTURES];
    const int na = n64c_infer_fixtures(v, 48, NULL, 0, &cfg, a, N64C_INFER_MAX_FIXTURES);
    const int nb = n64c_infer_fixtures(r, 48, NULL, 0, &cfg, b, N64C_INFER_MAX_FIXTURES);
    const int nc = n64c_infer_fixtures(v, 48, NULL, 0, &cfg, c, N64C_INFER_MAX_FIXTURES);
    CHECK(na > 0 && na == nb && na == nc);
    CHECK(!memcmp(a, c, (size_t)na * sizeof a[0]));
    /* Reversing the vertices moves no fixture and changes no number. */
    for (int i = 0; i < na && i < nb; ++i) {
        CHECK(a[i].kind == b[i].kind && a[i].weight == b[i].weight);
        CHECK(a[i].pos[0] == b[i].pos[0] && a[i].pos[1] == b[i].pos[1] && a[i].pos[2] == b[i].pos[2]);
    }
}

static void test_caps(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    N64cInferVertex v[80];
    for (int cell = 0; cell < 40; ++cell) { /* forty bright cells of two vertices */
        v[cell * 2] = vert((float)cell * 200.0f, 0, 0, 255, 255, 255, 0);
        v[cell * 2 + 1] = vert((float)cell * 200.0f + 1.0f, 0, 0, 255, 255, 255, 0);
    }
    N64cLightFixture out[N64C_INFER_MAX_FIXTURES];
    int n = n64c_infer_fixtures(v, 80, NULL, 0, &cfg, out, N64C_INFER_MAX_FIXTURES);
    CHECK(n == N64C_INFER_KIND_CAP && count_kind(out, n, N64C_FIXTURE_PEAK) == N64C_INFER_KIND_CAP);
    n = n64c_infer_fixtures(v, 80, NULL, 0, &cfg, out, 3);
    CHECK(n == 3);
    CHECK(n64c_infer_fixtures(v, 80, NULL, 0, &cfg, out, 0) == 0);
    CHECK(n64c_infer_fixtures(NULL, 0, NULL, 0, &cfg, out, 8) == 0);
}

static void test_debake_keeps_the_ao_floor(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    N64cLightFixture lamp;
    memset(&lamp, 0, sizeof lamp);
    lamp.kind = N64C_FIXTURE_PEAK;
    lamp.pos[0] = 100.0f; lamp.pos[1] = 50.0f; lamp.pos[2] = 0.0f;
    lamp.radius = 100.0f;
    lamp.color[0] = 1.0f; lamp.color[1] = 0.9f; lamp.color[2] = 0.7f;
    lamp.intensity = 1.0f;

    /* A bright vertex at the lamp loses its glow but never goes under the AO floor. */
    uint8_t bright[3] = {250, 240, 200};
    n64c_debake_rgb(lamp.pos, bright, &lamp, 1, &cfg);
    for (int a = 0; a < 3; ++a) CHECK(bright[a] >= cfg.ao_floor);
    CHECK(bright[0] < 250 && bright[1] < 240 && bright[2] < 200);

    /* A vertex the artist shaded dark (occlusion) is below the floor and stays as it was. */
    uint8_t shaded[3] = {50, 40, 30};
    float near_lamp[3] = {110.0f, 50.0f, 0.0f};
    n64c_debake_rgb(near_lamp, shaded, &lamp, 1, &cfg);
    CHECK(shaded[0] == 50 && shaded[1] == 40 && shaded[2] == 30);

    /* Outside the fixture's radius nothing changes. */
    uint8_t far_vertex[3] = {250, 240, 200};
    float far_pos[3] = {900.0f, 50.0f, 0.0f};
    n64c_debake_rgb(far_pos, far_vertex, &lamp, 1, &cfg);
    CHECK(far_vertex[0] == 250 && far_vertex[1] == 240 && far_vertex[2] == 200);

    /* More distance, less taken back. De-baking never brightens. */
    uint8_t at_edge[3] = {250, 250, 250}, at_mid[3] = {250, 250, 250};
    float edge[3] = {185.0f, 50.0f, 0.0f}, mid[3] = {150.0f, 50.0f, 0.0f};
    n64c_debake_rgb(edge, at_edge, &lamp, 1, &cfg);
    n64c_debake_rgb(mid, at_mid, &lamp, 1, &cfg);
    CHECK(at_edge[0] >= at_mid[0] && at_edge[0] <= 250 && at_mid[0] <= 250);

    /* Strength zero is a no-op, and a floor of 255 keeps every vertex whole. */
    uint8_t whole[3] = {250, 240, 200};
    N64cInferConfig off = cfg;
    off.strength = 0.0f;
    n64c_debake_rgb(lamp.pos, whole, &lamp, 1, &off);
    CHECK(whole[0] == 250 && whole[1] == 240 && whole[2] == 200);
    off = cfg;
    off.ao_floor = 255;
    n64c_debake_rgb(lamp.pos, whole, &lamp, 1, &off);
    CHECK(whole[0] == 250 && whole[1] == 240 && whole[2] == 200);
}

static void test_debake_vertices_in_bulk(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    N64cInferVertex v[] = {
        vert(10, 10, 10, 250, 240, 200, 0), vert(12, 10, 10, 250, 240, 200, 0), vert(11, 12, 10, 250, 240, 200, 0),
        vert(14, 10, 10, 70, 70, 70, 0),
    };
    N64cLightFixture out[N64C_INFER_MAX_FIXTURES];
    const int n = n64c_infer_fixtures(v, 4, NULL, 0, &cfg, out, N64C_INFER_MAX_FIXTURES);
    CHECK(n == 1);
    n64c_debake_vertices(v, 4, out, n, &cfg);
    CHECK(v[0].rgb[0] < 250 && v[0].rgb[0] >= cfg.ao_floor);
    CHECK(v[3].rgb[0] == 70); /* under the floor */
    /* The peak is gone: inferring again from the de-baked vertices finds no bright peak. */
    CHECK(n64c_infer_fixtures(v, 4, NULL, 0, &cfg, out, N64C_INFER_MAX_FIXTURES) == 0);
}

static void test_fast_on_a_large_level(void)
{
    N64cInferConfig cfg;
    n64c_infer_config_default(&cfg);
    enum { COUNT = 4000 };
    static N64cInferVertex v[COUNT];
    for (int i = 0; i < COUNT; ++i) {
        const int level = (i % 100 < 20) ? 255 : 90; /* a bright white block, grey elsewhere */
        v[i] = vert((float)(i % 100) * 13.0f, (float)(i / 100) * 9.0f, (float)(i % 7) * 20.0f, level, level, level, 0);
    }
    N64cLightFixture out[N64C_INFER_MAX_FIXTURES];
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    const int n = n64c_infer_fixtures(v, COUNT, NULL, 0, &cfg, out, N64C_INFER_MAX_FIXTURES);
    n64c_debake_vertices(v, COUNT, out, n, &cfg);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    const double ms = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    CHECK(n > 0 && n <= N64C_INFER_MAX_FIXTURES);
    CHECK(ms < 100.0);
}

int main(void)
{
    test_bright_peak_needs_a_cluster();
    test_emissive_sky_and_lava();
    test_order_independent_and_repeatable();
    test_caps();
    test_debake_keeps_the_ao_floor();
    test_debake_vertices_in_bulk();
    test_fast_on_a_large_level();
    if (failures) {
        fprintf(stderr, "test_light_infer: %d failure(s)\n", failures);
        return 1;
    }
    puts("test_light_infer: ok");
    return 0;
}
