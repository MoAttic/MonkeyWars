/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Warp destinations, the selection fade that loads them, ring pads and the nearest destination. */
#include "support.h"

enum { HERE_KEY = 10, AWAY_KEY = 20, MISSING_KEY = 30, LEVEL = 4, OTHER_LEVEL = 7 };

static const s32 s_keys[] = {5, HERE_KEY, AWAY_KEY};
static Shared_Placed s_points[3];

static void load_level(void) {
    s_points[0] = PLACED(-900.0f, 0.0f, 0.0f, LEVEL);
    s_points[1] = PLACED(300.0f, 40.0f, 1.5f, LEVEL);
    s_points[1].pad12 = 3;
    s_points[2] = PLACED(700.0f, 80.0f, -1.5f, OTHER_LEVEL);
    World_SetPlaced(s_keys, s_points, 3);
    g_world.level = LEVEL;
}

static void same_level_warp_keeps_motion(void) {
    World_Reset();
    load_level();
    World_SetPlayers(1);
    SharedPlayer *p = &g_players[0];
    p->actor.position1.x = 3.0f;
    p->actor.position1.y = -7.0f;
    p->velocity.z = 11.0f;
    p->movementSpeed = 13.0f;
    Player_PlacePlayerAtSpawnPoint(p, HERE_KEY, 0, 0);
    Test_Check(p->actor.position0.x == 300.0f && p->actor.position0.z == 40.0f, "destination");
    Test_Check(p->actor.yaw == 1.5f && p->weapon.yaw == 1.5f, "destination heading");
    Test_Check(p->actor.position1.x == 3.0f && p->actor.position1.y == -7.0f &&
                   p->velocity.z == 11.0f && p->movementSpeed == 13.0f,
               "placement leaves velocity and speed alone");
    Test_Check(p->actor.model != NULL && p->actor.model == p->weapon.model,
               "floor comes from the destination's section record");
    Test_Check(g_world.frozen == 0, "no level change");
}

static void a_named_place_works_as_a_warp(void) {
    CVector3 place = {-120.0f, 60.0f, 90.0f};
    World_Reset();
    load_level();
    World_SetPlayers(1);
    SharedPlayer *p = &g_players[0];
    p->actor.position1.y = -7.0f;
    p->movementSpeed = 13.0f;
    Player_PlacePlayerAt(p, &place, 0.75f);
    Test_Check(p->actor.position0.x == -120.0f && p->actor.position0.y == 60.0f && p->weapon.position0.z == 90.0f,
               "the place");
    Test_Check(p->actor.yaw == 0.75f && p->weapon.yaw == 0.75f, "the heading");
    Test_Check(p->actor.position1.y == -7.0f && p->movementSpeed == 13.0f, "the speed stays");
    Test_Check(p->actor.model == Floor_Of(&place) && p->weapon.model == p->actor.model, "the floor under the place");
    Test_Check(g_recorder.released == 1 && g_recorder.hudStarted == 1 && g_world.frozen == 0, "a placement, no level change");
}

static void other_level_and_unknown_destinations(void) {
    World_Reset();
    load_level();
    World_SetPlayers(1);
    Player_PlacePlayerAtSpawnPoint(&g_players[0], AWAY_KEY, 0, 0);
    Test_Check(g_players[0].actor.position0.x == 0.0f, "a destination elsewhere moves nobody yet");
    Test_Check(g_world.frozen == 1 && g_world.selectionValues[1] == AWAY_KEY, "warp requested");
    Test_Check(g_recorder.sounds == 0, "mode 0 is silent");
    g_world.frozen = 0;
    Player_PlacePlayerAtSpawnPoint(&g_players[0], MISSING_KEY, 0, 0);
    Test_Check(g_world.frozen == 1 && g_world.selectionValues[1] == MISSING_KEY,
               "an unknown destination falls back to a selection");
    Scene_SetSelection(&g_world, 999, 2);
    Test_Check(g_recorder.sounds == 0, "selection 999 is silent");
}

/* Runs the fade until the level load, and returns the ticks it took. */
static int run_until_load(void) {
    int ticks = 0;
    while (g_recorder.loads == 0 && ticks < 1000) {
        Scene_UpdateSelectionTransition(&g_world);
        ticks++;
    }
    Test_Check(g_recorder.loads == 1, "the level loads once");
    return ticks;
}

static void fade_resolves_the_destination(void) {
    World_Reset();
    load_level();
    g_frameElapsedTime = 0.5f;
    Scene_SetSelection(&g_world, AWAY_KEY, 1);
    Test_Check(run_until_load() == 4, "three half frames of a 1.5 frame fade, then the load");
    Test_Check(g_world.selectionFlags == 1 && g_recorder.loadLevel == OTHER_LEVEL &&
                   g_recorder.loadAllow == 1,
               "the destination's level loads");
    Test_Check(g_world.selectionSpawn.pos.x == 700.0f && g_world.selectionValues[0] == AWAY_KEY,
               "the destination is kept for the next level");
    Test_Check(g_world.frozen == 2, "fading back in");
    for (int i = 0; i < 4; i++) {
        Scene_UpdateSelectionTransition(&g_world);
    }
    Test_Check(g_world.frozen == 0 && g_world.selectionTimer == 0.0f && g_recorder.loads == 1,
               "the fade ends without a second load");
}

static void fade_is_not_restarted_by_a_second_request(void) {
    World_Reset();
    load_level();
    g_frameElapsedTime = 0.5f;
    Scene_SetSelection(&g_world, AWAY_KEY, 1);
    Scene_UpdateSelectionTransition(&g_world);
    Scene_UpdateSelectionTransition(&g_world);
    Scene_SetSelection(&g_world, HERE_KEY, 1);
    Test_Check(g_world.selectionTimer == 1.0f, "re-entry keeps the fade's progress");
    Test_Check(run_until_load() == 2 && g_recorder.loadLevel == LEVEL, "the last request wins");
}

static void unresolved_and_direct_selections(void) {
    World_Reset();
    load_level();
    g_frameElapsedTime = 1.0f;
    Scene_SetSelection(&g_world, MISSING_KEY, 0);
    Test_Check(run_until_load() == 1, "mode 0 has no fade");
    Test_Check(g_world.selectionFlags == 0 && g_recorder.loadLevel == MISSING_KEY &&
                   g_recorder.loadAllow == 0,
               "an unresolved destination is passed on as a level id without transition");
    Test_Check(g_world.frozen == 0, "mode 0 leaves nothing frozen");

    g_recorder.loads = 0;
    g_world.selectionFlags = 1;
    Scene_SetSelection(&g_world, -4 /* ~3 */, 0);
    run_until_load();
    Test_Check(g_recorder.loadLevel == 3 && g_recorder.loadAllow == 0,
               "a negative selection names its level");

    g_recorder.loads = 0;
    Scene_SetSelection(&g_world, 999, 0);
    run_until_load();
    Test_Check(g_recorder.cameraRefreshes == 1 && g_recorder.trackKey == 400,
               "selection 999 refreshes the camera");
}

typedef struct TriggerDefinition {
    s32 kind;
    char pad0[0x10];
    s32 flags;
    char pad1[8];
    f32 enterRadius, exitRadius, touchRadius;
} TriggerDefinition;

static void walk(LevelActor *actor, f32 fromX, f32 toX) {
    CVector3 before = {fromX, 0.0f, 0.0f};
    CVector3 after = {toX, 0.0f, 0.0f};
    actor->position0 = after;
    Scene_UpdateMovementTriggers(&g_world, actor, &before, &after);
}

static void ring_pad_fires_once_per_crossing(void) {
    static LevelActor pads[2];
    static LevelActor walker;
    /* Kind 1 walkers enter on 8 and exit on 0x20. */
    TriggerDefinition ring = {.kind = 6, .flags = 8U | 0x20U, .enterRadius = 50, .exitRadius = 80};
    TriggerDefinition touch = {.kind = 7, .flags = 0x10, .touchRadius = 20};
    TriggerDefinition walkerKind = {.kind = 1};
    World_Reset();
    memset(pads, 0, sizeof pads);
    memset(&walker, 0, sizeof walker);
    pads[0].definition = &ring;
    pads[1].definition = &touch;
    pads[1].position0.x = 1000.0f;
    walker.definition = &walkerKind;
    g_triggerActors = pads;
    g_world.flagged[0] = &pads[0];
    g_world.flagged[1] = &pads[1];
    g_world.flaggedCount = 2;

    walk(&walker, 200.0f, 100.0f);
    Test_Check(g_recorder.states == 0, "outside both radii");
    walk(&walker, 100.0f, 50.0f);
    Test_Check(g_recorder.states == 1 && g_recorder.stateTrigger[0] == 0 &&
                   g_recorder.stateMode[0] == 0,
               "crossing the enter radius fires, the edge included");
    for (int i = 0; i < 10; i++) {
        walk(&walker, 30.0f, 10.0f);
        walk(&walker, 10.0f, 30.0f);
        walk(&walker, 30.0f, 70.0f);
        walk(&walker, 70.0f, 30.0f);
    }
    Test_Check(g_recorder.states == 11, "only a re-crossing of the enter radius fires again");
    Test_Check(g_recorder.stateMode[10] == 0, "the band between the radii never fires the exit");
    walk(&walker, 30.0f, 90.0f);
    Test_Check(g_recorder.states == 12 && g_recorder.stateMode[11] == 1, "leaving fires the exit");
    walk(&walker, 90.0f, 90.0f);
    Test_Check(g_recorder.states == 12, "standing still fires nothing");

    walk(&walker, 1100.0f, 1010.0f);
    Test_Check(g_recorder.states == 13 && g_recorder.stateTrigger[12] == 1 &&
                   g_recorder.stateMode[12] == 1,
               "a touch pad fires inside its radius");
    pads[1].position0.y = 100.0f;
    walk(&walker, 1100.0f, 1010.0f);
    Test_Check(g_recorder.states == 13, "a touch pad out of height reach stays quiet");
    walkerKind.kind = 5;
    walk(&walker, 100.0f, 10.0f);
    Test_Check(g_recorder.states == 13, "other kinds trip nothing");
}

static void nearest_destination(void) {
    World_Reset();
    load_level();
    Shared_Placed out = {0};
    f32 position[3] = {310.0f, 0.0f, 40.0f};
    Test_Check(Scene_FindNearestPlacedObject(&g_world, position, LEVEL, &out) == HERE_KEY &&
                   out.pos.x == 300.0f,
               "nearest of the level");
    Test_Check(Scene_FindNearestPlacedObject(&g_world, position, OTHER_LEVEL, &out) == AWAY_KEY,
               "the kind filters");
    Test_Check(Scene_FindNearestPlacedObject(&g_world, position, 99, &out) == 0, "no such kind");
    /* Index 0 doubles as "none". */
    position[0] = -900.0f;
    out.pos.x = 1.0f;
    Test_Check(Scene_FindNearestPlacedObject(&g_world, position, LEVEL, &out) == 0 &&
                   out.pos.x == 1.0f,
               "the first object is never a destination");
}

void Test_Warp(void) {
    same_level_warp_keeps_motion();
    a_named_place_works_as_a_warp();
    other_level_and_unknown_destinations();
    fade_resolves_the_destination();
    fade_is_not_restarted_by_a_second_request();
    unresolved_and_direct_selections();
    ring_pad_fires_once_per_crossing();
    nearest_destination();
}
