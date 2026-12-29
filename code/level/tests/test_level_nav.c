/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The nav graph of a made up arena: two floors and a shallow pool, a ledge with a lift and a drop,
 * a step to jump on, two waters joined under a wall and a roof that nobody gets to. A second arena
 * is a floor bent around a wall. The navmesh tile is written here byte for byte. */
#include "level/level_nav.h"

#include <math.h>

#include <motech/nav.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "assets/tests/pack_fixture.h"
#include "level/level_mesh.h"

enum { BASE = 8, CONS = 5, BENT = 5 };

typedef struct Floor {
    float x0, z0, x1, z1, y;
    int area, edge, other, edge2, other2; /* the edges that lead to another polygon, -1 for none */
} Floor;

static const Floor FLOORS[BASE] = {
    {0, 0, 10, 10, 0, 1, 1, 1, -1, -1},        {10, 0, 20, 10, 0, 1, 3, 0, 1, 2},
    {20, 0, 24, 10, -0.5F, 2, 3, 1, -1, -1},   {0, 14, 10, 20, 3, 1, -1, -1, -1, -1},
    {12, 12, 14, 14, 1, 1, -1, -1, -1, -1},    {30, 0, 34, 10, -0.5F, 2, -1, -1, -1, -1},
    {34, 0, 38, 10, -1.5F, 2, -1, -1, -1, -1}, {0, 24, 10, 30, 9, 1, -1, -1, -1, -1},
};

/* Two legs of a floor, a wall between them, joined by a strip across their far ends. */
static const Floor BEND[BENT] = {
    {0, 0, 2, 6, 0, 1, 2, 2, -1, -1}, {3, 0, 5, 6, 0, 1, 2, 4, -1, -1},
    {0, 6, 2, 8, 0, 1, 0, 0, 1, 3},   {2, 6, 3, 8, 0, 1, 3, 2, 1, 4},
    {3, 6, 5, 8, 0, 1, 0, 1, 3, 3},
};

typedef struct Off {
    float from[3], to[3];
    int kind;
} Off;

/* The lift comes last, so that a mesh can be written without it. */
static const Off OFFS[CONS] = {
    {{12, 0, 9.5F}, {12.5F, 1, 12.5F}, MOTECH_NAV_LINK_JUMP},
    {{2, 3, 14.5F}, {2, 0, 9.5F}, MOTECH_NAV_LINK_DROP},
    {{33, -0.5F, 5}, {35, -1.5F, 5}, MOTECH_NAV_LINK_DIVE},
    {{19, 0, 9.5F}, {31, -0.5F, 9.5F}, MOTECH_NAV_LINK_SHORE},
    {{5, 0, 9.5F}, {5, 3, 14.5F}, MOTECH_NAV_LINK_LIFT},
};

static char collision_bytes[] = "collision of the yard";

/* The tile is little endian, as is every host the tests run on. */
static void put16(uint8_t *at, uint16_t value) {
    memcpy(at, &value, sizeof(value));
}

static void put32(uint8_t *at, uint32_t value) {
    memcpy(at, &value, sizeof(value));
}

/* Writes navmesh.bin of these floors into out and returns its size. */
static size_t navmesh(uint8_t *out, const Floor *floors, int count, int cons) {
    const size_t vert_count = (size_t)count * 4;
    const size_t size = 100 + vert_count * 12 + (size_t)(count + cons) * 32 + (size_t)cons * 36;
    memset(out, 0, 140 + size);
    memcpy(out, (const char[4]){'M', 'T', 'N', 'V'}, 4);
    put32(out + 4, 1);
    put32(out + 8, 136);
    MoTechDigest digest;
    motech_pack_sha256(collision_bytes, sizeof(collision_bytes), &digest);
    memcpy(out + 12, digest.bytes, sizeof(digest.bytes));
    put32(out + 132, 1);
    put32(out + 136, (uint32_t)size);
    uint8_t *tile = out + 140;
    put32(tile, 0x444E4156);
    put32(tile + 4, 7);
    const uint32_t counts[9] = {(uint32_t)(count + cons), (uint32_t)vert_count, 0, 0, 0, 0, 0,
                                (uint32_t)cons,           (uint32_t)count};
    for (int i = 0; i < 9; i++)
        put32(tile + 24 + (size_t)i * 4, counts[i]);
    uint8_t *verts = tile + 100;
    uint8_t *polys = verts + vert_count * 12;
    uint8_t *links = polys + (size_t)(count + cons) * 32;
    for (int p = 0; p < count; p++) {
        const Floor *f = &floors[p];
        const float corner[4][3] = {
            {f->x0, f->y, f->z0}, {f->x1, f->y, f->z0}, {f->x1, f->y, f->z1}, {f->x0, f->y, f->z1}};
        uint8_t *row = polys + (size_t)p * 32;
        for (int v = 0; v < 4; v++) {
            memcpy(verts + (size_t)(p * 4 + v) * 12, corner[v], 12);
            put16(row + 4 + (size_t)v * 2, (uint32_t)(p * 4 + v));
        }
        if (f->edge >= 0)
            put16(row + 16 + (size_t)f->edge * 2, (uint32_t)f->other + 1);
        if (f->edge2 >= 0)
            put16(row + 16 + (size_t)f->edge2 * 2, (uint32_t)f->other2 + 1);
        put16(row + 28, 1U << (unsigned)(f->area - 1));
        row[30] = 4;
        row[31] = (uint8_t)f->area;
    }
    for (int c = 0; c < cons; c++) {
        uint8_t *row = polys + (size_t)(count + c) * 32;
        put16(row + 28, 1U << (unsigned)(OFFS[c].kind - 1));
        row[31] = (uint8_t)((unsigned)OFFS[c].kind | 1U << 6U);
        uint8_t *link = links + (size_t)c * 36;
        memcpy(link, OFFS[c].from, 12);
        memcpy(link + 12, OFFS[c].to, 12);
        put16(link + 28, (uint32_t)(count + c));
        link[30] = OFFS[c].kind == MOTECH_NAV_LINK_DROP ? 0 : 1;
    }
    return 140 + size;
}

/* A wall between the two starts on the floor, the bed under the two waters and a dip under one item. */
static float ground[12][3] = {{5, 0, 0},      {5, 0, 4},     {5, 4, 4},     {5, 4, 0},
                              {28, -4, 0},    {40, -4, 0},   {40, -4, 10},  {28, -4, 10},
                              {17, -0.3F, 7}, {17, -0.3F, 9}, {19, -0.3F, 9}, {19, -0.3F, 7}};
static uint32_t faces[6][3] = {{0, 1, 2}, {0, 2, 3}, {4, 5, 6}, {4, 6, 7}, {8, 9, 10}, {8, 10, 11}};
static uint16_t of_surface[6];

/* The lift of the yard, which rests on the floor. The bent arena does not use it. */
static Pack_Lift yard_lift = {.stops = {{5, 0.2F, 12}, {5, 3, 12}}, .speed = 1};

typedef struct Built {
    int status;
    char why[200];
    LevelBytes out[3];
    MoTechNavMesh *nav;
} Built;

typedef struct Arena {
    const Floor *floors;
    int count, cons;
    const char *spawns, *waypoints;
    Pack_Ladder *ladder; /* or null */
} Arena;

static const Pack_ArenaFile *s_pads; /* whose teleporters and springs the next arenas have, or null */

/* Writes the arena, then builds its graph. */
static Built build_arena(const Arena *made, size_t collision_size) {
    static uint8_t nav[2048]; /* the tile of the larger arena takes less than half */
    char root[64];
    const char *spawns = made->spawns, *waypoints = made->waypoints;
    fx_tree(root, sizeof(root));
    fx_write(root, "base", "levels/fixture/yard/navmesh.bin", nav,
             navmesh(nav, made->floors, made->count, made->cons));
    fx_write(root, "base", "levels/fixture/yard/spawns.json", spawns, strlen(spawns));
    fx_write(root, "base", "levels/fixture/yard/waypoints.json", waypoints, strlen(waypoints));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    static Pack_Surface surface = {.solid = true};
    const Pack_ArenaFile file = {
        .surfaces = &surface,
        .surface_count = 1,
        .solid = {.verts = ground,
                  .vert_count = 12,
                  .tris = faces,
                  .surface = of_surface,
                  .tri_count = 6,
                  .bytes = collision_bytes,
                  .size = collision_size},
        .ladders = made->ladder,
        .ladder_count = made->ladder ? 1 : 0,
        .lifts = &yard_lift,
        .lift_count = 1,
        .teleporters = s_pads ? s_pads->teleporters : nullptr,
        .teleporter_count = s_pads ? s_pads->teleporter_count : 0,
        .springs = s_pads ? s_pads->springs : nullptr,
        .spring_count = s_pads ? s_pads->spring_count : 0,
    };
    const Pack_Arena arena = {.level = PACK_LEVEL_FIRST, .directory = "levels/fixture/yard"};
    const LevelSource source = {.vfs = vfs, .arena = &arena, .file = &file};
    LevelMesh *mesh = nullptr;
    CHECK(LevelMesh_Create(&file, &mesh) == MOTECH_OK);
    Built built = {0};
    built.status = LevelNav_Build(&source, mesh, built.out, &built.nav, built.why, sizeof(built.why));
    LevelMesh_Destroy(mesh);
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return built;
}

/* The yard with this many off mesh links, this first item, these waypoints and this ladder or none. */
static Built build_with(int cons, const char *kind, size_t collision_size, const char *waypoints,
                        Pack_Ladder *ladder) {
    char spawns[800];
    (void)snprintf(
        spawns, sizeof(spawns),
        "{\"schema\":\"motech.spawns/1\",\"starts\":[{\"position\":[2,0,2]},{\"position\":[8,0,2]},"
        "{\"position\":[5,3,17]}],\"items\":[{\"kind\":\"%s\",\"position\":[15,0,5]},"
        "{\"kind\":\"ammo\",\"position\":[18,0,8]},{\"kind\":\"ammo\",\"position\":[12,0,2]}]}",
        kind);
    const Arena yard = {FLOORS, BASE, cons, spawns, waypoints, ladder};
    return build_arena(&yard, collision_size);
}

static Built build_climbed(int cons, const char *kind, size_t collision_size, Pack_Ladder *ladder) {
    return build_with(cons, kind, collision_size,
                      "{\"schema\":\"motech.waypoints/1\",\"points\":["
                      "{\"kind\":\"item\",\"position\":[15,0,5]},"
                      "{\"kind\":\"swim\",\"position\":[22,-0.5,5]}]}",
                      ladder);
}

static Built build(int cons, const char *kind, size_t collision_size) {
    return build_climbed(cons, kind, collision_size, nullptr);
}

static void drop(Built *built) {
    for (int i = 0; i < 3; i++)
        Level_BytesFree(&built->out[i]);
    motech_nav_destroy(built->nav);
}

/* Tells whether a body at one place of the floor, in metres, heads for a second one on its way to a third. */
static bool heads(const Built *built, float x, float z, float to_x, float to_z, float by_x, float by_z) {
    const float from[3] = {x * 50, 0, z * 50}, to[3] = {to_x * 50, 0, to_z * 50};
    float out[3] = {0};
    return LevelNav_Toward(built->nav, from, to, out) && fabsf(out[0] - by_x * 50) < 1 && fabsf(out[2] - by_z * 50) < 1;
}

/* The point at a place in metres, or -1. */
static int find(const uint8_t *rows, uint32_t count, float x, float y, float z) {
    for (uint32_t i = 0; i < count; i++) {
        float at[3];
        memcpy(at, rows + (size_t)i * 16, sizeof(at));
        if (fabsf(at[0] - x * 50) < 0.5F && fabsf(at[1] - y * 50) < 0.5F &&
            fabsf(at[2] - z * 50) < 0.5F)
            return (int)i;
    }
    return -1;
}

static uint32_t attributes(const uint8_t *rows, int point) {
    uint32_t value = 0;
    if (point >= 0)
        memcpy(&value, rows + (size_t)point * 16 + 12, sizeof(value));
    return value;
}

static bool linked(const LevelBytes *links, int first, int second, int kind) {
    uint32_t count = 0;
    memcpy(&count, links->data + 4, sizeof(count));
    for (uint32_t i = 0; i < count; i++) {
        uint16_t ends[2];
        memcpy(ends, links->data + 8 + (size_t)i * 6, sizeof(ends));
        if (ends[0] == first && ends[1] == second && links->data[8 + i * 6 + 4] == kind)
            return true;
    }
    return false;
}

/* A lift that waits for a rider at its place of rest is linked from there only. */
static void test_ridden_lift(void) {
    yard_lift.ridden = true;
    Built built = build(CONS, "health", sizeof(collision_bytes));
    yard_lift.ridden = false;
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    const uint8_t *p = built.out[0].data + 8;
    const int low = find(p, n, 5, 0, 9.5F), high = find(p, n, 5, 3, 14.5F);
    CHECK(linked(&built.out[1], low, high, 5) && !linked(&built.out[1], high, low, 5));
    drop(&built);
}

static void test_graph(void) {
    Built built = build(CONS, "health", sizeof(collision_bytes));
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0, seen = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    memcpy(&seen, built.out[2].data + 4, sizeof(seen));
    CHECK(seen == n * n);
    const uint8_t *p = built.out[0].data + 8;
    const LevelBytes *links = &built.out[1];

    CHECK(attributes(p, find(p, n, 15, 0, 5)) == (0x00010000U | 1722U));
    /* The navmesh passes 0.3 metres over the dip, and the point lies on the ground. */
    CHECK(attributes(p, find(p, n, 18, -0.3F, 8)) == (0x00010000U | 3014U));
    CHECK(attributes(p, find(p, n, 12, 0, 2)) == (0x00010000U | 3012U));
    CHECK(attributes(p, find(p, n, 22, -0.5F, 5)) == 0x00100000U);

    const int low = find(p, n, 5, 0, 9.5F), high = find(p, n, 5, 3, 14.5F);
    CHECK(linked(links, low, high, 5) && linked(links, high, low, 5));
    CHECK(attributes(p, low) == 0x02000000U && attributes(p, high) == 0x02000000U);

    const int foot = find(p, n, 12, 0, 9.5F), step = find(p, n, 12.5F, 1, 12.5F);
    CHECK(linked(links, foot, step, 8) && linked(links, step, foot, 3));

    const int edge = find(p, n, 2, 3, 14.5F), under = find(p, n, 2, 0, 9.5F);
    CHECK(linked(links, edge, under, 3) && !linked(links, under, edge, 3));

    /* The shallow edge at x = 20: halfway from the edge to each middle. */
    const int dry = find(p, n, 17.5F, 0, 5), wet = find(p, n, 21, -0.25F, 5);
    CHECK(linked(links, dry, wet, 2) && linked(links, wet, dry, 8));

    const int upper = find(p, n, 33, -0.5F, 5), lower = find(p, n, 35, -1.5F, 5);
    const int first = find(p, n, 33, -2.75F, 5), second = find(p, n, 35, -2.75F, 5);
    CHECK(attributes(p, first) == 0x00200000U && attributes(p, second) == 0x00200000U);
    CHECK(linked(links, first, second, 7));
    CHECK(linked(links, first, upper, 7) && linked(links, second, lower, 7));

    /* No bot is sent to the roof, which has no way up or down. */
    uint32_t link_count = 0;
    memcpy(&link_count, links->data + 4, sizeof(link_count));
    for (uint32_t i = 0; i < n; i++) {
        float height;
        memcpy(&height, p + (size_t)i * 16 + 4, sizeof(height));
        CHECK(height < 400.0F);
    }
    for (uint32_t i = 0; i < link_count; i++) {
        uint16_t ends[2];
        memcpy(ends, links->data + 8 + (size_t)i * 6, sizeof(ends));
        CHECK(ends[0] < n && ends[1] < n);
    }

    /* The wall hides the two starts from each other. */
    const int left = find(p, n, 2, 0, 2), right = find(p, n, 8, 0, 2);
    const uint8_t *vision = built.out[2].data + 8;
    CHECK(left >= 0 && right >= 0);
    if (left >= 0 && right >= 0) {
        CHECK(vision[left * (int)n + right] == 0 && vision[right * (int)n + left] == 0);
        CHECK(vision[left * (int)n + left] == 1);
    }
    drop(&built);
}

/* Without the lift only the ladder leads up to the ledge. It is one link that the game takes both ways. */
static void test_ladder(void) {
    Pack_Ladder ladder = {{8, 0, 9.5F}, {8, 3, 14.5F}};
    Built built = build_climbed(CONS - 1, "health", sizeof(collision_bytes), &ladder);
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    const uint8_t *p = built.out[0].data + 8;
    const int foot = find(p, n, 8, 0, 9.5F), head = find(p, n, 8, 3, 14.5F);
    CHECK(foot >= 0 && head >= 0);
    CHECK(linked(&built.out[1], foot, head, 4) && !linked(&built.out[1], head, foot, 4));
    CHECK(!linked(&built.out[1], foot, head, 1) && !linked(&built.out[1], foot, head, 8));
    drop(&built);
}

/* Two teleporters that stand on the floor and on the ledge and lead onto each other, and a spring from the floor to the
 * ledge. Without the lift they alone lead up. Each is a link of one way, and no walk leads through a pad. */
static bool is_at(const uint8_t *rows, uint32_t count, int point, const float place[3]) {
    float at[3];
    if (point < 0 || point >= (int)count)
        return false;
    memcpy(at, rows + (size_t)point * 16, sizeof(at));
    return fabsf(at[0] - place[0] * 50) < 0.5F && fabsf(at[1] - place[1] * 50) < 0.5F && fabsf(at[2] - place[2] * 50) < 0.5F;
}

/* Whether a link of a kind leads from one place to another. A teleporter that others lead onto has two points in one place. */
static bool leads(const Built *built, const float from[3], const float to[3], int kind) {
    uint32_t n = 0;
    memcpy(&n, built->out[0].data + 4, sizeof(n));
    const uint8_t *p = built->out[0].data + 8;
    for (int a = 0; a < (int)n; a++)
        for (int b = 0; b < (int)n; b++)
            if (is_at(p, n, a, from) && is_at(p, n, b, to) && linked(&built->out[1], a, b, kind))
                return true;
    return false;
}

static void test_pads(void) {
    Pack_Teleporter teleporters[2] = {{{6, -0.5F, 7}, {8, 1, 9}, {7, 3, 16}, 0},
                                      {{6, 2.5F, 15}, {8, 4, 17}, {7, 0, 8}, 0}};
    Pack_Spring spring = {{3, -0.5F, 7}, {5, 1, 9}, {4, 3, 18}, 1};
    const Pack_ArenaFile pads = {
        .teleporters = teleporters, .teleporter_count = 2, .springs = &spring, .spring_count = 1};
    s_pads = &pads;
    Built built = build_with(CONS - 1, "health", sizeof(collision_bytes),
                             "{\"schema\":\"motech.waypoints/1\",\"points\":["
                             "{\"kind\":\"roam\",\"position\":[5.5,0,8.9]},"
                             "{\"kind\":\"roam\",\"position\":[8.9,0,8.9]}]}",
                             nullptr);
    s_pads = nullptr;
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    const float low[3] = {7, 0, 8}, high[3] = {7, 3, 16}, thrower[3] = {4, 0, 8}, landing[3] = {4, 3, 18};
    const float left[3] = {5.5F, 0, 8.9F}, right[3] = {8.9F, 0, 8.9F};
    CHECK(leads(&built, low, high, LEVEL_LINK_TELEPORTER) && leads(&built, high, low, LEVEL_LINK_TELEPORTER));
    CHECK(leads(&built, thrower, landing, LEVEL_LINK_SPRING) && !leads(&built, landing, thrower, LEVEL_LINK_SPRING));
    CHECK(!leads(&built, left, right, 1) && !leads(&built, right, left, 1)); /* the teleporter lies between them */
    CHECK(leads(&built, left, low, LEVEL_LINK_STEP) && leads(&built, low, left, LEVEL_LINK_STEP));
    CHECK(!leads(&built, left, low, 1) && !leads(&built, low, left, 1));
    CHECK(leads(&built, left, thrower, LEVEL_LINK_STEP) && !leads(&built, thrower, left, LEVEL_LINK_STEP));
    /* No point is a way on and a way off, or a route would run over the pad. */
    uint32_t n = 0, links = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    for (int a = 0; a < (int)n; a++) {
        bool on = false, off = false;
        for (int b = 0; b < (int)n; b++) {
            on = on || linked(&built.out[1], b, a, LEVEL_LINK_STEP);
            off = off || linked(&built.out[1], a, b, LEVEL_LINK_STEP);
        }
        links += on || off;
        CHECK(!on || !off || (!is_at(built.out[0].data + 8, n, a, low) && !is_at(built.out[0].data + 8, n, a, high)));
    }
    CHECK(links > 4);
    drop(&built);
}

/* A bake lays its polygons above the floor, here by 0.35 metres. A teleporter whose box starts half a metre under the
 * floor, as the documents ask, still finds the polygon in its box and leads to the other leg. */
static void test_raised_pad(void) {
    Floor raised[BENT];
    for (int i = 0; i < BENT; i++) {
        raised[i] = BEND[i];
        raised[i].y += 0.35F;
    }
    const Arena bend = {
        raised, BENT, 0,
        "{\"schema\":\"motech.spawns/1\",\"starts\":[{\"position\":[1,0,1]},{\"position\":[4,0,1]}],"
        "\"items\":[]}",
        "{\"schema\":\"motech.waypoints/1\",\"points\":[{\"kind\":\"roam\",\"position\":[1,0,1]}]}",
        nullptr};
    Pack_Teleporter pad = {{0.1F, -0.5F, 3}, {0.5F, 1.5F, 5}, {4, 0, 4}, 0};
    const Pack_ArenaFile pads = {.teleporters = &pad, .teleporter_count = 1};
    s_pads = &pads;
    Built built = build_arena(&bend, sizeof(collision_bytes));
    s_pads = nullptr;
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    const uint8_t *p = built.out[0].data + 8;
    const int from = find(p, n, 0.3F, 0.35F, 4), to = find(p, n, 4, 0.35F, 4);
    CHECK(from >= 0 && to >= 0 && linked(&built.out[1], from, to, LEVEL_LINK_TELEPORTER));
    drop(&built);
}

/* The two starts are 3 metres apart with a wall between them, and each middle of the floor is
 * within 8 metres of one of them. The strip at the far end still needs its own point, and the graph
 * must lead around the wall. A bot that turned early at the end of the wall would stand against it. */
static void test_bend(void) {
    static const Arena bend = {
        BEND, BENT, 0,
        "{\"schema\":\"motech.spawns/1\",\"starts\":[{\"position\":[1,0,1]},{\"position\":[4,0,1]}],"
        "\"items\":[]}",
        "{\"schema\":\"motech.waypoints/1\",\"points\":[{\"kind\":\"roam\",\"position\":[1,0,1]}]}",
        nullptr};
    Built built = build_arena(&bend, sizeof(collision_bytes));
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    const uint8_t *p = built.out[0].data + 8;
    const int left = find(p, n, 1, 0, 1), right = find(p, n, 4, 0, 1);
    const int far_end = find(p, n, 2.5F, 0, 7);
    CHECK(left >= 0 && right >= 0 && far_end >= 0);
    CHECK(!linked(&built.out[1], left, right, 1) && !linked(&built.out[1], right, left, 1));
    const int turn = find(p, n, 2, 0, 7);
    CHECK(turn >= 0 && attributes(p, turn) == 0x01000000U);
    CHECK(attributes(p, left) == 0 && attributes(p, far_end) == 0);
    /* From one leg to the other a body goes round both corners of the wall, and past the first it heads for the second. */
    CHECK(heads(&built, 1, 1, 4, 1, 2, 6) && heads(&built, 2, 6, 4, 1, 3, 6));
    /* Where nothing stands in between it walks straight on, also from a hand beside the floor. */
    float out[3];
    CHECK(!LevelNav_Toward(built.nav, (const float[3]){50, 0, 50}, (const float[3]){50, 0, 350}, out));
    CHECK(!LevelNav_Toward(built.nav, (const float[3]){-10, 0, 50}, (const float[3]){-10, 0, 250}, out));
    /* One that was pushed a metre off the floor gets back onto it a step further on. */
    CHECK(heads(&built, -1, 1, 0, 5, 0, 2.5F));
    /* No floor is in reach of the place it stands at, or it lies on another storey. */
    CHECK(!LevelNav_Toward(built.nav, (const float[3]){-500, 0, 50}, (const float[3]){200, 0, 50}, out));
    CHECK(!LevelNav_Toward(built.nav, (const float[3]){50, 100, 50}, (const float[3]){200, 0, 50}, out));
    drop(&built);
}

/* A dense arena: more points than one byte can number, each past the 0.8 metres that merge two. Every walk link must still join two near points. */
static void test_dense(void) {
    static char waypoints[32768];
    size_t used = (size_t)snprintf(waypoints, sizeof(waypoints), "{\"schema\":\"motech.waypoints/1\",\"points\":[");
    int listed = 0;
    for (int ix = 0; ix < 23; ix++)
        for (int iz = 0; iz < 12; iz++)
            used += (size_t)snprintf(waypoints + used, sizeof(waypoints) - used,
                                     "%s{\"kind\":\"roam\",\"position\":[%g,0,%g]}", listed++ ? "," : "",
                                     0.2 + 0.85 * ix, 0.2 + 0.85 * iz);
    used += (size_t)snprintf(waypoints + used, sizeof(waypoints) - used, "]}");
    CHECK(used < sizeof(waypoints));
    Built built = build_with(CONS, "health", sizeof(collision_bytes), waypoints, nullptr);
    CHECK(built.status == MOTECH_OK);
    if (built.status != MOTECH_OK)
        return;
    uint32_t n = 0, seen = 0, links = 0, far_ends = 0;
    memcpy(&n, built.out[0].data + 4, sizeof(n));
    memcpy(&seen, built.out[2].data + 4, sizeof(seen));
    memcpy(&links, built.out[1].data + 4, sizeof(links));
    CHECK(n > 255 && seen == n * n);
    for (uint32_t i = 0; i < links; i++) {
        uint16_t ends[2];
        memcpy(ends, built.out[1].data + 8 + (size_t)i * 6, sizeof(ends));
        CHECK(ends[0] < n && ends[1] < n);
        if (built.out[1].data[8 + i * 6 + 4] != 1 || ends[0] >= n || ends[1] >= n)
            continue;
        float a[3], b[3];
        memcpy(a, built.out[0].data + 8 + (size_t)ends[0] * 16, sizeof(a));
        memcpy(b, built.out[0].data + 8 + (size_t)ends[1] * 16, sizeof(b));
        CHECK(hypotf(hypotf(a[0] - b[0], a[1] - b[1]), a[2] - b[2]) <= 1365.0F);
        far_ends += ends[0] > 255 || ends[1] > 255;
    }
    CHECK(far_ends > 0);
    drop(&built);
}

/* The flag and the bases of an arena are points that bots know by the numbers of the cartridge, and one off the mesh is
 * refused. */
static void test_capture(void) {
    static const char *const base[] = {"[15,0,5]", "[15,30,5]"};
    for (int i = 0; i < 2; i++) {
        char spawns[400];
        CHECK(snprintf(spawns, sizeof(spawns),
                       "{\"schema\":\"motech.spawns/1\",\"starts\":[{\"position\":[2,0,2]},{\"position\":[8,0,2]}],"
                       "\"items\":[],\"flag\":{\"position\":[12,0,2]},\"bases\":[{\"position\":[5,3,17]},"
                       "{\"position\":%s}]}",
                       base[i]) > 0);
        const Arena yard = {FLOORS, BASE, CONS, spawns,
                            "{\"schema\":\"motech.waypoints/1\",\"points\":[{\"kind\":\"roam\",\"position\":[8,0,2]}]}", nullptr};
        Built built = build_arena(&yard, sizeof(collision_bytes));
        CHECK((built.status == MOTECH_OK) == (i == 0));
        if (built.status == MOTECH_OK) {
            uint32_t n = 0;
            memcpy(&n, built.out[0].data + 4, sizeof(n));
            const uint8_t *p = built.out[0].data + 8;
            CHECK(attributes(p, find(p, n, 12, 0, 2)) == (0x00010000U | 3031U));
            CHECK(attributes(p, find(p, n, 5, 3, 17)) == (0x00010000U | 1619U));
            CHECK(attributes(p, find(p, n, 15, 0, 5)) == (0x00010000U | 1619U));
        } else {
            CHECK(strstr(built.why, "spawns.json") != nullptr);
        }
        drop(&built);
    }
}

static void test_refusals(void) {
    Built trapped = build(CONS - 1, "health", sizeof(collision_bytes));
    CHECK(trapped.status != MOTECH_OK && !trapped.nav && strstr(trapped.why, "no way"));
    drop(&trapped);
    Pack_Ladder astray = {{8, 0, 9.5F}, {8, 9, 14.5F}};
    Built loose = build_climbed(CONS, "health", sizeof(collision_bytes), &astray);
    CHECK(loose.status != MOTECH_OK && strstr(loose.why, "a ladder ends on no polygon"));
    drop(&loose);
    static const struct {
        Pack_Teleporter pad;
        const char *why;
    } bad[] = {{{{6, -0.5F, 11}, {8, 1, 13}, {7, 3, 16}, 0}, "a pad has no polygon"},
               {{{6, -0.5F, 7}, {8, 1, 9}, {7, 9, 16}, 0}, "a pad leads to no polygon"},
               {{{6, -0.5F, 7}, {8, 0.5F, 9}, {7, 0.6F, 8}, 0}, "a pad leads to itself"}};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        Pack_Teleporter pad = bad[i].pad;
        const Pack_ArenaFile pads = {.teleporters = &pad, .teleporter_count = 1};
        s_pads = &pads;
        Built lost = build(CONS, "health", sizeof(collision_bytes));
        s_pads = nullptr;
        CHECK(lost.status != MOTECH_OK && strstr(lost.why, bad[i].why));
        drop(&lost);
    }
    Built other = build(CONS, "health", sizeof(collision_bytes) - 1);
    CHECK(other.status == MOTECH_ERR_CONTRACT && strstr(other.why, "navmesh.bin"));
    drop(&other);
    Built armor = build(CONS, "armor", sizeof(collision_bytes));
    CHECK(armor.status != MOTECH_OK && strstr(armor.why, "spawns.json"));
    drop(&armor);
}

/* The dense arena takes longer than a unit test may, so it is asked for by name and runs as its own slice test. */
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "dense")) {
        test_dense();
    } else {
        test_graph();
        test_ridden_lift();
        test_ladder();
        test_pads();
        test_raised_pad();
        test_bend();
        test_capture();
        test_refusals();
    }
    return failures ? 1 : 0;
}
