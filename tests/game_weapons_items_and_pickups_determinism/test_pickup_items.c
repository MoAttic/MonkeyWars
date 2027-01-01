/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickups: every row of the real tables taken and refused, spawned and placed pickups collected
 * once, the wait before a dead player returns and what a new round takes away. */
#include "COMMON/RESULTS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/PLAYER_OVERLAY.H"
#include "fixture.h"

#include <stddef.h>
extern double g_tickSeconds;

extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern void Pickup_TryCollectActor(void *actor, void *pickup);
extern void Player_ResetRespawnedPlayer(SharedPlayer *player);
extern void Player_ResetPlayerWeapons(SharedPlayer *player);
extern void Playerai_StartDamageTimer(void *player, f32 target, f32 rate, void *source, int tag);
extern void Playerai_UpdateDamageTimers(void *player, f32 frameStep);

_Static_assert(offsetof(struct EffectSlot, flags) == offsetof(SceneEffect, flags),
               "one record, two views");
_Static_assert(offsetof(struct EffectSlot, state) == offsetof(SceneEffect, state),
               "one record, two views");

enum { SPAWNED = 8, COLLECTED = 1, RESPAWN_FRAMES = 76 };

/** Whether the player may touch an item, then takes it when allowed. */
static s32 touch(Det *det, SharedPlayer *player, void *target, s32 id) {
    LevelActor prop;
    memset(&prop, 0, sizeof prop);
    prop.kind = 1;
    Stub_SetItem(id);
    const s32 allowed = Pickup_CanCollect(&prop, player);
    const s32 taken = allowed ? Pickup_DispatchHandler(player, target, id) : 0;
    Det_Int(det, id);
    Det_Int(det, allowed);
    Det_Int(det, taken);
    Fixture_Digest(det, player);
    return taken;
}

/** Gives a player at half health with no ammunition and an empty wheel. */
static SharedPlayer *wounded(void) {
    SharedPlayer *player = &g_fixPlayers[0];
    g_gameSettings.controllerMode = 2; /* a Trial of the cartridge takes all ammunition */
    player->health = FIX_MAX_HEALTH / 2;
    memset(player->ammo, 0, sizeof player->ammo);
    for (int i = 0; i < 22; i++) {
        player->slots[i].category = -1;
        player->slots[i].kind = 0;
    }
    return player;
}

static void check_rows(Det *det) {
    for (int i = 0; i < PICKUP_HEALTH_COUNT; i++) {
        SharedPlayer *player = wounded();
        Test_Check(touch(det, player, nullptr, g_pickupHealthDefinitions[i].head.id) == 1,
                   "a wounded player heals");
        player->health = FIX_MAX_HEALTH;
        Test_Check(touch(det, player, nullptr, g_pickupHealthDefinitions[i].head.id) == 0,
                   "full health refuses");
    }
    for (int i = 0; i < PICKUP_WEAPON_COUNT; i++) {
        const PickupWeaponRow *row = &g_pickupWeaponDefinitions[i];
        SharedPlayer *player = wounded();
        Test_Check(touch(det, player, nullptr, row->head.id) == 1,
                   "an empty class takes ammunition");
        player->ammo[row->ammoSlot] = FIX_CAPACITY;
        Test_Check(touch(det, player, nullptr, row->head.id) == 0, "a full class refuses");
    }
    for (int i = 0; i < PICKUP_POWERUP_COUNT; i++) {
        const PickupPowerupRow *row = &g_pickupPowerupDefinitions[i];
        SharedPlayer *player = wounded();
        Test_Check(touch(det, player, nullptr, row->head.id) == 1, "a power weapon is taken");
        Test_Check(touch(det, player, nullptr, row->head.id) == 0, "a held power weapon refuses");
    }
    for (int i = 0; i < PICKUP_BUNDLE_COUNT; i++) {
        PickupBundleRow *row = &g_pickupAmmoDefinitions[i];
        SharedPlayer *player = wounded();
        for (int slot = 0; slot < 3; slot++) {
            row->ammo[slot] = (s16)(i + slot + 1);
        }
        Test_Check(touch(det, player, nullptr, row->head.id) == 1, "a pack is taken");
        memset(row->ammo, 0, sizeof row->ammo);
    }
    /* Lives, armour and timed effects are handed out, never touched. */
    for (int i = 0; i < PICKUP_LIFE_COUNT; i++) {
        SharedPlayer *player = wounded();
        Test_Check(touch(det, player, nullptr, g_pickupLifeDefinitions[i].head.id) == 0,
                   "a life is not touched");
        Test_Check(Pickup_DispatchHandler(player, nullptr, g_pickupLifeDefinitions[i].head.id) == 1,
                   "a life is given");
        Fixture_Digest(det, player);
    }
    static struct {
        ActorDefinitionHeader header;
        void *payload;
    } collected;
    static _Alignas(8) u8 payload[36];
    const f32 amount = 2.5f;
    memcpy(&payload[32], &amount, sizeof amount);
    collected.payload = payload;
    for (s32 id = 1800; id <= 1803; id++) {
        SharedPlayer *player = wounded();
        player->shield = 0.0f;
        player->powerupCountdown = 0.0f;
        Test_Check(touch(det, player, &collected, id) == 0, "a timed effect is not touched");
        Test_Check(Pickup_DispatchHandler(player, &collected, id) == 1, "a timed effect is given");
        Fixture_Digest(det, player);
        player->shield = 0.0f;
    }
}

/** Collects spawned pickups, which go back to the pool, and placed ones, which the level remembers.
 */
static void check_collect_once(Det *det, u8 fill) {
    static union {
        SceneEffect effect;
        struct EffectSlot slot;
    } nodes[2];
    SharedPlayer *player = wounded();
    SceneEffect *spawned = &nodes[0].effect;
    SceneEffect *placed = &nodes[1].effect;
    s32 live = 1;

    memset(nodes, fill, sizeof nodes);
    spawned->flags = SPAWNED;
    spawned->state = 1;
    spawned->counter = &live;
    spawned->prev = nullptr;
    spawned->next = nullptr;
    g_world.system11778.head = spawned;
    g_world.system11778.tail = spawned;
    g_world.system11778.free = nullptr;

    Stub_SetItem(1);
    Pickup_TryCollectActor(player, spawned);
    Test_Check(spawned->flags == SPAWNED && live == 1, "an item with no row stays");
    Stub_SetItem(g_pickupHealthDefinitions[1].head.id);
    Pickup_TryCollectActor(player, spawned);
    Test_Check(spawned->state == 0 && live == 0, "a spawned pickup is used up");
    Test_Check(g_world.system11778.head == nullptr && g_world.system11778.free == spawned,
               "a used pickup goes back to the pool");
    const s32 healed = player->health;
    Pickup_TryCollectActor(player, spawned);
    Test_Check(player->health == healed, "a used pickup gives nothing");

    placed->flags = 0;
    placed->room = nullptr;
    Pickup_TryCollectActor(player, placed);
    Test_Check(((u32)placed->flags & (u32)COLLECTED) != 0u && Stub_Count(STUB_LEVEL_BIT) == 1 &&
                   Stub_Count(STUB_LINKS) == 1,
               "a placed pickup is marked in the level and fires its links");
    const s32 again = player->health;
    Pickup_TryCollectActor(player, placed);
    Test_Check(player->health == again && Stub_Count(STUB_LEVEL_BIT) == 1,
               "a placed pickup is collected once");
    Fixture_Digest(det, player);
}

/** Counts the frames until a dead player returns. */
static void check_respawn(Det *det) {
    static GameplayCamera camera;
    SharedPlayer *player = &g_fixPlayers[1];
    int frames = 0;

    memset(&camera, 0, sizeof camera);
    player->health = 0;
    player->lapTimer = 0;
    g_tickSeconds = 1.0 / 30.0;
    PlayerOverlay_Open(&camera, PLAYER_OVERLAY_KILLED, player);
    while (frames < 1000 && Stub_Count(STUB_PLACE_PLAYER) == 0) {
        PlayerOverlay_Update(&camera);
        frames++;
    }
    Test_Check(frames == RESPAWN_FRAMES, "a dead player returns on frame 76");
    Det_Int(det, frames);

    player->health = FIX_MAX_HEALTH;
    PlayerOverlay_Open(&camera, PLAYER_OVERLAY_KILLED, player);
    for (int frame = 0; frame < 10; frame++) {
        PlayerOverlay_Update(&camera);
    }
    Test_Check(Stub_Count(STUB_PLACE_PLAYER) == 1 && PlayerOverlay_Covers(&camera.overlay), "a living player is not placed");
    g_fixPads[1].pressedButtons = 0xFFFFFFFFu;
    PlayerOverlay_Update(&camera);
    Test_Check(Stub_Count(STUB_PLACE_PLAYER) == 2 && !PlayerOverlay_Covers(&camera.overlay),
               "a button returns a player at once");
    g_fixPads[1].pressedButtons = 0u;
    Det_Int(det, Stub_Count(STUB_PLACE_PLAYER));
}

/** A second of play in which timed damage and health pickups race, at the tick rate. */
static void check_heal_under_fire(Det *det, u32 hz) {
    SharedPlayer *player = wounded();
    memset(&player->damageTimers, 0, sizeof player->damageTimers);
    player->health = FIX_MAX_HEALTH;
    Playerai_StartDamageTimer(player, 40.0f, 1.0f, nullptr, 0);
    for (u32 tick = 0; tick < hz; tick++) {
        Playerai_UpdateDamageTimers(player, g_frameElapsedTime);
        if (tick == hz / 2u) {
            Test_Check(touch(det, player, nullptr, g_pickupHealthDefinitions[1].head.id) == 1,
                       "healing under fire");
        }
        Det_Int(det, player->health);
    }
}

static void check_new_round(Det *det) {
    SharedPlayer *player = wounded();
    g_gameSettings.local = 0;
    for (int i = 0; i < PICKUP_POWERUP_COUNT; i++) {
        Test_Check(touch(det, player, nullptr, g_pickupPowerupDefinitions[i].head.id) == (i < 2),
                   "the wheel holds two power weapons");
    }
    player->health = 0;
    player->locked = 1;
    Playerai_StartDamageTimer(player, 40.0f, 1.0f, nullptr, 0);
    Player_ResetRespawnedPlayer(player);
    for (int i = 1; i < 22; i++) {
        Test_Check(player->slots[i].category != 3 && player->slots[i].category != 7,
                   "a return drops power weapons");
    }
    Test_Check(player->health == 25600 && player->locked == 0, "a return restores the player");
    Test_Check(player->damageTimers[0].m_FramesRemaining == 0.0f, "a return ends timed damage");
    Fixture_Digest(det, player);

    g_gameSettings.local = 1;
    Player_ResetPlayerWeapons(player);
    Test_Check(player->ammo[0] == 50 && player->ammo[1] == 0 && player->ammo[2] == 0 &&
                   player->ammo[3] == 0,
               "a new round restores the starting ammunition");
    Fixture_Digest(det, player);
}

static uint64_t run(const DetConfig *config, uint8_t fill) {
    Det det = Det_Begin();
    Fixture_Begin(fill, config->hz);
    check_rows(&det);
    check_collect_once(&det, fill);
    check_respawn(&det);
    check_heal_under_fire(&det, config->hz);
    check_new_round(&det);
    Det_Int(&det, (int64_t)Stub_Digest());
    return det.hash;
}

/**
 * Runs the pickup checks over the tick rates.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Det_CheckRates(run);
    puts("pickup items determinism: ok");
    return 0;
}
