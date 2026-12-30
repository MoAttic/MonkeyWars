/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Multiplayer spawn selection: the point whose nearest living player is farthest wins. */
#include <math.h>

#include "PORT/SPAWN_CROWD.H"
#include "support.h"
#include "spawn_crowd/walk_grid.h"

enum { FFA_KEY = 100, RED_KEY = 201, BLUE_KEY = 202, BOT_KEY = 3101, MISSING_KEY = 555 };
enum { FFA_POINTS = 10, TEAM_POINTS = 2 };

static const s32 s_keys[] = {FFA_KEY, FFA_KEY, FFA_KEY,  FFA_KEY,  FFA_KEY,
                             FFA_KEY, FFA_KEY, FFA_KEY,  FFA_KEY,  FFA_KEY,
                             RED_KEY, RED_KEY, BLUE_KEY, BLUE_KEY, BOT_KEY};
enum { PLACED_COUNT = sizeof s_keys / sizeof s_keys[0] };
static Shared_Placed s_points[PLACED_COUNT];

static void load_level(void) {
    /* Uneven spacing, so no two points are the same distance from an occupant. */
    for (int i = 0; i < FFA_POINTS; i++) {
        s_points[i] = PLACED(100.0f + (f32)(i * i) * 37.0f, (f32)i * 11.0f, 0.1f * (f32)i, 0);
    }
    for (int i = 0; i < TEAM_POINTS; i++) {
        s_points[FFA_POINTS + i] = PLACED(-5000.0f - (f32)i * 700.0f, 0.0f, 1.0f, 0);
        s_points[FFA_POINTS + TEAM_POINTS + i] = PLACED(9000.0f + (f32)i * 700.0f, 0.0f, -1.0f, 0);
    }
    s_points[PLACED_COUNT - 1] = PLACED(0.0f, -4000.0f, 2.0f, 9);
    World_SetPlaced(s_keys, s_points, PLACED_COUNT);
    g_gameSettings.local = 1;
}

static f32 nearest_player(const CVector3 *point, int players) {
    f32 nearest = INFINITY;
    for (int i = 0; i < players; i++) {
        const CVector3 *p = &g_players[i].actor.position0;
        f32 d =
            sqrtf((point->x - p->x) * (point->x - p->x) + (point->y - p->y) * (point->y - p->y) +
                  (point->z - p->z) * (point->z - p->z));
        nearest = d < nearest ? d : nearest;
    }
    return nearest;
}

/* Index of the group's point that is farthest from every player, judged before the placement. */
static int expected_point(int first, int count, int players) {
    int best = first;
    for (int i = first + 1; i < first + count; i++) {
        if (nearest_player(&s_points[i].pos, players) >
            nearest_player(&s_points[best].pos, players)) {
            best = i;
        }
    }
    return best;
}

static int same_point(const CVector3 *a, const CVector3 *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static void check_placed_at(const SharedPlayer *player, int point) {
    Test_Check(same_point(&player->actor.position0, &s_points[point].pos),
               "body stands on the chosen point");
    Test_Check(same_point(&player->weapon.position0, &s_points[point].pos),
               "weapon stands on the chosen point");
    Test_Check(player->actor.yaw == s_points[point].heading &&
                   player->weapon.yaw == s_points[point].heading,
               "body and weapon face the point's heading");
    Test_Check(player->actor.model == Floor_Of(&s_points[point].pos) &&
                   player->weapon.model == player->actor.model,
               "body and weapon take the floor under the point");
    Test_Check(player->aiController->current == (s32)s_points[point].pos.x,
               "navigation starts from the point");
}

static void free_for_all_with_humans_and_bots(void) {
    for (int humans = 1; humans <= 4; humans++) {
        for (int bots = 0; bots <= 4; bots++) {
            const int players = humans + bots;
            World_Reset();
            load_level();
            World_SetPlayers(players);
            const int crowded = SpawnChoice_IsCrowd(players, FFA_POINTS);
            for (int i = 0; i < players; i++) {
                g_players[i].computerControlled = i >= humans;
                g_players[i].health = 100;
            }
            for (int i = 0; i < players; i++) {
                const int expected = expected_point(0, FFA_POINTS, players);
                Player_PlacePlayerAtSpawnPoint(&g_players[i], FFA_KEY, 0, 1);
                if (!crowded) {
                    check_placed_at(&g_players[i], expected);
                }
                /* The players of a crowded match still to be placed stand at the origin, away from every point. */
                for (int j = 0; j < i; j++) {
                    const CVector3 *one = &g_players[i].actor.position0, *other = &g_players[j].actor.position0;
                    Test_Check(crowded ? hypotf(one->x - other->x, one->z - other->z) >= SPAWN_CLEAR_ACROSS
                                       : !same_point(one, other),
                               "no two players share a point while points are free");
                }
            }
            Test_Check(g_recorder.released == players && g_recorder.hudStarted == players,
                       "each placement releases handles and starts the HUD once");
            Test_Check(g_world.frozen == 0 && g_recorder.sounds == 0, "no fallback");
        }
    }
}

static void teams_use_only_their_own_points(void) {
    World_Reset();
    load_level();
    World_SetPlayers(2);
    for (int round = 0; round < 6; round++) {
        for (int i = 0; i < 2; i++) {
            const int red = i == 0;
            const int first = FFA_POINTS + (red ? 0 : TEAM_POINTS);
            const int expected = expected_point(first, TEAM_POINTS, 2);
            Player_PlacePlayerAtSpawnPoint(&g_players[i], red ? RED_KEY : BLUE_KEY, 0, 1);
            check_placed_at(&g_players[i], expected);
        }
    }
}

static void enemy_avoidance_and_self_occupancy(void) {
    World_Reset();
    load_level();
    World_SetPlayers(2);
    g_players[1].actor.position0 = s_points[FFA_POINTS - 1].pos;
    Player_PlacePlayerAtSpawnPoint(&g_players[0], FFA_KEY, 0, 1);
    Test_Check(g_players[0].actor.position0.x != s_points[FFA_POINTS - 1].pos.x,
               "the enemy's point is avoided");
    /* The respawning player's own old position counts as occupied. */
    World_SetPlayers(1);
    g_players[0].actor.position0 = s_points[FFA_POINTS - 1].pos;
    const int expected = expected_point(0, FFA_POINTS, 1);
    Player_PlacePlayerAtSpawnPoint(&g_players[0], FFA_KEY, 0, 1);
    Test_Check(expected != FFA_POINTS - 1, "own position pushes the spawn away");
    check_placed_at(&g_players[0], expected);
}

/* Three players on two points that are both taken: the third stands on the floor near one, not always the same. */
static void all_points_contested(void) {
    CVector3 first = {0};
    int moved = 0;
    for (int seed = 1; seed <= 32; seed++) {
        World_Reset();
        load_level();
        World_SetPlayers(3);
        WalkGrid_Lay((CVector3){-5800.0f, 0.0f, -300.0f});
        g_players[1].health = g_players[2].health = 100;
        g_players[1].actor.position0 = s_points[FFA_POINTS].pos;
        g_players[2].actor.position0 = s_points[FFA_POINTS + 1].pos;
        Com_RngReseed((uint64_t)seed);
        Player_PlacePlayerAtSpawnPoint(&g_players[0], RED_KEY, 0, 1);
        const CVector3 place = g_players[0].actor.position0;
        Test_Check(place.x < 0.0f, "the player is placed among its own points");
        for (int i = 1; i < 3; i++) {
            const CVector3 *other = &g_players[i].actor.position0;
            Test_Check(hypotf(place.x - other->x, place.z - other->z) >= SPAWN_CLEAR_ACROSS,
                       "nobody comes back into a player");
        }
        Test_Check(g_players[0].actor.yaw == s_points[FFA_POINTS].heading, "the point gives the heading");
        if (seed == 1) {
            first = place;
        }
        moved += !same_point(&first, &place);
        Com_RngReseed((uint64_t)seed);
        Player_PlacePlayerAtSpawnPoint(&g_players[0], RED_KEY, 0, 1);
        Test_Check(same_point(&place, &g_players[0].actor.position0), "the same seed gives the same place");
    }
    Test_Check(moved > 0, "another seed gives another place");
}

static void missing_key_falls_back_to_a_selection(void) {
    World_Reset();
    load_level();
    World_SetPlayers(1);
    g_players[0].actor.position0.x = 12.0f;
    g_players[0].actor.yaw = 0.5f;
    Player_PlacePlayerAtSpawnPoint(&g_players[0], MISSING_KEY, 2, 1);
    Test_Check(g_players[0].actor.position0.x == 12.0f && g_players[0].actor.yaw == 0.5f,
               "an unknown key moves nobody");
    Test_Check(g_world.frozen == 1 && g_world.selectionState == 2 &&
                   g_world.selectionValues[1] == MISSING_KEY,
               "an unknown key asks for a selection");
    Test_Check(g_recorder.sounds == 1 && g_recorder.lastSound == 540, "warp cue plays once");
    Test_Check(g_recorder.hudStarted == 0, "no HUD start without a spawn");
    Test_Check(g_controllers[0].current == 12, "navigation stays with the player");
}

static void round_start_picks_the_key(void) {
    World_Reset();
    load_level();
    World_SetPlayers(2);
    g_world.level = 9;
    g_players[0].slot = 12;
    g_players[0].computerControlled = 1;
    g_players[0].currentItem = RED_KEY;
    g_players[1].slot = 12;
    g_players[1].currentItem = BLUE_KEY;
    Player_PlacePlayerForRound(&g_players[0]);
    Player_PlacePlayerForRound(&g_players[1]);
    check_placed_at(&g_players[0], PLACED_COUNT - 1);
    Test_Check(g_players[1].actor.position0.x >= 9000.0f, "a human in slot 12 keeps its own key");
    Test_Check(g_players[0].runType == 1 && g_players[1].runType == 1, "multiplayer run type");
}

void Test_Spawn(void) {
    free_for_all_with_humans_and_bots();
    teams_use_only_their_own_points();
    enemy_avoidance_and_self_occupancy();
    all_points_contested();
    missing_key_falls_back_to_a_selection();
    round_start_picks_the_key();
}
