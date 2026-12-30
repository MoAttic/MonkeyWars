/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where a fighter comes back. A crowded match never stands two fighters in each other, and a match of one to four with
 * a place for each keeps the place it always took. The real placement and choice run over a small square arena. */
#include "PORT/SPAWN_CROWD.H"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "walk_grid.h"

#include <math.h>
#include <string.h>

enum { KEY = 100, SEATS = 16, MOST_PADS = 8, SEEDS = 32 };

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
    /* A session always holds every seat. The list holds the fighters in play. */
    g_gameSession.menu[0].count = SEATS;
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
    g_gameSession.menu[0].m_ActiveList.count = fighters;
    s_wall = -1.0f;
    WalkGrid_Lay((CVector3){100.0f, 0.0f, 100.0f});
    s_sweeps = 0;
    Com_RngReseed(1);
}

/* The state of the authority stream, which tells whether anything was drawn. */
static uint64_t drawn(void) {
    return Com_RngSharedAuthority()->state;
}

static void respawn(int seat) {
    s_players[seat].health = 0;
    Player_PlacePlayerAtSpawnPoint(&s_players[seat], KEY, 0, 1);
    s_players[seat].health = 100;
}

static void apart(int fighters) {
    for (int i = 0; i < fighters; ++i) {
        const CVector3 *one = &s_players[i].actor.position0;
        Test_Check(one->x >= 0.0f && one->x <= SIDE && one->z >= 0.0f && one->z <= SIDE,
                   "a fighter stands on the floor");
        for (int j = 0; j < i; ++j) {
            const CVector3 *other = &s_players[j].actor.position0;
            Test_Check(hypotf(one->x - other->x, one->z - other->z) >= SPAWN_CLEAR_ACROSS,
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

/* A round start of every size that is crowded on two to eight pads, then deaths and returns in a fixed scramble. */
static void test_every_crowd(void) {
    for (int fighters = 2; fighters <= SEATS; ++fighters) {
        for (int pads = 2; pads <= MOST_PADS; pads += 2) {
            match(fighters);
            arena(pads);
            if (!G_SpawnCrowded(pads)) continue;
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

/* Whether a fighter stands on a point of the graph, and which. */
static int stands_on_point(int seat) {
    const CVector3 *here = &s_players[seat].actor.position0;
    for (int i = 0; i < WALK_GRID_POINTS; ++i) {
        const CVector3 *point = &s_walkPoints.list[i].position;
        if (here->x == point->x && here->z == point->z) return i;
    }
    return -1;
}

static void test_every_pad_taken(void) {
    unsigned long long points = 0;
    for (int seed = 0; seed < SEEDS; ++seed) {
        match(5);
        arena(4);
        for (int i = 0; i < 4; ++i) at(i + 1, s_pads[i].pos.x, s_pads[i].pos.z);
        Com_RngReseed((uint64_t)seed);
        respawn(0);
        apart(5);
        Test_Check(stands_on_point(0) >= 0, "with every pad taken a fighter comes back on a walk point");
        Test_Check(s_players[0].actor.position0.y == 51.2f, "as far above the floor as a pad, so it lands on it");
        points |= 1ull << (unsigned)stands_on_point(0);
    }
    Test_Check((points & (points - 1)) != 0, "not always the same one");

    /* Only one point is left where one can stand: the others are wet, a lift, a teleporter or reached by no walk. */
    match(2);
    s_padCount = 1;
    pad(0, 100.0f, 100.0f);
    at(1, 100.0f, 100.0f);
    for (int i = 0; i < WALK_GRID_POINTS; ++i) s_walkPoints.list[i].attributes = (i % 2 ? 0x10u : 0x20u) << 16u;
    s_walkPoints.list[3].attributes = s_walkPoints.list[14].attributes = 0;
    s_walkPoints.list[20].attributes = s_walkPoints.list[30].attributes = 0;
    s_walkLinks.list[13].kind = 5;
    s_walkLinks.list[19].kind = 9;
    s_walkLinks.list[29].kind = s_walkLinks.list[30].kind = 3;
    respawn(0);
    Test_Check(stands_on_point(0) == 3, "nobody comes back in water, on a lift, on a teleporter or off the walks");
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

/* One to four fighters with a pad for each: the last pad tied for the farthest from every player, the returning one
 * counted where it lay, whoever stands on it, with no sight line asked and nothing drawn. */
static void test_small_match(void) {
    for (int fighters = 1; fighters <= 4; ++fighters) {
        match(fighters);
        s_padCount = 4;
        pad(0, 100.0f, 100.0f);
        pad(1, 900.0f, 100.0f);
        pad(2, 100.0f, 900.0f);
        pad(3, 300.0f, 300.0f);
        for (int i = 0; i < fighters; ++i) at(i, 100.0f, 100.0f);
        s_wall = 500.0f;
        const uint64_t before = drawn();
        respawn(0);
        Test_Check(stands_on_pad(0) == 2, "the last of the tied pads");
        respawn(0);
        Test_Check(stands_on_pad(0) == 1, "its own place counts against it");
        Test_Check(s_sweeps == 0, "no sight line is swept");
        Test_Check(drawn() == before, "a small match draws nothing");
    }
}

/* Four fighters or fewer on fewer pads: the free pad first, then a place beside one, never a taken one. */
static void test_overflow(void) {
    for (int fighters = 2; fighters <= 4; ++fighters) {
        match(fighters);
        s_padCount = 1;
        pad(0, 512.0f, 512.0f);
        for (int i = 0; i < fighters; ++i) {
            respawn(i);
            Test_Check((stands_on_pad(i) == 0) == (i == 0), "the first takes the pad and the others stand beside it");
        }
        apart(fighters);
    }
    match(1);
    s_padCount = 1;
    pad(0, 512.0f, 512.0f);
    Test_Check(!G_SpawnCrowded(1), "one fighter on one pad is no crowd");
    g_gameSettings.local = 0;
    g_gameSession.menu[0].m_ActiveList.count = SEATS;
    Test_Check(!G_SpawnCrowded(1), "a single player game is never crowded");
}

/* The seed of the match decides the pad, among the far ones alone. */
static void test_draw(void) {
    unsigned pads = 0;
    for (int seed = 0; seed < SEEDS; ++seed) {
        int first = -1;
        for (int run = 0; run < 2; ++run) {
            match(5);
            s_padCount = 5;
            for (int i = 0; i < 5; ++i) pad(i, 200.0f * (float)(i + 1), 100.0f);
            at(1, 0.0f, 100.0f);
            Com_RngReseed((uint64_t)seed);
            respawn(0);
            const int here = stands_on_pad(0);
            Test_Check(run == 0 || here == first, "the same seed gives the same pad");
            first = here;
        }
        Test_Check(first >= 2, "one of the three farthest pads");
        pads |= 1u << (unsigned)first;
    }
    Test_Check(pads == 0x1Cu, "each of them comes up");
}

static void test_start(void) {
    for (int fighters = 5; fighters <= SEATS; ++fighters) {
        match(fighters);
        arena(4);
        SpawnSeated seated = {.count = 0};
        for (int i = 0; i < fighters; ++i) {
            SpawnSeated replay = seated;
            Com_RngReseed((uint64_t)i);
            const SpawnPlace again = G_SpawnStart(&s_players[i], s_pads, 4, &replay);
            Com_RngReseed((uint64_t)i);
            const SpawnPlace place = G_SpawnStart(&s_players[i], s_pads, 4, &seated);
            Test_Check(place.start == again.start && place.at.x == again.at.x && place.at.z == again.at.z,
                       "the same match gives the same place");
            Test_Check(place.beside == (i >= 4) && !place.shared, "the pads fill before any place beside one");
            Test_Check(seated.count == i + 1, "the fighter joins the seated ones");
            s_players[i].actor.position0 = place.at;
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
    test_overflow();
    test_draw();
    test_start();
    puts("spawn_crowd: ok");
    return 0;
}
