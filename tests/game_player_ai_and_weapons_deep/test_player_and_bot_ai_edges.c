/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The player and bot helpers of the game library at their edges: health and ammunition bounds,
 * damage with zero, huge and NaN inputs, player lookups past the pool, the delayed damage timer at
 * awkward frame rates, the direction sectors a bot steers by and the weapon it chooses from an
 * empty or full wheel. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern s32 Player_GetMaxHealth(void *player);
extern int Player_GetAmmoCapacity(SharedPlayer *player, int slot);
extern void *Playerai_GetPlayerByIndex(void *world, u32 index);
extern void *Playerai_FindNearestPlayer(void *world, CVector3 point);
extern void *Playerai_FindNearestLivePlayer(CPlayerPool *pool, CVector3 point, void *excluded);
extern int Playerai_IsHealthBelowThreshold(SharedPlayer *player, s32 unused);
extern void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags,
                                     s32 kind);
extern void Player_DrainReserveAndDamage(void *actor, f32 amount, void *source);
extern void Player_AddSlowMotion(void *actor, f32 amount);
extern void Playerai_UpdateDelayedDamage(SharedPlayer *player, f32 frameStep);
extern s32 Wheel_GetDirectionSector(f32 angle);
extern int Wheel_NextDirectionSector(int sector);
extern int Wheel_PreviousDirectionSector(int sector);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);

enum {
    PLAYERS = 3,
    MAX_HEALTH = 100 * 256,
    CAPACITY = 200,
    AMMO_SLOTS = 7,
    WHEEL = 8,
    FIRST_WEAPON_ID = 1219
};

static const unsigned rates[] = {1, 37, 984};

static int s_packets, s_deaths;
static s32 s_draw;

/** Counts the damage packets the timers send. */
void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *state,
                                struct CDamageInfo_t *packet) {
    (void)actor;
    (void)state;
    (void)packet;
    s_packets++;
}

/** Counts the deaths the damage handler reports. */
void Playerai_HandlePlayerDeath(struct SharedPlayer *player, void *attacker, s32 damageFlags,
                                s32 state) {
    (void)player;
    (void)attacker;
    (void)damageFlags;
    (void)state;
    s_deaths++;
}

/** Stands in for the rumble of a hit. */
void CScene_StartEventClips(void *world, void *pool, s32 clip, CVector3 offset, f32 scale,
                            f32 strength) {
    (void)world;
    (void)pool;
    (void)clip;
    (void)offset;
    (void)scale;
    (void)strength;
}

/** Stands in for the shared random draw: an even value plays no hurt cue. */
int Graphu64_NextRandom(void) {
    return s_draw;
}

static union {
    ActorHealthDefinition health;
    struct Character record;
    struct Model model;
} definition;

static SharedPlayer players[PLAYERS];
static Shared_PlayerSettingsRecord settings[PLAYERS];
static ControllerProfile controllers[PLAYERS];

static SharedPlayer *reset(void) {
    memset(players, 0, sizeof players);
    memset(settings, 0, sizeof settings);
    memset(controllers, 0, sizeof controllers);
    memset(&definition, 0, sizeof definition);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    definition.health.health = 100;
    for (int p = 0; p < PLAYERS; p++) {
        players[p].actor.definition = &definition;
        players[p].record = &settings[p];
        players[p].controller = (void *)&controllers[p];
        players[p].health = MAX_HEALTH / 2;
        players[p].actionState = 2;
        players[p].next = p + 1 < PLAYERS ? &players[p + 1] : nullptr;
    }
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].m_ActiveList.head = &players[0];
    g_gameSession.menu[0].m_ActiveList.count = PLAYERS;
    g_frameElapsedTime = 0.0f;
    s_packets = 0;
    s_deaths = 0;
    s_draw = 0;
    return &players[0];
}

static void check_health_and_ammo_bounds(void) {
    SharedPlayer *player = reset();
    Test_Check(Player_GetMaxHealth(player) == MAX_HEALTH,
               "the maximum health comes from the definition");
    definition.health.health = 0;
    Test_Check(Player_GetMaxHealth(player) == 0, "a definition without health gives none");

    player = reset();
    player->health = 25599;
    Test_Check(Playerai_IsHealthBelowThreshold(player, 0), "one below the threshold is below");
    player->health = 25600;
    Test_Check(!Playerai_IsHealthBelowThreshold(player, 0), "the threshold itself is not below");
    player->health = INT_MIN;
    Test_Check(Playerai_IsHealthBelowThreshold(player, 0), "the smallest health is below");
    player->health = INT_MAX;
    Test_Check(!Playerai_IsHealthBelowThreshold(player, 0), "the largest health is not below");

    player = reset();
    for (int slot = 0; slot < AMMO_CLASS_COUNT; slot++)
        definition.record.caps[slot] = CAPACITY;
    Test_Check(Player_GetAmmoCapacity(player, -1) == 0, "no ammunition slot holds nothing");
    Test_Check(Player_GetAmmoCapacity(player, 0) == CAPACITY,
               "the first slot takes the definition cap");
    Test_Check(Player_GetAmmoCapacity(player, AMMO_CLASS_COUNT - 1) == CAPACITY,
               "the last slot takes its cap");
}

static void check_lookups(void) {
    reset();
    CPlayerPool *pool = &g_gameSession.menu[0];
    Test_Check(Playerai_GetPlayerByIndex(pool, 0) == &players[0], "index zero is the head");
    Test_Check(Playerai_GetPlayerByIndex(pool, PLAYERS - 1) == &players[PLAYERS - 1],
               "the last index is the tail");
    Test_Check(Playerai_GetPlayerByIndex(pool, PLAYERS) == nullptr, "one past the pool is nobody");
    Test_Check(Playerai_GetPlayerByIndex(pool, UINT32_MAX) == nullptr,
               "a negative index is nobody");

    for (int p = 0; p < PLAYERS; p++)
        players[p].actor.position0.x = (f32)(p + 1);
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    const CVector3 broken = {NAN, 0.0f, 0.0f};
    const CVector3 endless = {INFINITY, 0.0f, 0.0f};
    Test_Check(Playerai_FindNearestPlayer(pool, origin) == &players[0],
               "the closest player is found");
    Test_Check(Playerai_FindNearestPlayer(pool, broken) == nullptr, "a NaN point is near nobody");
    Test_Check(Playerai_FindNearestPlayer(pool, endless) == nullptr,
               "an infinite point is near nobody");
    Test_Check(Playerai_FindNearestLivePlayer(pool, origin, &players[0]) == &players[1],
               "the excluded one is skipped");
    players[1].health = 0;
    Test_Check(Playerai_FindNearestLivePlayer(pool, origin, &players[0]) == &players[2],
               "the dead are skipped");
    Test_Check(Playerai_FindNearestLivePlayer(pool, broken, nullptr) == nullptr,
               "a NaN point finds no live player");
    pool->m_ActiveList.head = nullptr;
    pool->m_ActiveList.count = 0;
    Test_Check(Playerai_FindNearestPlayer(pool, origin) == nullptr,
               "an empty pool has no nearest player");
    Test_Check(Playerai_GetPlayerByIndex(pool, 0) == nullptr, "an empty pool has no first player");
}

static s32 health_after(s32 amount, void (*arrange)(SharedPlayer *)) {
    SharedPlayer *player = reset();
    if (arrange)
        arrange(player);
    Player_ApplyPlayerDamage(player, &players[1], amount, 0, -1);
    return player->health;
}

static void armoured(SharedPlayer *player) {
    player->mount = (void *)&players[2];
}
static void shielded(SharedPlayer *player) {
    player->shield = 1.0f;
}
static void broken_shield(SharedPlayer *player) {
    player->shield = NAN;
}
static void not_yet_in_play(SharedPlayer *player) {
    player->actionState = 1;
}

static void check_damage(void) {
    const s32 half = MAX_HEALTH / 2;

    Test_Check(health_after(0, nullptr) == half && s_deaths == 0, "no damage changes nothing");
    Test_Check(health_after(256, nullptr) == half - 256, "damage is taken from health");
    Test_Check(health_after(half - 1, nullptr) == 1 && s_deaths == 0, "one health is still alive");
    Test_Check(health_after(half, nullptr) == 0 && s_deaths == 1, "exactly the health kills once");
    Test_Check(health_after(INT_MAX, nullptr) == 0 && s_deaths == 1, "huge damage stops at zero");
    Test_Check(players[0].actor.behavior.health == 0 && players[0].weapon.behavior.health == 0,
               "the behavior records follow the health");
    Player_ApplyPlayerDamage(&players[0], &players[1], 256, 0, -1);
    Test_Check(players[0].health == 0 && s_deaths == 1, "the dead do not die twice");
    Test_Check(health_after(500, armoured) == half - 100, "a mount takes four fifths");
    Test_Check(health_after(4, armoured) == half, "armour rounds a tiny hit down to nothing");
    Test_Check(health_after(INT_MAX, shielded) == half && s_deaths == 0, "a shield stops any hit");
    Test_Check(health_after(256, broken_shield) == half - 256, "a NaN shield protects nobody");
    Test_Check(health_after(256, not_yet_in_play) == half, "a player not yet in play is not hurt");
}

static void check_reserve_and_impulse(void) {
    SharedPlayer *player = reset();
    player->reserve = 1.0f;
    Player_DrainReserveAndDamage(player, 0.0f, &players[1]);
    Test_Check(player->reserve == 1.0f && s_packets == 0, "draining nothing keeps the reserve");
    Player_DrainReserveAndDamage(player, 1e30f, &players[1]);
    Test_Check(player->reserve == g_playerReserveBounds_de[1] && s_packets == 1,
               "a huge drain stops at the floor and hurts once");

    player = reset();
    Player_AddSlowMotion(player, 0.0f);
    Test_Check(player->timeScaleCountdown == 0.0f && (player->fxFlags & 0x2000U),
               "an empty impulse still marks");
    Player_AddSlowMotion(player, 2.0f);
    Player_AddSlowMotion(player, -2.0f);
    Test_Check(player->timeScaleCountdown == 0.0f, "opposite impulses cancel");
}

/* The frames a delayed hit of one second takes at a rate, or -1 when it has not fired after twice
 * that. */
static int frames_until_delayed_hit(f32 delay, unsigned hz) {
    SharedPlayer *player = reset();
    player->pendingTime = delay;
    g_frameElapsedTime = (f32)GAME_TIME_UNITS_PER_SECOND / (f32)hz;
    for (int frame = 1; frame <= (int)hz * 2 + 2; frame++) {
        Playerai_UpdateDelayedDamage(player, g_frameElapsedTime);
        if (s_packets != 0) {
            Playerai_UpdateDelayedDamage(player, g_frameElapsedTime);
            Test_Check(s_packets == 1, "a delayed hit fires only once");
            return frame;
        }
    }
    return -1;
}

static void check_delayed_damage(void) {
    for (size_t i = 0; i < sizeof rates / sizeof *rates; i++) {
        const int frames = frames_until_delayed_hit((f32)GAME_TIME_UNITS_PER_SECOND, rates[i]);
        Test_Check(abs(frames - (int)rates[i]) <= 1,
                   "one second of delay lasts one second of frames at every rate");
        Test_Check(frames_until_delayed_hit(1e-6f, rates[i]) == 1,
                   "a tiny delay fires on the first frame");
        Test_Check(frames_until_delayed_hit(0.0f, rates[i]) == -1, "no delay never fires");
        Test_Check(frames_until_delayed_hit(-1.0f, rates[i]) == -1, "a negative delay never fires");
        Test_Check(frames_until_delayed_hit(NAN, rates[i]) == -1, "a NaN delay never fires");
        Test_Check(frames_until_delayed_hit(INFINITY, rates[i]) == -1,
                   "an endless delay never fires");
    }
}

static void check_direction_sectors(void) {
    const f32 quarter = 1.57079633f;

    Test_Check(Wheel_GetDirectionSector(0.0f) == 0, "ahead is sector zero");
    Test_Check(Wheel_GetDirectionSector(quarter) == 2, "a quarter turn is two sectors on");
    Test_Check(Wheel_GetDirectionSector(-quarter) == 6, "a quarter turn back wraps to sector six");
    Test_Check(Wheel_GetDirectionSector(400.0f * quarter) == 0, "a hundred turns are no turn");
    for (int step = -1000; step <= 1000; step++) {
        const s32 sector = Wheel_GetDirectionSector((f32)step * 0.05f);
        Test_Check(sector >= 0 && sector < WHEEL, "every finite angle has a sector on the wheel");
    }
    for (int sector = 0; sector < WHEEL; sector++) {
        Test_Check(Wheel_PreviousDirectionSector(Wheel_NextDirectionSector(sector)) == sector,
                   "the wheel turns back");
    }
    Test_Check(Wheel_NextDirectionSector(WHEEL - 1) == 0, "past the last sector is the first");
    Test_Check(Wheel_PreviousDirectionSector(0) == WHEEL - 1,
               "before the first sector is the last");
}

/* A computer player's choice: the definition ids on its wheel, what the group allows, the rounds in
 * every slot, the random draw and the weapon in hand. */
typedef struct {
    const s32 *ids;
    s32 allowed;
    s16 rounds;
    s32 draw;
    s16 held;
} Choice;

static s32 s_switch_delay;

/* The weapon asked for, or -1 for none. The switch timer it leaves is in s_switch_delay. */
static s32 chosen_weapon(Choice choice) {
    static AiController brain;
    s32 group[WHEEL];
    SharedPlayer *player = reset();
    memset(&brain, 0, sizeof brain);
    brain.player = (void *)player;
    brain.actionDelay = 7;
    player->computerControlled = 1;
    player->selectedWeapon = choice.held;
    player->requestedWeapon = -1;
    settings[0].team = 2;
    s16 *ammo = player->ammo;
    for (int slot = 0; slot < AMMO_SLOTS; slot++)
        ammo[slot] = choice.rounds;
    for (int i = 0; i < WHEEL; i++) {
        definition.model.slots[i] = choice.ids[i];
        group[i] = choice.allowed;
    }
    s_draw = choice.draw;
    Nav_SelectAvailableWeapon(&brain, group);
    s_switch_delay = brain.actionDelay;
    return player->requestedWeapon;
}

static void check_bot_weapon_choice(void) {
    static const s32 empty[WHEEL] = {0};
    static const s32 below[WHEEL] = {-1, INT32_MIN / 2, 1, FIRST_WEAPON_ID - 1, 0, 0, 0, 0};
    static const s16 carried[WHEEL] = {2, 3, 4, 5, 7, 8, 9, 10};
    s32 full[WHEEL];

    for (int i = 0; i < WHEEL; i++)
        full[i] = FIRST_WEAPON_ID + carried[i];
    Test_Check(chosen_weapon((Choice){.ids = empty, .allowed = 1, .rounds = 100}) == -1 &&
                   s_switch_delay == 7,
               "an empty wheel chooses nothing");
    Test_Check(chosen_weapon((Choice){.ids = below, .allowed = 1, .rounds = 100}) == -1,
               "ids below the weapons are not weapons");
    Test_Check(chosen_weapon((Choice){.ids = full, .rounds = 100}) == -1,
               "a group that allows nothing chooses nothing");
    Test_Check(chosen_weapon((Choice){.ids = full, .allowed = 1}) == -1,
               "dry weapons are not chosen");
    Test_Check(chosen_weapon((Choice){.ids = full, .allowed = 1, .rounds = SHRT_MIN}) == -1,
               "negative ammunition arms nothing");
    for (int draw = 0; draw < 2 * WHEEL; draw++) {
        const Choice armed = {.ids = full, .allowed = 1, .rounds = SHRT_MAX, .draw = draw};
        Test_Check(chosen_weapon(armed) == carried[draw % WHEEL] && s_switch_delay == 0,
                   "a full wheel is chosen from by the draw and the switch timer clears");
    }
    const Choice huge = {.ids = full, .allowed = 1, .rounds = 100, .draw = INT_MAX - 1};
    Test_Check(chosen_weapon(huge) == carried[(INT_MAX - 1) % WHEEL],
               "a huge draw stays on the wheel");
    const Choice holding = {
        .ids = full, .allowed = 1, .rounds = 100, .draw = 21, .held = carried[0]};
    Test_Check(chosen_weapon(holding) == -1, "a held weapon is kept on a high roll");
}

int main(void) {
    check_health_and_ammo_bounds();
    check_lookups();
    check_damage();
    check_reserve_and_impulse();
    check_delayed_damage();
    check_direction_sectors();
    check_bot_weapon_choice();
    puts("player_and_bot_ai_edges: ok");
    return 0;
}
