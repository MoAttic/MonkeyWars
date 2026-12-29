/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where a fighter comes back. A crowded match never stands two fighters in each other, and a match of one to four keeps
 * the place it always took. The real placement and choice run over a small square arena. */
#include "PORT/SPAWN_SPACING.H"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { KEY = 100, SEATS = 16, MOST_PADS = 8 };

/* The arena is a square floor with its corner at the origin, ten metres a side. */
static const float SIDE = 1024.0f;

#define WRAPS(symbol) __asm__("__wrap_" #symbol)

static SharedPlayer s_players[SEATS];
static Shared_PlayerSettingsRecord s_records[SEATS];
static AiController s_controllers[SEATS];
static Shared_Placed s_pads[MOST_PADS];
static int s_padCount, s_sweeps;
/* A wall across the arena at this x, none when it is negative. */
static float s_wall;

s32 find_pads(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) WRAPS(Scene_FindPlacedObjectsByKey);
s32 find_pads(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    (void)world, (void)kind;
    const s32 count = key != KEY ? 0 : s_padCount < max ? s_padCount : max;
    memcpy(out, s_pads, (size_t)count * sizeof *out);
    return count;
}
void *find_floor(Shared_World *world, CVector3 *at) WRAPS(Scene_FindFloorPolygon);
void *find_floor(Shared_World *world, CVector3 *at) {
    static int floor;
    (void)world;
    return at->x >= 0.0f && at->x <= SIDE && at->z >= 0.0f && at->z <= SIDE ? &floor : NULL;
}
f32 floor_height(void *polygon, f32 x, f32 z) WRAPS(Region_GetPolygonHeight);
f32 floor_height(void *polygon, f32 x, f32 z) {
    (void)polygon, (void)x, (void)z;
    return 0.0f;
}
s32 sweep(void *actor, CVector3 from, CVector3 to, void *settings) WRAPS(CCollision_SweepPoint);
s32 sweep(void *actor, CVector3 from, CVector3 to, void *settings) {
    static CollisionResult wall;
    (void)actor, (void)settings;
    ++s_sweeps;
    g_collisionCurrentActor = &wall;
    return s_wall >= 0.0f && (from.x - s_wall) * (to.x - s_wall) < 0.0f;
}
void release(SharedPlayer *player) WRAPS(Player_ReleaseObjectHandles);
void release(SharedPlayer *player) { (void)player; }
void profile(void *controller, s32 mode) WRAPS(Control_SetProfileMode);
void profile(void *controller, s32 mode) { (void)controller, (void)mode; }
void hud(SharedPlayer *player) WRAPS(Player_InitActorHudState);
void hud(SharedPlayer *player) { (void)player; }
void cut(uint64_t owner) WRAPS(R_InterpGlobalCutOwner);
void cut(uint64_t owner) { (void)owner; }
void fighter_placed(SharedPlayer *player) WRAPS(Fighter_Placed);
void fighter_placed(SharedPlayer *player) { (void)player; }
void eye(SharedPlayer *player) WRAPS(Player_EyeReset);
void eye(SharedPlayer *player) { (void)player; }
s32 nearest_point(void *graph, CVector3 *point) WRAPS(Portal_FindNearestPointIndex);
s32 nearest_point(void *graph, CVector3 *point) {
    (void)graph, (void)point;
    return 0;
}

static void pad(int index, float x, float z) {
    s_pads[index] = (Shared_Placed){.pos = {x, 0.0f, z}, .heading = 0.25f * (float)index};
}

/* A compact arena with its pads on a grid. */
static void arena(int pads) {
    s_padCount = pads;
    for (int i = 0; i < pads; ++i) {
        const int column = i % 4, row = i / 4;
        pad(i, 256.0f + 170.0f * (float)column, 320.0f + 384.0f * (float)row);
    }
}

/* A match of dead fighters, none placed yet. */
static void match(int fighters) {
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(s_players, 0, sizeof s_players);
    memset(s_records, 0, sizeof s_records);
    for (int i = 0; i < fighters; ++i) {
        s_players[i].record = &s_records[i];
        s_players[i].aiController = &s_controllers[i];
        s_players[i].next = i + 1 < fighters ? &s_players[i + 1] : NULL;
    }
    g_gameSettings.local = 1;
    g_gameSession.menu[0].count = fighters;
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
    s_wall = -1.0f;
    s_sweeps = 0;
}

static void respawn(int seat) {
    s_players[seat].health = 0;
    Player_PlacePlayerAtSpawnPoint(&s_players[seat], KEY, 0, 1);
    s_players[seat].health = 100;
}

static void apart(int fighters) {
    for (int i = 0; i < fighters; ++i) {
        const CVector3 *one = &s_players[i].actor.position0;
        Test_Check(one->x >= 0.0f && one->x <= SIDE && one->z >= 0.0f && one->z <= SIDE, "a fighter stands on the floor");
        for (int j = 0; j < i; ++j) {
            const CVector3 *other = &s_players[j].actor.position0;
            Test_Check(hypotf(one->x - other->x, one->z - other->z) >= SPAWN_CLEAR_DISTANCE,
                       "no two fighters stand in each other");
        }
    }
}

static void at(int seat, float x, float z) {
    s_players[seat].actor.position0 = (CVector3){x, 0.0f, z};
    s_players[seat].health = 100;
}

static int stands_on_pad(int seat) {
    for (int i = 0; i < s_padCount; ++i) {
        const CVector3 *here = &s_players[seat].actor.position0;
        if (here->x == s_pads[i].pos.x && here->z == s_pads[i].pos.z) return i;
    }
    return -1;
}

/* A round start of every crowded size on two to eight pads, then deaths and returns in a fixed scramble. */
static void test_every_crowd(void) {
    for (int fighters = SPAWN_CROWD_FIGHTERS + 1; fighters <= SEATS; ++fighters) {
        for (int pads = 2; pads <= MOST_PADS; pads += 2) {
            match(fighters);
            arena(pads);
            for (int i = 0; i < fighters; ++i) respawn(i);
            apart(fighters);
            unsigned state = (unsigned)(fighters * 31 + pads);
            for (int turn = 0; turn < 64; ++turn) {
                state = state * 1103515245u + 12345u;
                respawn((int)((state >> 16u) % (unsigned)fighters));
                apart(fighters);
            }
        }
    }
}

static void test_every_pad_taken(void) {
    match(5);
    arena(4);
    for (int i = 0; i < 4; ++i) at(i + 1, s_pads[i].pos.x, s_pads[i].pos.z);
    respawn(0);
    apart(5);
    Test_Check(stands_on_pad(0) < 0, "with every pad taken a fighter comes back beside one");
    float nearestPad = INFINITY;
    for (int i = 0; i < 4; ++i) {
        const float away = hypotf(s_players[0].actor.position0.x - s_pads[i].pos.x,
                                  s_players[0].actor.position0.z - s_pads[i].pos.z);
        if (away < nearestPad) nearestPad = away;
    }
    Test_Check(nearestPad <= SPAWN_RING_DISTANCE + 0.5f, "on the first ring");

    /* A wall right of the only pad: the place beside it is on the pad's side. */
    match(5);
    s_padCount = 1;
    pad(0, 512.0f, 512.0f);
    s_wall = 560.0f;
    for (int i = 0; i < 5; ++i) respawn(i);
    apart(5);
    for (int i = 0; i < 5; ++i) Test_Check(s_players[i].actor.position0.x < s_wall, "nobody comes back past a wall");
}

/* A dead fighter takes no room, and a team mate takes room without contesting. */
static void test_choice(void) {
    match(5);
    s_padCount = 2;
    pad(0, 100.0f, 100.0f);
    pad(1, 900.0f, 900.0f);
    at(1, 900.0f, 900.0f);
    s_players[1].health = 0;
    at(2, 100.0f, 400.0f);
    respawn(0);
    Test_Check(stands_on_pad(0) == 1, "a dead body leaves its pad free");

    match(5);
    s_padCount = 2;
    pad(0, 100.0f, 100.0f);
    pad(1, 900.0f, 900.0f);
    g_gameSettings.counters.teams = 1;
    s_records[0].rank = s_records[1].rank = 1;
    s_records[2].rank = 2;
    at(1, 900.0f, 700.0f);
    at(2, 100.0f, 400.0f);
    respawn(0);
    Test_Check(stands_on_pad(0) == 1, "a near team mate is no threat");
    Test_Check(s_players[0].actor.yaw == s_pads[1].heading, "and the pad gives the heading");

    /* The farther pad is in the open and the nearer one behind the wall. */
    match(5);
    s_padCount = 2;
    pad(0, 100.0f, 100.0f);
    pad(1, 1000.0f, 100.0f);
    at(1, 500.0f, 900.0f);
    s_wall = 300.0f;
    respawn(0);
    Test_Check(stands_on_pad(0) == 0, "a pad out of sight wins over a farther one in sight");
}

/* One to four fighters: the last pad tied for the farthest from every player, the returning one counted where it lay,
 * whoever stands on it and with no sight line asked. */
static void test_small_match(void) {
    for (int fighters = 1; fighters <= SPAWN_CROWD_FIGHTERS; ++fighters) {
        match(fighters);
        s_padCount = 3;
        pad(0, 100.0f, 100.0f);
        pad(1, 900.0f, 100.0f);
        pad(2, 100.0f, 900.0f);
        for (int i = 0; i < fighters; ++i) at(i, 100.0f, 100.0f);
        s_wall = 500.0f;
        respawn(0);
        Test_Check(stands_on_pad(0) == 2, "the last of the tied pads");
        respawn(0);
        Test_Check(stands_on_pad(0) == (fighters == 1 ? 1 : 2), "its own place counts against it");
        Test_Check(s_sweeps == 0, "no sight line is swept");
    }
    match(4);
    s_padCount = 1;
    pad(0, 100.0f, 100.0f);
    at(1, 100.0f, 100.0f);
    respawn(0);
    Test_Check(stands_on_pad(0) == 0, "a small match still takes a taken pad");
}

static void test_start(void) {
    for (int fighters = SPAWN_CROWD_FIGHTERS + 1; fighters <= SEATS; ++fighters) {
        match(fighters);
        arena(4);
        CVector3 pads[4], places[SEATS];
        const SharedPlayer *placed[SEATS];
        for (int i = 0; i < 4; ++i) pads[i] = s_pads[i].pos;
        for (int i = 0; i < fighters; ++i) {
            placed[i] = &s_players[i];
            const SpawnSpot first = G_SpawnStartSpot(&s_players[i], pads, 4, placed, places, i);
            const SpawnSpot again = G_SpawnStartSpot(&s_players[i], pads, 4, placed, places, i);
            Test_Check(first.pad == again.pad && first.beside == again.beside && first.position.x == again.position.x &&
                           first.position.z == again.position.z,
                       "the same match gives the same place");
            Test_Check(first.beside == (i >= 4), "the pads fill before any place beside one");
            places[i] = s_players[i].actor.position0 = first.position;
        }
        apart(fighters);
        Test_Check(s_sweeps == 0, "a start asks for no sight line");
    }
}

int main(void) {
    test_every_crowd();
    test_every_pad_taken();
    test_choice();
    test_small_match();
    test_start();
    puts("spawn_spacing: ok");
    return 0;
}
