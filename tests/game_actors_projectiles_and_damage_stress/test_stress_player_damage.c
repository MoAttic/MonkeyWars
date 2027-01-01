/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player damage under hostile amounts and states, and the impact slot of every actor type. The real
 * units run and the engine calls they make are recorded here. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags,
                                     s32 kind);
extern s32 Barrel_GetImpactSlot(void *actor);

Shared_World g_world;
GameSession g_gameSession;
struct Shared_Game g_gameSettings;
const struct NetSeam *g_netSeam;

static SharedPlayer victim;
static Shared_PlayerSettingsRecord record;
static ControllerProfile controller;
static int camera_view;

static int cinema, round_end, random_value, sound_playing, actor_type, max_health;
static int deaths, state_changes, last_state, weapon_drops, sounds, messages, rumbles, flashes,
    counter_events;
static int flash_intensity, flash_delay, counter_value;
static float rumble_strength;

s32 Cinema_IsSequenceActive(void) {
    return cinema;
}
s32 Playerai_IsRoundEndState(void *player) {
    (void)player;
    return round_end;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return max_health;
}
void Player_PlacePlayerAtSpawnPoint(void *player, int item, int first, int second) {
    (void)player;
    (void)item;
    (void)first;
    (void)second;
    ++weapon_drops;
}
/* The damage inputs here never hold the Teleportation power, so its cue is only linked, not heard. */
void *g_pickupTeleportedText;
f32 Gobjinst_GetActorHeight(void *actor) {
    (void)actor;
    return 0.0f;
}
void Particle_SpawnDepartureFlash(CVector3 at, f32 size) {
    (void)at;
    (void)size;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 next) {
    (void)player;
    (void)body;
    ++state_changes;
    last_state = next;
    return 1;
}
int Graphu64_NextRandom(void) {
    return random_value;
}
s32 Playerai_SelectCharacterSound(SharedPlayer *player, s32 sound) {
    (void)player;
    return sound;
}
int G_SoundPlaying(int sound) {
    (void)sound;
    return sound_playing;
}
void G_SoundAt(s16 sound, CVector3 position, s32 channel) {
    (void)sound;
    (void)position;
    (void)channel;
    ++sounds;
}
void Playerai_HandlePlayerDeath(SharedPlayer *player, void *attacker, s32 flags, s32 kind) {
    (void)player;
    (void)attacker;
    (void)flags;
    (void)kind;
    ++deaths;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner;
    (void)view;
    (void)text;
    ++messages;
    return 0;
}
void CScene_StartEventClips(void *world, void *pool, s32 event, CVector3 position, f32 height,
                            f32 strength) {
    (void)world;
    (void)pool;
    (void)event;
    (void)position;
    (void)height;
    rumble_strength = strength;
    ++rumbles;
}
void Gsky_SetDamageEffect(void *view, signed char intensity, signed char delay) {
    (void)view;
    flash_intensity = (unsigned char)intensity;
    flash_delay = (unsigned char)delay;
    ++flashes;
}
void Playerai_AddCappedEventCounter(void *player, int value) {
    (void)player;
    counter_value = value;
    ++counter_events;
}
s32 InstHdr_GetActorType(void *actor) {
    (void)actor;
    return actor_type;
}

static void reset(s32 health) {
    memset(&victim, 0, sizeof victim);
    memset(&record, 0, sizeof record);
    memset(&controller, 0, sizeof controller);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    victim.actor.kind = 1;
    victim.actor.flags = 0x300000;
    victim.record = (void *)&record;
    victim.controller = &controller;
    victim.actionState = 2;
    victim.health = victim.actor.behavior.health = health;
    max_health = 25600;
    cinema = round_end = random_value = sound_playing = actor_type = 0;
    deaths = state_changes = last_state = weapon_drops = sounds = messages = 0;
    rumbles = flashes = counter_events = flash_intensity = flash_delay = counter_value = 0;
    rumble_strength = 0.0f;
}

static void hit(s32 amount, s32 kind) {
    Player_ApplyPlayerDamage(&victim, 0, amount, 0, kind);
}

static void test_gates(void) {
    reset(1000);
    cinema = 1;
    hit(INT_MAX, 32);
    cinema = 0;
    round_end = 1;
    hit(INT_MAX, 32);
    round_end = 0;
    g_world.frozen = INT_MIN;
    hit(INT_MAX, 32);
    g_world.frozen = 0;
    g_gameSettings.flags = 1;
    hit(100, 31);
    Test_Check(victim.health == 1000,
               "a scene, a round end, a frozen world and a pause each refuse damage");
    hit(100, 32);
    Test_Check(victim.health == 900, "kind 32 passes the pause");

    const s16 states[] = {SHRT_MIN, -1, 0, 1};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; ++i) {
        reset(1000);
        victim.actionState = states[i];
        hit(INT_MAX, 32);
        Test_Check(victim.health == 1000 && deaths == 0, "a player not yet in play takes nothing");
    }
}

static void test_protection(void) {
    const float protected_by[] = {INFINITY, 1.0f, 1e-45f};
    for (int i = 0; i < 3; ++i) {
        reset(1000);
        victim.shield = protected_by[i];
        hit(500, 0);
        Test_Check(victim.health == 1000, "any time above zero protects");
        hit(500, 32);
        Test_Check(victim.health == 500, "kind 32 passes protection");
    }
    const float open[] = {NAN, -INFINITY, -1.0f, -0.0f};
    for (int i = 0; i < 4; ++i) {
        reset(1000);
        victim.shield = open[i];
        hit(500, 0);
        Test_Check(victim.health == 500, "a time that is not above zero does not protect");
    }
}

static void test_amounts(void) {
    reset(1000);
    hit(0, 0);
    Test_Check(victim.health == 1000 && deaths == 0, "no damage");
    hit(1, 0);
    Test_Check(victim.health == 999 && victim.actor.behavior.health == 999 &&
                   victim.weapon.behavior.health == 999,
               "body and weapon carry the same health");

    reset(1000);
    hit(INT_MAX, 0);
    Test_Check(victim.health == 0 && deaths == 1, "the largest hit stops at zero and kills once");
    hit(INT_MAX, 0);
    Test_Check(victim.health == 0 && deaths == 1, "a dead player does not die again");

    reset(INT_MAX);
    hit(INT_MAX, 0);
    Test_Check(victim.health == 0 && deaths == 1, "the largest hit on the largest health");

    reset(256);
    hit(7935, 0);
    Test_Check(victim.roundResetWordB == 0, "one short of overkill");
    reset(256);
    hit(7936, 0);
    Test_Check(victim.roundResetWordB == 1, "overkill");

    reset(1000);
    victim.mount = &victim.actor;
    hit(9, 0);
    Test_Check(victim.health == 999, "a mount takes four fifths, rounded toward zero");
    reset(INT_MAX);
    victim.mount = &victim.actor;
    hit(INT_MAX, 0);
    Test_Check(victim.health == INT_MAX - INT_MAX / 5, "a fifth of the largest hit");
}

static void test_feedback(void) {
    reset(25600);
    victim.view = (void *)&camera_view;
    hit(256, 0);
    Test_Check(rumbles == 1 && rumble_strength > 0.06f && rumble_strength < 0.07f,
               "one point rumbles lightly");
    Test_Check(flashes == 1 && flash_intensity == 128 && flash_delay == 30,
               "a light hit flashes at the floor");
    Test_Check(counter_events == 1 && counter_value == 100, "the hit counter is capped");

    reset(25600);
    victim.view = (void *)&camera_view;
    hit(20 * 256, 0);
    Test_Check(rumble_strength == 1.0f && flash_intensity == 255,
               "a heavy hit saturates rumble and flash");

    reset(25600);
    victim.view = (void *)&camera_view;
    hit(255, 0);
    Test_Check(rumbles == 0 && flashes == 1, "less than one point does not rumble");

    reset(4000);
    victim.view = (void *)&camera_view;
    hit(160, 0);
    Test_Check(messages == 1, "crossing low health is announced");
    hit(160, 0);
    Test_Check(messages == 1, "and only on the crossing");

    reset(1000);
    random_value = 1;
    hit(1, 0);
    Test_Check(sounds == 1, "an odd roll plays the hurt sound");
    sound_playing = 1;
    hit(1, 0);
    Test_Check(sounds == 1, "a sound still playing is not restarted");
}

static void test_weapon_drop(void) {
    reset(25600);
    victim.fxFlags = 0x100;
    hit(12800, 0);
    Test_Check(weapon_drops == 0, "landing on half is not below half");
    hit(1, 0);
    Test_Check(weapon_drops == 0, "starting on half does not cross it");

    reset(12801);
    victim.fxFlags = 0x100;
    hit(2, 0);
    Test_Check(weapon_drops == 1, "crossing half drops once");

    reset(25600);
    victim.fxFlags = 0x100;
    hit(INT_MAX, 0);
    Test_Check(weapon_drops == 0, "a killing hit drops nothing here");

    reset(25600);
    victim.fxFlags = 0x100;
    max_health = 0;
    hit(1000, 0);
    Test_Check(weapon_drops == 0, "no maximum health, no threshold");
}

static void test_bastille_shield(void) {
    const s32 timers[] = {75, 60, 60, 7};
    for (int team = 0; team < 4; ++team) {
        reset(1000);
        g_gameSettings.counters.enabled = 1;
        g_gameSettings.counters.m_nBastilleShield = 5;
        g_gameSettings.counters.m_nBastilleTimer = 7;
        record.character = 11;
        record.team = (u8)team;
        hit(256, 0);
        Test_Check(victim.health == 1000 && g_gameSettings.counters.m_nBastilleShield == 4,
                   "the shield takes the hit");
        hit(INT_MAX, 0);
        Test_Check(victim.health == 1000 && g_gameSettings.counters.m_nBastilleShield == 0,
                   "it ends at zero");
        Test_Check(g_gameSettings.counters.m_nBastilleTimer == timers[team],
                   "each team has its own recharge time");
        Test_Check(state_changes == 1 && last_state == 45, "the broken shield changes state once");
        hit(100, 0);
        Test_Check(victim.health == 900, "without a shield the damage lands");
    }
}

static void test_impact_slots(void) {
    static const struct {
        s32 type;
        s32 slot;
    } rows[] = {{1, 0},   {2, 0},   {3, 1},    {4, 1},    {5, 2},       {6, 2},      {7, 3},
                {8, 3},   {9, 4},   {10, 4},   {11, 5},   {12, 5},      {13, 6},     {14, 6},
                {15, 7},  {16, 7},  {17, 8},   {18, 8},   {19, 9},      {20, 9},     {100, 4},
                {102, 4}, {103, 9}, {1120, 4}, {1123, 4}, {1126, 4},    {0, 3},      {21, 3},
                {99, 3},  {101, 3}, {1124, 3}, {-1, 3},   {INT_MIN, 3}, {INT_MAX, 3}};
    reset(100);
    victim.actor.kind = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        actor_type = rows[i].type;
        Test_Check(Barrel_GetImpactSlot(&victim) == rows[i].slot, "the slot of an actor type");
    }

    reset(100);
    actor_type = 100;
    Test_Check(Barrel_GetImpactSlot(&victim) == 4, "a plain player is flesh");
    victim.fxFlags = 0x400;
    Test_Check(Barrel_GetImpactSlot(&victim) == 9, "an armoured player");
    victim.fxFlags = 0;
    g_gameSettings.counters.enabled = 1;
    g_gameSettings.counters.m_nBastilleShield = INT_MIN;
    record.character = 11;
    Test_Check(Barrel_GetImpactSlot(&victim) == 4, "a spent shield is flesh");
    g_gameSettings.counters.m_nBastilleShield = INT_MAX;
    Test_Check(Barrel_GetImpactSlot(&victim) == 9, "a charged shield");
    victim.actor.flags = 0;
    Test_Check(Barrel_GetImpactSlot(&victim) == 4, "only a player actor is shielded");
}

int main(void) {
    test_gates();
    test_protection();
    test_amounts();
    test_feedback();
    test_weapon_drop();
    test_bastille_shield();
    test_impact_slots();
    puts("stress_player_damage: ok");
    return 0;
}
