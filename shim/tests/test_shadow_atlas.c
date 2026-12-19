/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the Wave 2 shadow atlas plan, tile assignment and the one pass, against a fake backend. */
#include "../render/native_shadow_atlas.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

typedef struct Fake {
    int creates, destroys, begins, draws, ends, create_ok;
    int order_ok; /* begin before every draw, end after the last */
    int open;
    N64cShadowTile last_tile;
} Fake;

static bool fake_create(void *u, const N64cShadowAtlasPlan *plan) { Fake *f = u; (void)plan; f->creates++; return f->create_ok; }
static void fake_begin(void *u) { Fake *f = u; f->begins++; f->open = 1; }
static void fake_draw(void *u, const N64cShadowTile *t, const N64cDynamicLight *l, const N64cShadowCaster *c, int n)
{
    Fake *f = u;
    (void)l; (void)c; (void)n;
    f->draws++;
    f->order_ok &= f->open;
    f->last_tile = *t;
}
static void fake_end(void *u) { Fake *f = u; f->ends++; f->open = 0; }
static void fake_destroy(void *u) { Fake *f = u; f->destroys++; }

static const N64cShadowAtlasBackend k_fake = {"fake", fake_create, fake_begin, fake_draw, fake_end, fake_destroy};

static void shadowed_frame(N64cLightFrame *frame, int shadowed, int plain)
{
    memset(frame, 0, sizeof *frame);
    for (int i = 0; i < plain + shadowed; ++i) {
        frame->lights[i].radius = 100.0f;
        frame->lights[i].flags = i < plain ? N64C_LIGHT_WORLD : (N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW);
    }
    frame->count = plain + shadowed;
    frame->caster_count = 2;
}

static void test_plans(void)
{
    N64cShadowAtlasPlan off, low, med, high, wild;
    n64c_shadow_atlas_plan(N64C_SHADOW_OFF, &off);
    n64c_shadow_atlas_plan(N64C_SHADOW_LOW, &low);
    n64c_shadow_atlas_plan(N64C_SHADOW_MEDIUM, &med);
    n64c_shadow_atlas_plan(N64C_SHADOW_HIGH, &high);
    n64c_shadow_atlas_plan(99, &wild);
    CHECK(off.tile_size == 0 && off.atlas_size == 0 && off.max_tiles == 0);
    CHECK(low.tile_size < med.tile_size && med.tile_size < high.tile_size);
    CHECK(low.max_tiles < med.max_tiles && med.max_tiles < high.max_tiles);
    CHECK(low.atlas_size == low.tile_size * N64C_SHADOW_ATLAS_GRID && high.atlas_size == 4096);
    CHECK(high.max_tiles <= N64C_SHADOW_ATLAS_MAX_TILES);
    CHECK(wild.quality == N64C_SHADOW_HIGH && !memcmp(&wild, &high, sizeof wild));
}

static void test_assignment_is_inside_and_disjoint(void)
{
    N64cShadowAtlasPlan plan;
    N64cLightFrame frame;
    N64cShadowTile tiles[N64C_SHADOW_ATLAS_MAX_TILES];
    n64c_shadow_atlas_plan(N64C_SHADOW_HIGH, &plan);
    shadowed_frame(&frame, 12, 3);
    const int n = n64c_shadow_atlas_assign(&plan, &frame, tiles);
    CHECK(n == plan.max_tiles);
    for (int i = 0; i < n; ++i) {
        CHECK(tiles[i].light >= 3); /* a plain light never takes a tile */
        CHECK(tiles[i].x >= 0 && tiles[i].y >= 0 && tiles[i].x + tiles[i].size <= plan.atlas_size &&
              tiles[i].y + tiles[i].size <= plan.atlas_size);
        for (int j = 0; j < i; ++j)
            CHECK(tiles[i].x >= tiles[j].x + tiles[j].size || tiles[j].x >= tiles[i].x + tiles[i].size ||
                  tiles[i].y >= tiles[j].y + tiles[j].size || tiles[j].y >= tiles[i].y + tiles[i].size);
    }
    /* The lights come in the frame's rank order. */
    for (int i = 1; i < n; ++i) CHECK(tiles[i].light > tiles[i - 1].light);
}

static void test_one_pass(void)
{
    Fake fake = {.create_ok = 1, .order_ok = 1};
    N64cShadowAtlasState state;
    N64cShadowAtlasPlan plan;
    N64cLightFrame frame;
    memset(&state, 0, sizeof state);
    n64c_shadow_atlas_plan(N64C_SHADOW_MEDIUM, &plan);
    shadowed_frame(&frame, 3, 1);
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 3);
    CHECK(fake.creates == 1 && fake.begins == 1 && fake.ends == 1 && fake.draws == 3 && fake.order_ok);
    /* The next frame reuses the atlas: no second create. */
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 3);
    CHECK(fake.creates == 1 && fake.begins == 2 && fake.ends == 2 && fake.draws == 6);
    /* A frame with no shadow light calls nothing. */
    shadowed_frame(&frame, 0, 4);
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 0);
    CHECK(fake.begins == 2);
    /* A new quality builds a new atlas and frees the old one. */
    shadowed_frame(&frame, 2, 0);
    n64c_shadow_atlas_plan(N64C_SHADOW_LOW, &plan);
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 2);
    CHECK(fake.creates == 2 && fake.destroys == 1);
    /* Off gives the atlas back and draws nothing. */
    n64c_shadow_atlas_plan(N64C_SHADOW_OFF, &plan);
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 0);
    CHECK(fake.destroys == 2 && fake.begins == 3);
}

static void test_backend_that_cannot_create(void)
{
    Fake fake = {.create_ok = 0, .order_ok = 1};
    N64cShadowAtlasState state;
    N64cShadowAtlasPlan plan;
    N64cLightFrame frame;
    memset(&state, 0, sizeof state);
    n64c_shadow_atlas_plan(N64C_SHADOW_HIGH, &plan);
    shadowed_frame(&frame, 2, 0);
    CHECK(n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame) == 0);
    CHECK(fake.begins == 0 && fake.draws == 0);
    CHECK(n64c_shadow_atlas_run(NULL, &fake, &state, &plan, &frame) == 0);
}

static void test_ten_thousand_frames_cost_one_create(void)
{
    Fake fake = {.create_ok = 1, .order_ok = 1};
    N64cShadowAtlasState state;
    N64cShadowAtlasPlan plan;
    N64cLightFrame frame;
    memset(&state, 0, sizeof state);
    n64c_shadow_atlas_plan(N64C_SHADOW_HIGH, &plan);
    shadowed_frame(&frame, 4, 2);
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < 10000; ++i) n64c_shadow_atlas_run(&k_fake, &fake, &state, &plan, &frame);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    const double ms = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    CHECK(fake.creates == 1 && fake.begins == 10000 && fake.draws == 40000);
    CHECK(ms < 100.0);
}

int main(void)
{
    test_plans();
    test_assignment_is_inside_and_disjoint();
    test_one_pass();
    test_backend_that_cannot_create();
    test_ten_thousand_frames_cost_one_create();
    if (failures) {
        fprintf(stderr, "test_shadow_atlas: %d failure(s)\n", failures);
        return 1;
    }
    puts("test_shadow_atlas: ok");
    return 0;
}
