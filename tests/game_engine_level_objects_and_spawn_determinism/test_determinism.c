/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One scripted match at several tick rates: a walker crosses a pad, warps, fades, respawns and
 * leaves a prop behind. Runs over memory poisoned two ways must agree bit for bit. */
#include "support.h"

#include "COMMON/GAMEPLAY_CAMERA.H"

enum { PAD_KEY = 1, SPAWN_KEY = 2, SPAWN_POINTS = 6, DEST_LEVEL = 3 };

typedef struct PadDefinition {
    s32 kind;
    char pad0[0x10];
    s32 flags;
    char pad1[8];
    f32 enterRadius, exitRadius, touchRadius;
} PadDefinition;

typedef struct Inputs {
    uint64_t seed;
    int hz;
    f32 enemyX;
} Inputs;

/* Leaves a known pattern where the next calls' frames will be. */
__attribute__((noinline)) static void poison_stack(unsigned char fill) {
    volatile unsigned char scratch[16384];
    for (size_t i = 0; i < sizeof scratch; i++) {
        scratch[i] = fill;
    }
}

static uint64_t digest_player(uint64_t digest, const SharedPlayer *p) {
    DIGEST(digest, p->actor.position0);
    DIGEST(digest, p->actor.yaw);
    DIGEST(digest, p->weapon.position0);
    DIGEST(digest, p->health);
    DIGEST(digest, p->movementSpeed);
    DIGEST(digest, p->velocity);
    DIGEST(digest, p->locked);
    DIGEST(digest, p->aiController->current);
    return digest;
}

static uint64_t run(Inputs inputs, unsigned char fill) {
    static LevelActor pad;
    static PadDefinition padKind, walkerKind;
    s32 keys[1 + SPAWN_POINTS];
    Shared_Placed points[1 + SPAWN_POINTS];
    uint64_t digest = UINT64_C(0xcbf29ce484222325);

    World_Reset();
    Com_RngReseed(inputs.seed);
    keys[0] = PAD_KEY;
    points[0] = PLACED(-400.0f, 0.0f, 0.75f, DEST_LEVEL);
    for (int i = 0; i < SPAWN_POINTS; i++) {
        keys[1 + i] = SPAWN_KEY;
        /* Mirrored pairs, so ties happen and the draw matters. */
        const int rank = 1 + (i / 2);
        const f32 side = i % 2 != 0 ? -300.0f : 300.0f;
        points[1 + i] = PLACED(side * (f32)rank, 0.0f, (f32)i * 0.3f, DEST_LEVEL);
    }
    World_SetPlaced(keys, points, 1 + SPAWN_POINTS);
    World_SetPlayers(3);
    g_gameSettings.local = 1;
    g_players[1].actor.position0.x = inputs.enemyX;
    g_players[2].computerControlled = 1;

    memset(&pad, 0, sizeof pad);
    memset(&padKind, 0, sizeof padKind);
    memset(&walkerKind, 0, sizeof walkerKind);
    padKind.kind = 6;
    padKind.flags = 8;
    padKind.enterRadius = 40.0f;
    walkerKind.kind = 1;
    pad.definition = &padKind;
    g_world.flagged[0] = &pad;
    g_world.flaggedCount = 1;
    g_triggerActors = &pad;

    SharedPlayer *walker = &g_players[0];
    walker->actor.definition = NULL;
    walker->actor.position0.x = -200.0f;
    g_frameElapsedTime = 30.0f / (f32)inputs.hz;

    /* 300 units a second toward the pad. */
    const f32 step = 300.0f / (f32)inputs.hz;
    int ticks = 0;
    while (g_recorder.states == 0 && ticks < 4000) {
        CVector3 before = walker->actor.position0;
        CVector3 after = before;
        after.x += before.x > 0.0f ? -step : step;
        walker->actor.position0 = after;
        walker->actor.definition = &walkerKind;
        poison_stack(fill);
        Scene_UpdateMovementTriggers(&g_world, &walker->actor, &before, &after);
        walker->actor.definition = NULL;
        DIGEST(digest, walker->actor.position0);
        ticks++;
    }
    Test_Check(g_recorder.states == 1, "the walker reaches the pad once");
    DIGEST(digest, ticks);

    Scene_SetSelection(&g_world, PAD_KEY, 2);
    for (int tick = 0; tick < 4000 && g_world.frozen != 0; tick++) {
        poison_stack(fill);
        Scene_UpdateSelectionTransition(&g_world);
        DIGEST(digest, g_world.selectionTimer);
        DIGEST(digest, g_world.frozen);
    }
    Test_Check(g_world.frozen == 0 && g_recorder.loads == 1, "the warp completes");
    DIGEST(digest, g_recorder.loadLevel);
    DIGEST(digest, g_world.selectionSpawn.pos);
    DIGEST(digest, g_world.selectionSpawn.heading);

    for (int round = 0; round < 4; round++) {
        for (int i = 0; i < 3; i++) {
            SharedPlayer *p = &g_players[i];
            memset(&p->health, fill, sizeof p->health);
            memset(&p->movementSpeed, fill, sizeof p->movementSpeed);
            memset(&p->velocity, fill, sizeof p->velocity);
            memset(&p->locked, fill, sizeof p->locked);
            p->currentItem = SPAWN_KEY;
            poison_stack(fill);
            Player_PlacePlayerForRound(p);
            digest = digest_player(digest, p);
        }
    }

    StaticModelAnimationDescriptor model = {.key = 1, .key2 = -1, .period = 20000};
    PlacedProp prop;
    GameplayCamera camera;
    memset(&prop, fill, sizeof prop);
    memset(&camera, 0, sizeof camera);
    prop.model = &model;
    prop.position = (CVector3){0.0f, 0.0f, 0.0f};
    prop.flags = 0;
    prop.fade = 0;
    for (int tick = 0; tick < inputs.hz; tick++) {
        camera.position.x += step;
        poison_stack(fill);
        const s32 visible = Statinst_UpdateDistanceFade(&prop, &camera);
        DIGEST(digest, visible);
        DIGEST(digest, prop.fade);
        DIGEST(digest, prop.flags);
        DIGEST(digest, prop.animationTimer);
    }
    return digest;
}

void Test_Determinism(void) {
    static const int rates[] = {37, 60, 144, 984};
    enum { RATES = sizeof rates / sizeof rates[0] };
    uint64_t digests[RATES];
    for (int i = 0; i < RATES; i++) {
        const Inputs inputs = {.seed = 11, .hz = rates[i], .enemyX = 250.0f};
        digests[i] = run(inputs, 0xA5);
        Test_Check(digests[i] == run(inputs, 0x5A), "poisoned runs agree");
        for (int j = 0; j < i; j++) {
            Test_Check(digests[i] != digests[j], "tick rates differ");
        }
        Inputs moved = inputs;
        moved.enemyX = -900.0f;
        const uint64_t other = run(moved, 0xA5);
        Test_Check(other == run(moved, 0x5A), "poisoned runs agree with a moved enemy");
        Test_Check(other != digests[i], "a moved enemy changes the match");
    }
}
