/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw of a place in a crowded match over a mocked arena: a few places, and a wall that hides them. */
#include "PORT/SPAWN_CHOICE.H"

#include "test_check.h"

#include <math.h>
#include <string.h>

enum { SEEDS = 64, MOST_OTHERS = 64, MOST_FLOOR = 200 };

static CVector3 s_starts[SPAWN_STARTS_MOST], s_floor[MOST_FLOOR];
static SpawnOther s_others[MOST_OTHERS];
static SpawnQuestion s_match;
static float s_wall;
static int s_looks;

static bool level_seen(void *game, int other, CVector3 at) {
    ++s_looks;
    Test_Check(s_others[other].foe, "only a foe is asked what it sees");
    (void)game;
    return (s_others[other].at.x - s_wall) * (at.x - s_wall) >= 0.0f;
}

/* An empty arena in which nobody sees anything. */
static void fresh(void) {
    s_wall = 1.0e9f;
    s_looks = 0;
    s_match = (SpawnQuestion){.starts = s_starts, .floor = s_floor, .others = s_others};
}
static void start(float x, float z) {
    s_starts[s_match.startCount++] = (CVector3){x, 0.0f, z};
}
static void ground(float x, float z) {
    s_floor[s_match.floorCount++] = (CVector3){x, 0.0f, z};
}
static void other(float x, float z, bool foe) {
    s_others[s_match.otherCount++] = (SpawnOther){{x, 0.0f, z}, foe};
}

static SpawnPlace draw(int seed) {
    MoTechRng random;
    motech_rng_seed(&random, (uint64_t)seed, 0);
    return SpawnChoice_Draw(&s_match, &random);
}

static bool stands_free(CVector3 at) {
    for (int i = 0; i < s_match.otherCount; ++i) {
        if (hypotf(s_others[i].at.x - at.x, s_others[i].at.z - at.z) < SPAWN_CLEAR_ACROSS) return false;
    }
    return true;
}

/* The start places that come up over many seeds, a bit for each. */
static unsigned drawn(void) {
    unsigned starts = 0;
    for (int seed = 0; seed < SEEDS; ++seed) {
        const SpawnPlace place = draw(seed);
        Test_Check(!place.beside && !place.shared, "a free start place is taken");
        starts |= 1u << (unsigned)place.start;
    }
    return starts;
}

static void test_crowd(void) {
    Test_Check(!SpawnChoice_IsCrowd(1, 1) && !SpawnChoice_IsCrowd(4, 4) && !SpawnChoice_IsCrowd(4, 64),
               "four fighters with a place each are no crowd");
    Test_Check(SpawnChoice_IsCrowd(5, 64) && SpawnChoice_IsCrowd(16, 8), "more than four are");
    Test_Check(SpawnChoice_IsCrowd(2, 1) && SpawnChoice_IsCrowd(4, 3), "and so are more than the places");
}

static void test_farthest(void) {
    fresh();
    for (int i = 1; i <= 5; ++i) start(200.0f * (float)i, 100.0f);
    other(0.0f, 100.0f, true);
    Test_Check(drawn() == 0x1Cu, "each of the three farthest comes up and no other");

    fresh();
    start(520.0f, 0.0f);
    start(1200.0f, 0.0f);
    start(1100.0f, 0.0f);
    other(0.0f, 0.0f, true);
    Test_Check(drawn() == 6u, "a place under half as far stays out");

    fresh();
    for (int i = 0; i < 8; ++i) start(100.0f * (float)i, 50.0f);
    Test_Check(drawn() == 0xFFu, "with nobody there every place comes up");
}

static void test_trouble(void) {
    fresh();
    s_match.seen = level_seen;
    s_wall = 300.0f;
    start(1200.0f, 100.0f);
    start(50.0f, 100.0f);
    other(600.0f, 100.0f, true);
    Test_Check(drawn() == 2u, "an unseen place beats a farther one in sight");
    s_others[0].at.x = 400.0f;
    Test_Check(drawn() == 1u, "a seen place beats one with a foe near");
    s_starts[0].x = 800.0f;
    Test_Check(drawn() == 2u, "of two with a foe near the unseen one wins");
    s_match.startCount = 1;
    Test_Check(drawn() == 1u, "and one with all the trouble is still taken");
}

static void test_team_mate(void) {
    fresh();
    start(100.0f, 100.0f);
    start(900.0f, 900.0f);
    other(900.0f, 600.0f, false);
    Test_Check(drawn() == 1u, "without a foe the place farther from the team mate wins");
    other(100.0f, 250.0f, true);
    Test_Check(drawn() == 2u, "a near team mate is no threat beside a foe");
    s_others[0].at.z = 900.0f;
    Test_Check(drawn() == 1u, "but nobody comes back into it");
}

static void test_storeys(void) {
    fresh();
    start(500.0f, 500.0f);
    ground(700.0f, 500.0f);
    other(500.0f, 500.0f, true);
    s_others[0].at.y = SPAWN_CLEAR_HEIGHT;
    Test_Check(!draw(1).beside, "a fighter on another storey takes no room");
    s_others[0].at.y = SPAWN_CLEAR_HEIGHT - 1.0f;
    Test_Check(draw(1).beside, "one just above does");
}

static void test_few_looks(void) {
    fresh();
    s_match.seen = level_seen;
    s_wall = 50.0f;
    for (int i = 1; i <= 10; ++i) start(600.0f + 10.0f * (float)i, 0.0f);
    other(0.0f, 0.0f, true);
    (void)draw(1);
    Test_Check(s_looks == 3, "only the places the draw takes from are looked at");
}

/* Four taken start places and floor near and far. */
static void test_beside(void) {
    fresh();
    for (int i = 0; i < 4; ++i) {
        const float x = i % 2 ? 3000.0f : 0.0f, z = i < 2 ? 0.0f : 3000.0f;
        start(x, z);
        other(x, z, true);
        ground(x + 60.0f, z);
        ground(x + 300.0f, z);
        ground(x, z + 310.0f);
        ground(x + 900.0f, z);
    }
    bool moved = false;
    const SpawnPlace first = draw(0);
    for (int seed = 0; seed < SEEDS; ++seed) {
        const SpawnPlace place = draw(seed);
        const CVector3 from = s_starts[place.start];
        const float away = hypotf(place.at.x - from.x, place.at.z - from.z);
        Test_Check(place.beside && !place.shared && stands_free(place.at),
                   "with every start place taken it is free floor");
        Test_Check(away >= 300.0f && away <= 310.0f, "near its start place and not farther out than needed");
        moved = moved || place.at.x != first.at.x || place.at.z != first.at.z;
    }
    Test_Check(moved, "not always the same");
}

/* The look goes farther out until it finds something, and a place out of sight wins there too. */
static void test_far_floor(void) {
    fresh();
    s_match.seen = level_seen;
    start(0.0f, 0.0f);
    other(0.0f, 0.0f, true);
    ground(5000.0f, 0.0f);
    Test_Check(draw(1).beside && draw(1).at.x == 5000.0f, "floor far away is better than none");
    ground(-5000.0f, 0.0f);
    s_wall = -100.0f;
    for (int seed = 0; seed < SEEDS; ++seed) Test_Check(draw(seed).at.x == -5000.0f, "the unseen floor wins");
}

/* More floor than a list holds keeps the farthest of it. */
static void test_much_floor(void) {
    fresh();
    start(0.0f, 0.0f);
    other(0.0f, 0.0f, true);
    for (int i = 0; i < MOST_FLOOR; ++i) ground(105.0f + 2.0f * (float)i, 0.0f);
    unsigned found = 0;
    for (int seed = 0; seed < SEEDS; ++seed) {
        const float x = draw(seed).at.x;
        Test_Check(x >= 499.0f && x <= 503.0f, "one of the three farthest");
        found |= 1u << (unsigned)((x - 499.0f) / 2.0f);
    }
    Test_Check(found == 7u, "each of them comes up");
}

static void test_shared(void) {
    fresh();
    start(100.0f, 100.0f);
    start(900.0f, 900.0f);
    other(100.0f, 110.0f, true);
    other(900.0f, 950.0f, true);
    ground(900.0f, 940.0f);
    MoTechRng random;
    motech_rng_seed(&random, 1, 0);
    const uint64_t before = random.state;
    const SpawnPlace place = SpawnChoice_Draw(&s_match, &random);
    Test_Check(place.shared && place.start == 1, "without free floor the roomiest start place is shared");
    Test_Check(random.state == before, "and nothing is drawn");
}

static void test_every_match(void) {
    for (int fighters = 2; fighters <= 16; ++fighters) {
        for (int starts = 1; starts <= 8; ++starts) {
            fresh();
            for (int i = 0; i < starts; ++i) start(256.0f + 170.0f * (float)(i % 4), i < 4 ? 320.0f : 704.0f);
            for (int x = 0; x < 6; ++x) {
                for (int z = 0; z < 6; ++z) ground(100.0f + 160.0f * (float)x, 100.0f + 160.0f * (float)z);
            }
            for (int i = 0; i < fighters && SpawnChoice_IsCrowd(fighters, starts); ++i) {
                const SpawnPlace place = draw(fighters * 64 + i), again = draw(fighters * 64 + i);
                Test_Check(place.at.x == again.at.x && place.at.z == again.at.z, "the same seed gives the same place");
                Test_Check(!place.shared && stands_free(place.at), "nobody stands in another");
                other(place.at.x, place.at.z, true);
            }
        }
    }
}

int main(void) {
    test_crowd();
    test_farthest();
    test_trouble();
    test_team_mate();
    test_storeys();
    test_few_looks();
    test_beside();
    test_far_floor();
    test_much_floor();
    test_shared();
    test_every_match();
    puts("spawn_places: ok");
    return 0;
}
