/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Damage that keeps coming (contaminated ground, burning, chill, poison, deadly floors), healing up
 * to the cap, and the fresh start of a respawn. */
#include "harness.h"

#include "COMMON/PICKUP_DEFINITIONS.H"
#include "match_roles.h"

extern void Playerai_ApplyDamageOverTime(SharedPlayer *player, void *source, f32 frameStep);
extern void Playerai_ApplyPeriodicHazardDamage(void *player, void *unused);
extern void Playerai_StartDamageTimer(void *player, f32 target, f32 rate, void *source, s32 tag);
extern void Playerai_UpdateDamageTimers(void *player, f32 frameStep);
extern void Player_DrainReserveAndDamage(void *player, f32 amount, void *source);
extern void Playerai_AddReactionReserve(SharedPlayer *player, f32 amount, void *source);
extern void Playerai_UpdateDelayedDamage(SharedPlayer *player, f32 frameStep);
extern s32 Pickup_ApplyHealth(SharedPlayer *player, const PickupHealthRow *row);
extern s32 Player_GetMaxHealth(void *player);
extern void Player_ResetRespawnedPlayer(SharedPlayer *player);
extern void Playerai_InitializePlayerHealth(SharedPlayer *player);
extern f32 g_playerReserveBounds_de[2];

/* The ground timer keeps the fraction of each step. These ticks run at a step of one time unit. */

/** The damage of one tick of contaminated ground at a health. */
static s32 ground_tick(s32 health) {
    Harness_Reset(0);
    g_players[VICTIM].health = health;
    g_players[VICTIM].surfaced = 300;
    Playerai_ApplyDamageOverTime(&g_players[VICTIM], 0, g_frameElapsedTime);
    return health - g_players[VICTIM].health;
}

static void contaminated_ground(void) {
    Harness_Reset(0);
    g_players[VICTIM].surfaced = 299;
    Playerai_ApplyDamageOverTime(&g_players[VICTIM], 0, g_frameElapsedTime);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH, "the grace time is not over at 300");
    Playerai_ApplyDamageOverTime(&g_players[VICTIM], 0, g_frameElapsedTime);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH - 3 * POINT,
               "past 300 a full player loses three points");
    Test_Check(g_players[VICTIM].surfaced == 278.5f && g_players[VICTIM].collisionState == 1,
               "a tick winds the timer back and marks the player");

    Test_Check(ground_tick(10 * POINT) == 9 * POINT, "the ground hurts more the weaker the player");
    Test_Check(ground_tick(140 * POINT) == POINT, "a tick is at least one point");
    Test_Check(ground_tick(200 * POINT) == POINT,
               "over the reference health a tick is still one point");
    Test_Check(ground_tick(2 * POINT) == 2 * POINT && g_log.deaths == 1 && g_log.last_state == 31,
               "the ground kills into state 31 and health stops at zero");

    Harness_Reset(0);
    g_players[VICTIM].surfaced = 300;
    g_players[VICTIM].shield = 60.0f;
    Playerai_ApplyDamageOverTime(&g_players[VICTIM], 0, g_frameElapsedTime);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH, "a shield holds off contaminated ground");
}

/** Ammunition drained by ten frames of the draining hazard. */
static int drained(int mounted, f32 shield) {
    static int s_mount;

    Harness_Reset(0);
    g_players[VICTIM].mount = mounted ? (void *)&s_mount : 0;
    g_players[VICTIM].shield = shield;
    g_frameElapsedTime = 0.5f; /* a thirtieth of a second, which the hazard counts in */
    for (int frame = 0; frame < 10; ++frame) {
        Playerai_ApplyPeriodicHazardDamage(&g_players[VICTIM], 0);
    }
    Test_Check(g_players[VICTIM].health == FULL_HEALTH, "the draining hazard leaves health alone");
    return 20 - g_players[VICTIM].ammo[0];
}

static void draining_ground(void) {
    Test_Check(drained(0, 0.0f) == 2, "the hazard drains a round every fifth frame");
    Test_Check(drained(1, 0.0f) == 10, "on a mount it drains every frame");
    Test_Check(drained(0, 60.0f) == 0, "a shield holds off the draining hazard");
}

/** Health lost to an eighty point burn run to its end at a tick rate. */
static s32 burn(int hz, int inflator, s32 health) {
    Harness_Reset(0);
    g_players[VICTIM].health = health;
    g_frameElapsedTime = 60.0f / (f32)hz;
    Playerai_StartDamageTimer(&g_players[VICTIM], 80.0f, 2.0f, 0, inflator);
    for (int frame = 0; frame < hz * 2; ++frame) {
        Playerai_UpdateDamageTimers(&g_players[VICTIM], g_frameElapsedTime);
    }
    Test_Check(g_players[VICTIM].damageTimers[0].m_FramesRemaining <= 0.0f, "the burn ends");
    return health - g_players[VICTIM].health;
}

static void burning(void) {
    static const int s_rates[] = {37, 60, 144, 984};

    for (int i = 0; i < 4; ++i) {
        const s32 taken = burn(s_rates[i], 0, FULL_HEALTH);
        /* The last frame is not cut to the time left, so it can add up to one frame of damage. */
        const s32 frame = (s32)(80.0f * (f32)POINT / 30.0f * (60.0f / (f32)s_rates[i])) + 1;
        Test_Check(taken >= 80 * POINT && taken <= 80 * POINT + frame,
                   "a burn deals its eighty points");
        Test_Check(burn(s_rates[i], 0, 50 * POINT) == 50 * POINT && g_log.deaths == 1,
                   "a burn kills once");
    }
    Test_Check(burn(120, 0, FULL_HEALTH) == 80 * POINT,
               "at the step of the game a burn deals exactly eighty points");
    (void)burn(60, 1, 10 * POINT);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1,
               "an inflating burn finishes a weak player");
}

static void chill_and_poison(void) {
    Harness_Reset(0);
    const f32 floor = g_playerReserveBounds_de[1];
    g_players[VICTIM].reserve = floor + 0.5f;
    Player_DrainReserveAndDamage(&g_players[VICTIM], 0.25f, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH,
               "a reserve above its floor costs no health");
    Player_DrainReserveAndDamage(&g_players[VICTIM], 0.25f, 0);
    Test_Check(g_players[VICTIM].reserve == floor && g_players[VICTIM].health == 0 &&
                   g_log.deaths == 1,
               "a reserve drained to its floor kills");

    Harness_Reset(0);
    g_players[VICTIM].reserve = 0.0f;
    Playerai_AddReactionReserve(&g_players[VICTIM], 4.25f, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH,
               "a reaction under its maximum costs no health");
    Playerai_AddReactionReserve(&g_players[VICTIM], 100.0f, 0);
    Test_Check(g_players[VICTIM].reserve == 4.5f && g_players[VICTIM].health == 0,
               "a full reaction kills");
}

static void deadly_floor_and_fuse(void) {
    Harness_Reset(0);
    g_players[VICTIM].shield = 60.0f;
    g_players[VICTIM].actionState = 32;
    Harness_Packet(VICTIM, 0, LETHAL_HIT, 128);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1,
               "a deadly floor kills through a shield");
    Test_Check(g_log.last_state == 32, "and keeps the player in its death state");

    Harness_Reset(0);
    g_players[VICTIM].pendingTime = 2.0f;
    Playerai_UpdateDelayedDamage(&g_players[VICTIM], g_frameElapsedTime);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH, "a delayed hit waits for its time");
    Playerai_UpdateDelayedDamage(&g_players[VICTIM], g_frameElapsedTime);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1,
               "a delayed hit kills when its time runs out");
}

static void healing(void) {
    PickupHealthRow row;
    memset(&row, 0, sizeof row);

    Harness_Reset(0);
    Test_Check(Player_GetMaxHealth(&g_players[VICTIM]) == FULL_HEALTH,
               "the definition gives the maximum");
    g_players[VICTIM].health = 50 * POINT;
    row.amount = 25;
    Test_Check(Pickup_ApplyHealth(&g_players[VICTIM], &row) == 1 &&
                   g_players[VICTIM].health == 75 * POINT,
               "a health pickup heals its points");
    row.amount = INT32_MAX;
    (void)Pickup_ApplyHealth(&g_players[VICTIM], &row);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH &&
                   g_players[VICTIM].actor.behavior.health == FULL_HEALTH,
               "healing stops at the maximum");
    g_players[VICTIM].health = 0;
    Test_Check(Pickup_ApplyHealth(&g_players[VICTIM], &row) == 0 && g_players[VICTIM].health == 0,
               "a pickup does not revive the dead");

    /* A healing shot on a player who takes them adds raw units and stops at the maximum. */
    static union {
        Shared_Particle particle;
        LevelActor actor;
    } s_dart;
    memset(&s_dart, 0, sizeof s_dart);
    LevelActor *dart = &s_dart.actor;
    dart->kind = 2;
    dart->modelIndex = 1026;
    Harness_Reset(0);
    g_players[VICTIM].fxFlags = 0x1000;
    g_players[VICTIM].health = FULL_HEALTH - POINT;
    Harness_Packet(VICTIM, &s_dart.particle, 100, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH - POINT + 100, "a healing shot heals");
    Harness_Packet(VICTIM, &s_dart.particle, LETHAL_HIT, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH && g_log.deaths == 0,
               "a healing shot stops at the maximum");
}

static void respawn(void) {
    static int s_mount;

    Harness_Reset(0);
    g_players[VICTIM].computerControlled = 1;
    g_players[VICTIM].mount = (void *)&s_mount;
    g_players[VICTIM].score = 3;
    g_players[VICTIM].surfaced = 250;
    g_players[VICTIM].pendingTime = 9.0f;
    g_players[VICTIM].reserve = -1.0f;
    Playerai_StartDamageTimer(&g_players[VICTIM], 80.0f, 2.0f, 0, 0);
    Harness_Hit(VICTIM, 5 * LETHAL_HIT, 0, -1);
    Test_Check(g_players[VICTIM].health == 0 && g_players[VICTIM].roundResetWordB == 1,
               "the player is gibbed");

    Player_ResetRespawnedPlayer(&g_players[VICTIM]);
    const SharedPlayer *player = &g_players[VICTIM];
    Test_Check(player->health == 100 * POINT && player->actor.behavior.health == player->health,
               "a respawn restores full health");
    Test_Check(player->shield == 60.0f && player->mount == 0,
               "a respawn gives spawn protection and no mount");
    Test_Check(player->actionState == STANDING && player->roundResetWordB == 0,
               "a respawn stands the body up");
    Test_Check(player->damageTimers[0].m_FramesRemaining == 0.0f && player->pendingTime == 0.0f &&
                   player->surfaced == 0 && player->reserve == 1.0f,
               "a respawn ends every lingering hazard");
    Harness_Hit(VICTIM, LETHAL_HIT, 0, -1);
    Test_Check(player->health == FULL_HEALTH, "spawn protection refuses a lethal hit");

    Harness_Reset(0);
    g_players[VICTIM].health = 0;
    Playerai_InitializePlayerHealth(&g_players[VICTIM]);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH,
               "a match start takes health from the character");
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(&g_gameSettings.playerSettings[VICTIM]);
    Playerai_InitializePlayerHealth(&g_players[VICTIM]);
    Test_Check(g_players[VICTIM].health == 10 * POINT, "the tagged player starts with ten points");
    G_RolesEnd();
}

void Test_Hazards(void) {
    contaminated_ground();
    draining_ground();
    burning();
    chill_and_poison();
    deadly_floor_and_fuse();
    healing();
    respawn();
}
