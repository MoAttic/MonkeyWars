/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickups under stress: the collect flag machine of a placed or spawned pickup, the lock-ons a
 * pickup drops with no, one and many players, the caps of health, ammunition and lives at the ends
 * of their ranges, and ids no table holds. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern void Pickup_TryCollectActor(void *actor, void *pickup);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern s32 Pickup_ToggleEffectAndFlash(SharedPlayer *actor);

enum { CROWD = 64, MAX_HEALTH = 100 * 256, CAPACITY = 200, UNKNOWN_ID = 1 };

static s32 s_type;
static int s_recycled, s_marked, s_linked, s_sounds;
static void *s_link_owner, *s_link_actor;
static CVector3 s_sound_at;

/** Stands in for the type of the touched pickup. */
int InstHdr_GetActorType(void *prop) {
    (void)prop;
    return s_type;
}
/** Stands in for the release of a spawned pickup. */
void RecycleGlobalEffectNode(void *node) {
    (void)node;
    ++s_recycled;
}
/** Stands in for the collected bit of a placed pickup. */
void Scene_SetLevelRecordStateBit(void *world, void *record, s32 index) {
    (void)world;
    (void)record;
    Test_Check(index == 1, "a placed pickup sets its collected bit");
    ++s_marked;
}
/** Stands in for the links a placed pickup fires. */
void Link_DispatchObjectLinks(void *owner, s32 flags, void *actor) {
    Test_Check(flags == 0x400, "a collected pickup fires its collect links");
    s_link_owner = owner;
    s_link_actor = actor;
    ++s_linked;
}
/** Stands in for a positioned sound. */
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)cue;
    (void)owner;
    s_sound_at = position;
    ++s_sounds;
    return 0;
}
/** Stands in for a flat sound. */
uint32_t G_SoundFlat(uint32_t cue) {
    (void)cue;
    return 0;
}

static union {
    ActorHealthDefinition health;
    struct Character record;
} character;

static SharedPlayer players[CROWD];
static Shared_PlayerSettingsRecord settings[CROWD];

static SharedPlayer *reset(void) {
    memset(players, 0, sizeof players);
    memset(settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = 2; /* a Trial of the cartridge takes all ammunition */
    memset(&g_gameSession, 0, sizeof g_gameSession);
    character.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        character.record.caps[i] = CAPACITY;
    for (int p = 0; p < CROWD; p++) {
        players[p].actor.definition = &character;
        players[p].record = &settings[p];
        players[p].health = MAX_HEALTH / 2;
        for (int i = 0; i < 22; i++)
            players[p].slots[i].category = -1;
    }
    s_recycled = s_marked = s_linked = s_sounds = 0;
    s_link_owner = s_link_actor = nullptr;
    return &players[0];
}

/** Every table row is found by its own id, and by no id outside 16 bits that shares its low bits.
 */
static void check_ids(void) {
    static const s32 strangers[] = {INT32_MIN, -1, 0, UNKNOWN_ID, 65535, INT32_MAX};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        const s32 id = strangers[i];
        Test_Check(!Pickup_FindPowerup(id) && !Pickup_FindWeapon(id) && !Pickup_FindHealth(id) &&
                       !Pickup_FindLife(id) && !Pickup_FindBundle(id) && !Pickup_FindTimed(id) &&
                       !Pickup_FindSpecial(id),
                   "no table holds a strange id");
        SharedPlayer *player = reset();
        Test_Check(Pickup_DispatchHandler(player, nullptr, id) == 0, "a strange id is not taken");
    }
    for (int i = 0; i < PICKUP_HEALTH_COUNT; i++) {
        const s32 id = g_pickupHealthDefinitions[i].head.id;
        Test_Check(Pickup_FindHealth(id) == &g_pickupHealthDefinitions[i], "a row is found by id");
        Test_Check(!Pickup_FindHealth(id + 65536) && !Pickup_FindHealth(-id),
                   "an id is compared whole");
    }
    for (int i = 0; i < PICKUP_BUNDLE_COUNT; i++)
        Test_Check(Pickup_FindBundle(g_pickupAmmoDefinitions[i].head.id) ==
                       &g_pickupAmmoDefinitions[i],
                   "every ammo pack id is unique");
}

static void check_collect_flags(void) {
    static int owner;
    struct EffectSlot pickup;
    SharedPlayer *player = reset();
    s_type = g_pickupHealthDefinitions[0].head.id;

    memset(&pickup, 0, sizeof pickup);
    pickup.room = &owner;
    Pickup_TryCollectActor(nullptr, nullptr);
    Pickup_TryCollectActor(player, nullptr);
    Pickup_TryCollectActor(nullptr, &pickup);
    Test_Check(pickup.flags == 0 && s_marked == 0, "a missing actor or pickup collects nothing");

    player->health = 0;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(pickup.flags == 0 && s_marked == 0 && s_linked == 0, "a dead player leaves it");

    player->health = 256;
    s_type = UNKNOWN_ID;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(pickup.flags == 0 && s_marked == 0, "an unknown pickup stays");

    s_type = g_pickupHealthDefinitions[0].head.id;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(pickup.flags == 1 && s_marked == 1 && s_linked == 1 && s_recycled == 0,
               "a placed pickup is collected");
    Test_Check(s_link_owner == &owner && s_link_actor == player, "its links name owner and taker");
    const s32 health = player->health;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(player->health == health && s_marked == 1, "a collected pickup is gone");

    memset(&pickup, 0, sizeof pickup);
    pickup.flags = 8;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(player->health == health && s_recycled == 0, "a spawned pickup waits for its state");
    pickup.state = 1;
    Pickup_TryCollectActor(player, &pickup);
    Test_Check(pickup.flags == 9 && s_recycled == 1 && s_marked == 1 && s_linked == 1,
               "a spawned pickup is recycled and fires nothing");
}

/** An ammo pack drops the lock-ons on itself from every listed player; a health pickup touches
 * none. */
static void check_lock_ons(void) {
    static const int crowds[] = {0, 1, CROWD};
    static struct LevelActor mine, theirs;
    void *const target = &mine;
    for (size_t c = 0; c < sizeof crowds / sizeof crowds[0]; c++) {
        SharedPlayer *taker = reset();
        SharedPlayer *listed = nullptr;
        for (int i = 0; i < crowds[c]; i++) {
            players[i].projectiles[0] = (i % 2) ? (void *)&theirs : target;
            players[i].projectiles[1] = (i % 2) ? target : (void *)&theirs;
            players[i].next = listed;
            listed = &players[i];
        }
        g_gameSession.menu[0].m_ActiveList.head = (void *)listed;

        Test_Check(Pickup_DispatchHandler(taker, target, g_pickupHealthDefinitions[0].head.id) == 1,
                   "health is taken");
        Test_Check(crowds[c] == 0 || players[0].projectiles[0] == target, "health keeps lock-ons");

        Test_Check(Pickup_DispatchHandler(taker, target, g_pickupAmmoDefinitions[0].head.id) == 1,
                   "a pack is taken");
        for (int i = 0; i < crowds[c]; i++) {
            Test_Check((void *)players[i].projectiles[(i % 2)] == nullptr,
                       "the lock-on is dropped");
            Test_Check((void *)players[i].projectiles[1 - (i % 2)] == &theirs,
                       "another lock-on stays");
        }
    }
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
}

static void check_health_range(void) {
    static const s32 starts[] = {1, MAX_HEALTH - 1, MAX_HEALTH, MAX_HEALTH + 1, INT32_MAX};
    static const s32 amounts[] = {0, 1, 100, 1048576, INT32_MAX};
    for (size_t s = 0; s < sizeof starts / sizeof starts[0]; s++) {
        for (size_t a = 0; a < sizeof amounts / sizeof amounts[0]; a++) {
            SharedPlayer *player = reset();
            const PickupHealthRow row = {{nullptr, 0}, amounts[a], 100, Pickup_ApplyHealth};
            player->health = starts[s];
            Test_Check(Pickup_ApplyHealth(player, &row) == 1, "a living player takes health");
            const int64_t sum = (int64_t)starts[s] + ((int64_t)amounts[a] * 256);
            const s32 want = sum < MAX_HEALTH ? (s32)sum : MAX_HEALTH;
            Test_Check(player->health == want && player->actor.behavior.health == want,
                       "health ends at the sum or the maximum, in both records");
        }
    }
    static const s32 dead[] = {0, -1, INT32_MIN};
    for (size_t i = 0; i < sizeof dead / sizeof dead[0]; i++) {
        SharedPlayer *player = reset();
        player->health = dead[i];
        Test_Check(Pickup_ApplyHealth(player, &g_pickupHealthDefinitions[0]) == 0 &&
                       player->health == dead[i],
                   "no health for the dead");
    }
}

static void check_ammo_range(void) {
    static const s16 counts[] = {INT16_MIN, -1, 0, CAPACITY - 1, CAPACITY, CAPACITY + 1, INT16_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        for (int w = 0; w < PICKUP_WEAPON_COUNT; w++) {
            const PickupWeaponRow *row = &g_pickupWeaponDefinitions[w];
            SharedPlayer *player = reset();
            player->ammo[row->ammoSlot] = counts[i];
            player->weaponWheel.m_DisplaySlot = 0;
            Test_Check(Pickup_ApplyAmmo(player, row) == 1, "a round pickup is taken");
            const s32 sum = counts[i] + row->ammoCount;
            const s32 want = counts[i] >= CAPACITY ? counts[i] : sum > CAPACITY ? CAPACITY : sum;
            Test_Check(player->ammo[row->ammoSlot] == want,
                       "rounds stop at the capacity and a fuller count is left alone");
            Test_Check((player->weaponWheel.m_DisplaySlot != 0) == (counts[i] == 0),
                       "only the first rounds pick a weapon");
        }
    }
    SharedPlayer *player = reset();
    PickupWeaponRow none = g_pickupWeaponDefinitions[0];
    none.ammoSlot = -1;
    Test_Check(Pickup_ApplyAmmo(player, &none) == 1, "a row of no class is taken");
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        Test_Check(player->ammo[i] == 0, "and adds nothing");

    PickupBundleRow bundle = g_pickupAmmoDefinitions[0];
    bundle.ammo[0] = 1000;
    bundle.ammo[1] = 0;
    bundle.ammo[2] = 1;
    Test_Check(Pickup_ApplyAmmoBundle(player, &bundle) == 1, "a pack is taken");
    Test_Check(player->ammo[0] == CAPACITY && player->ammo[1] == 0 && player->ammo[2] == 1,
               "a pack fills each class up to its capacity");
}

/** Lives and points over a long run of pickups never pass nine lives or a hundred points. */
static void check_life_run(void) {
    SharedPlayer *player = reset();
    for (int i = 0; i < 2000; i++) {
        const PickupLifeRow *row = &g_pickupLifeDefinitions[i % PICKUP_LIFE_COUNT];
        Test_Check(Pickup_ApplyLifePoints(player, row) == 1, "life force is taken");
        Test_Check(player->fraction >= 0 && player->fraction < 100 && player->runType <= 9,
                   "points and lives stay in range");
    }
    Test_Check(player->runType == 9, "a long run reaches nine lives");
}

static void check_feedback_and_toggle(void) {
    static const float places[] = {0.0f,      -0.0f,   1e-45f,   20000.0f,
                                   -10984.0f, 3.4e38f, INFINITY, NAN};
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        SharedPlayer *player = reset();
        const PickupHeader head = {nullptr, 3014};
        player->actor.position0.x = places[i];
        Pickup_ShowFeedback(player, &head);
        Test_Check(s_sounds == 1 &&
                       (isnan(places[i]) ? isnan(s_sound_at.x) : s_sound_at.x == places[i]),
                   "the cue plays where the player is");
    }
    SharedPlayer *player = reset();
    const PickupHeader quiet = {nullptr, 5001};
    Pickup_ShowFeedback(player, &quiet);
    Test_Check(s_sounds == 0, "an item with no look is quiet");

    Test_Check(Pickup_ToggleEffectAndFlash(nullptr) == 0, "no player toggles nothing");
    player->score = 0;
    Test_Check(Pickup_ToggleEffectAndFlash(player) == 1 && player->score == 1, "the toggle is set");
    Test_Check(Pickup_ToggleEffectAndFlash(player) == 1 && player->score == 0, "and cleared");
}

static void check_power_weapon_keys(void) {
    SharedPlayer *player = reset();
    const PickupPowerupRow *row = &g_pickupPowerupDefinitions[0];
    player->slots[0].category = 3;
    Test_Check(Pickup_HandlePowerWeaponPickup(player, row) == 1 &&
                   player->slots[row->slot].category == 7 && player->weaponWheel.m_DisplaySlot == 7,
               "with key 3 held a power weapon takes key 7");

    player = reset();
    player->slots[0].category = 3;
    player->slots[21].category = 7;
    Test_Check(Pickup_HandlePowerWeaponPickup(player, row) == 0 &&
                   player->slots[row->slot].category == -1 && player->ammo[row->ammoSlot] == 0,
               "with both keys held it is refused without ammunition");

    player = reset();
    player->record = nullptr;
    Test_Check(Pickup_HandlePowerWeaponPickup(player, row) == 0, "no record refuses");
}

/**
 * Runs the pickup stress checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    check_ids();
    check_collect_flags();
    check_lock_ons();
    check_health_range();
    check_ammo_range();
    check_life_run();
    check_feedback_and_toggle();
    check_power_weapon_keys();
    puts("pickup stress: ok");
    return 0;
}
