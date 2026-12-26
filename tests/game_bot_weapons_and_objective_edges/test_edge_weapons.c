/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ammunition checks, a bot's weapon choice and the recoil shake, at the edges: empty and boundary
 * ammunition, weapon slots outside the table, ties, unknown weapon modes and odd tick rates. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "test_check.h"

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);
extern s32 Weapon_PickRandomArmedWeapon(void *player);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);
extern void Nav_RequestRandomArmedWeapon(void *brain);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *state);

enum { WEAPONS = 22, FIRST_PICKUP = 1219, CARRIED = 8, UNITS_PER_SECOND = 30 };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
Shared_World g_world;
float g_frameElapsedTime;
float g_weaponShakeInitialAngle = 0.0f;
float g_weaponShakeAngleRate = 1.0f;
float g_weaponShakeActiveDecay = 1.0f;
float g_weaponShakeIdleDecay = 1.0f;
WeaponRecord *g_weaponInfoByType[WEAPONS];

static WeaponRecord s_weapons[WEAPONS];
static s16 s_classes[WEAPONS][4];
static SharedPlayer s_player;
static AiController s_brain;
static s32 s_rolls[4];
static int s_rolled;
static int s_live_effects;
static int s_pinned;

s32 Graphu64_NextRandom(void) {
    return s_rolls[s_rolled++ % 4];
}
s32 Particle_CountOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
    return s_live_effects;
}
/* No mode runs here, so the player chooses the weapon. */
int G_GameModeWeapon(const void *record);
int G_GameModeWeapon(const void *record) {
    (void)record;
    return -1;
}
int Runner_PinnedWeapon(const void *record) {
    (void)record;
    return s_pinned;
}
void Random_NoteRunnerWeapon(const void *record, s32 weapon, const char *name) {
    (void)record;
    (void)weapon;
    (void)name;
}

static void rolls(s32 first, s32 second) {
    s_rolls[0] = first;
    s_rolls[1] = second;
    s_rolls[2] = first;
    s_rolls[3] = second;
    s_rolled = 0;
}

/** A computer player with empty ammunition. Every weapon draws one round of class slot 1 in
 * ammunition class 0. */
static void arm(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_player, 0, sizeof s_player);
    memset(&s_brain, 0, sizeof s_brain);
    s_live_effects = 0;
    s_pinned = -1;
    for (int i = 0; i < WEAPONS; ++i) {
        s_classes[i][0] = 1;
        s_classes[i][1] = 100;
        s_classes[i][2] = 0;
        s_classes[i][3] = 1;
        s_weapons[i].classes.weaponClass = s_classes[i];
        g_weaponInfoByType[i] = &s_weapons[i];
    }
    s_player.record = &g_gameSettings.playerSettings[0];
    s_player.computerControlled = 1;
    s_brain.player = &s_player;
    s_brain.actionDelay = 9;
    rolls(0, 0);
}

static void ammunition_limits(void) {
    arm();
    for (s32 weapon = 1; weapon < 16; ++weapon) {
        if (weapon != 12) {
            Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, weapon) == 0,
                       "an empty player is unarmed");
        }
    }
    s_player.ammo[1] = 1;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 2) == 1, "one round meets a cost of one");
    s_classes[2][3] = 2;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 2) == 0,
               "one round misses a cost of two");
    s_player.ammo[1] = -32768;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 1) == 0, "negative ammunition is none");
    s_player.ammo[0] = 2;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 3) == 0, "weapon 3 needs three rounds");
    s_player.ammo[0] = 4;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 3) == 1, "weapon 3 has them");
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 4) == 0, "weapon 4 needs five rounds");
    s_player.ammo[0] = 5;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 4) == 1, "weapon 4 has them");
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 12) == 0,
               "weapon 12 empty with nothing in flight");
    s_live_effects = 1;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 12) == 1,
               "weapon 12 stays while its shot lives");
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 16) == 0, "weapon 16 is never armed");
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, 17) == 0, "weapon 17 is never armed");
    for (s32 weapon = 18; weapon < WEAPONS; ++weapon) {
        Test_Check(Playerai_PlayerHasAmmoForWeapon(&s_player, weapon) == 1,
                   "weapons 18 to 21 count as armed");
    }
}

static void random_pick(void) {
    arm();
    for (s32 roll = 0; roll < 44; ++roll) {
        s_player.selectedWeapon = 5;
        rolls(roll, roll);
        Test_Check(Weapon_PickRandomArmedWeapon(&s_player) == 0,
                   "only the always armed weapon is picked");
    }
    s_player.ammo[1] = 1; /* weapons 0, 1, 2 and 5 to 15 but not 3, 4 */
    s_player.selectedWeapon = 15;
    rolls(0, 0);
    Test_Check(Weapon_PickRandomArmedWeapon(&s_player) == 0,
               "the pick wraps after the last weapon");
    s_player.selectedWeapon = 2;
    rolls(0, 0);
    Test_Check(Weapon_PickRandomArmedWeapon(&s_player) == 5, "unarmed weapons are stepped over");
    s_player.selectedWeapon = 21;
    rolls(0, 0);
    Test_Check(Weapon_PickRandomArmedWeapon(&s_player) == 0,
               "a selection past the pick range restarts at 0");
    s_player.selectedWeapon = -1;
    rolls(0, 0);
    Test_Check(Weapon_PickRandomArmedWeapon(&s_player) == 0, "no selection starts at 0");
}

static void bot_choice(void) {
    s32 offered[CARRIED];
    struct Model definition = {0};

    arm();
    s_player.actor.definition = (void *)&definition;
    for (int i = 0; i < CARRIED; ++i) {
        definition.slots[i] = FIRST_PICKUP + i;
        offered[i] = 0;
    }
    /* The first word of a class record is its ammunition slot, and slots 1 and 2 are what the
     * weapon modes filter. */
    for (int i = 0; i < WEAPONS; ++i) {
        s_classes[i][0] = 3;
    }
    for (int i = 0; i < 4; ++i) {
        s_player.ammo[i] = 100;
    }
    s_player.requestedWeapon = -7;
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == -7 && s_brain.actionDelay == 9,
               "no offered weapon changes nothing");

    for (int i = 0; i < CARRIED; ++i) {
        offered[i] = 1;
    }
    for (s32 roll = 0; roll < 2 * CARRIED; ++roll) {
        s_player.selectedWeapon = 20;
        rolls(roll, roll);
        Nav_SelectAvailableWeapon(&s_brain, offered);
        /* In mode 0 weapon 6 is offered as 5. */
        s32 want = roll % CARRIED == 6 ? 5 : roll % CARRIED;
        Test_Check(s_player.requestedWeapon == want, "each offered weapon can be drawn");
    }

    s_player.computerControlled = 0;
    s_player.requestedWeapon = -7;
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == -7, "a human keeps the weapon");
    s_player.computerControlled = 1;

    for (int i = 0; i < CARRIED; ++i) {
        definition.slots[i] = i < 4 ? 0 : -1000000;
    }
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == -7, "slots below the first pickup id are ignored");

    for (int i = 0; i < CARRIED; ++i) {
        definition.slots[i] = i == 0 ? FIRST_PICKUP + 2 : 0;
    }
    const struct {
        u8 mode;
        s16 weapon_class;
        int chosen;
    } modes[] = {{0, 1, 0}, {0, 2, 0}, {1, 1, 1},   {1, 2, 0},
                 {2, 1, 1}, {2, 2, 1}, {200, 1, 0}, {200, 0, 1}};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        s_classes[2][0] = modes[i].weapon_class;
        s_player.record->team = modes[i].mode;
        s_player.selectedWeapon = 20;
        s_player.requestedWeapon = -7;
        rolls(0, 0);
        Nav_SelectAvailableWeapon(&s_brain, offered);
        Test_Check((s_player.requestedWeapon == 2) == modes[i].chosen,
                   "the weapon mode filters by class");
        Test_Check(s_player.record->team == (modes[i].mode > 2 ? 0 : modes[i].mode),
                   "an unknown mode resets to 0");
    }

    s_classes[2][0] = 1;
    s_player.record->team = 2;
    s_player.selectedWeapon = 2;
    s_player.requestedWeapon = -7;
    s_brain.actionDelay = 9;
    rolls(21, 0);
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == -7, "a held weapon is kept on a roll of 21");
    rolls(20, 0);
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == 2 && s_brain.actionDelay == 9,
               "choosing the held weapon does not switch");
    s_live_effects = 1;
    s_player.requestedWeapon = -7;
    rolls(0, 0);
    Nav_SelectAvailableWeapon(&s_brain, offered);
    Test_Check(s_player.requestedWeapon == -7, "a held weapon with a live shot is kept");
}

static void pinned_and_random_request(void) {
    arm();
    s_player.selectedWeapon = 3;
    s_player.requestedWeapon = -7;
    rolls(21, 0);
    Nav_RequestRandomArmedWeapon(&s_brain);
    Test_Check(s_player.requestedWeapon == -7, "a roll of 21 asks for nothing");
    rolls(20, 0);
    Nav_RequestRandomArmedWeapon(&s_brain);
    Test_Check(s_player.requestedWeapon == 0 && s_brain.actionDelay == 0, "a roll of 20 switches");

    const int outside[] = {-1, WEAPONS, 1000000, -2000000000};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        s_pinned = outside[i];
        s_player.requestedWeapon = -7;
        rolls(21, 0);
        Nav_RequestRandomArmedWeapon(&s_brain);
        Test_Check(s_player.requestedWeapon == -7,
                   "a pinned weapon outside the table pins nothing");
    }
}

/** At any tick rate the recoil never goes below zero and the shake comes to rest. How long that
 * takes is not checked: the unit scales its decay by the tick length twice, and the game only ever
 * runs it at its fixed step. */
static void recoil_at_odd_tick_rates(void) {
    const int rates[] = {1, 37, 984};
    const int modes[] = {0, 1};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        for (size_t m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
            CShakeAxis axis = {.mode = modes[m], .value = 6.0f};
            g_frameElapsedTime = (f32)UNITS_PER_SECOND / (f32)rates[r];
            /* A one second tick ends the whole shake in its first update. */
            Test_Check((Weapon_UpdateShakeAxis(&axis) == 0) == (rates[r] > 1),
                       "a short tick is still shaking");
            Test_Check(axis.m_Amp >= 0.0f && axis.m_Amp <= 12.0f,
                       "the amplitude is at most twice the kick");
            for (int tick = 1; tick < 10 * rates[r]; ++tick) {
                (void)Weapon_UpdateShakeAxis(&axis);
                Test_Check(axis.value >= 0.0f && axis.m_LastShake >= 0.0f && axis.m_Amp >= 0.0f,
                           "no undershoot");
            }
            Test_Check(axis.value == 0.0f && axis.m_Amp == 0.0f, "the shake comes to rest");
            Test_Check(Weapon_UpdateShakeAxis(&axis) == 1, "a still axis reports it");
        }
    }
    CShakeAxis kicked = {.mode = 7, .value = -5.0f};
    g_frameElapsedTime = 1.0f;
    Test_Check(Weapon_UpdateShakeAxis(&kicked) == 1 && kicked.value == -4.0f,
               "a negative kick eases back up");
}

int main(void) {
    ammunition_limits();
    random_pick();
    bot_choice();
    pinned_and_random_request();
    recoil_at_odd_tick_rates();
    (void)printf("bot_edges_weapons: ammunition, weapon choice and recoil\n");
    return 0;
}
