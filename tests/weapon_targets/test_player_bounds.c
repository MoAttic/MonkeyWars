/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The edges of the player code: a hold whose holder is gone or is no player, a damage call with no packet, a starting
 * weapon the level names outside the weapon table, a gift of an ammunition type that has no slot, awards past a full
 * profile bonus and the weapon numbers of each switch group. Runs the real game library. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

extern void Playerai_UpdateHazardDamage(SharedPlayer *player, struct LevelActor *body, float frameStep);
extern void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *state, struct CDamageInfo_t *damage);
extern void Player_ResetPlayerWeapons(SharedPlayer *player);
extern void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount);
extern int Player_AddFiftyToProfileValue15(void *profile);
extern int Player_AddFiftyToProfileValue16(void *profile);
extern void Player_AddTenToProfileValue14(void *profile);
extern s32 Weapon_IsSecondarySwitchGroup(s32 weapon);

enum { FIRST_WEAPON_NAME = 1219, WEAPONS = 22, HELD_FLAG = 0x800000 };

static SharedPlayer player, holder;
static Shared_PlayerSettingsRecord settings;
static _Alignas(16) u8 definition[1024];

static void reset(void)
{
    memset(&player, 0, sizeof player);
    memset(&holder, 0, sizeof holder);
    memset(&settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    memset(definition, 0, sizeof definition);
    player.record = &settings;
    player.actor.definition = player.weapon.definition = definition;
    player.character = g_playerActionStateHandlers;
    player.actor.behavior.animation = &player;
}

/** Ends a hold with the holder given. The damage that follows it is switched off, so only the release runs. */
static void release_hold(SharedPlayer *held)
{
    reset();
    g_gameSettings.flags = 1;
    player.actionState = 5;
    player.held = held;
    player.actor.flags = HELD_FLAG;
    Playerai_UpdateHazardDamage(&player, NULL, g_frameElapsedTime);
    Test_Check(player.held == NULL, "the hold ends");
    Test_Check(((u32)player.actor.flags & (u32)HELD_FLAG) == 0, "the held flag drops");
}

static void test_holder(void)
{
    release_hold(NULL); /* a projectile with no owner took hold */
    release_hold(&holder); /* a holder that is no player */
    holder.actor.kind = 1;
    holder.actor.flags = 0x300000;
    release_hold(&holder);
}

static void test_missing_damage_packet(void)
{
    reset();
    player.health = 100;
    Playerai_ApplyDamagePacket((struct LevelActor *)&player, &player.actor.behavior, NULL);
    Test_Check(player.health == 100, "no packet does no damage");
}

static void test_starting_weapon(u32 name, int want)
{
    static AiCharacterDefinition character;
    reset();
    memset(&character, 0, sizeof character);
    character.loadout[1] = name;
    player.actor.definition = &character;
    player.computerControlled = 1;
    Player_ResetPlayerWeapons(&player);
    Test_Check(player.selectedWeapon == want && player.requestedWeapon == want, "the starting weapon is in the table");
}

static void test_ammo_type(void)
{
    reset();
    Player_GiveAmmoWithMessage(&player, -1, 5);
    Player_GiveAmmoWithMessage(&player, AMMO_CLASS_COUNT, 5);
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i) Test_Check(player.ammo[i] == 0, "a type with no slot gives nothing");
}

static void test_bonus(void)
{
    Profile profile;
    memset(&profile, 0, sizeof profile);
    Test_Check(Player_AddFiftyToProfileValue15(&profile) == 50 && profile.bonus0 == 50, "a bonus rises by fifty");
    profile.bonus0 = 250;
    profile.bonus1 = 205;
    profile.bonus2 = 246;
    Test_Check(Player_AddFiftyToProfileValue15(&profile) == 255 && profile.bonus0 == 255, "the first bonus stays full");
    Test_Check(Player_AddFiftyToProfileValue16(&profile) == 255 && profile.bonus1 == 255, "the third bonus fills");
    Player_AddTenToProfileValue14(&profile);
    Test_Check(profile.bonus2 == 255, "the second bonus stays full");
}

static void test_switch_group(void)
{
    const u32 group = 1u << 2u | 1u << 7u | 1u << 8u | 1u << 9u | 1u << 13u | 1u << 14u | 1u << 15u;
    for (int weapon = -1; weapon <= WEAPONS; ++weapon) {
        const int want = weapon >= 0 && weapon < WEAPONS && (group >> (u32)weapon & 1u);
        Test_Check(Weapon_IsSecondarySwitchGroup(weapon) == want, "the weapons of the second switch group");
    }
}

int main(void)
{
    test_holder();
    test_missing_damage_packet();
    test_starting_weapon(FIRST_WEAPON_NAME + 5, 5);
    test_starting_weapon(FIRST_WEAPON_NAME + WEAPONS - 1, WEAPONS - 1);
    test_starting_weapon(FIRST_WEAPON_NAME + WEAPONS, 0);
    test_starting_weapon(FIRST_WEAPON_NAME - 1, 0);
    test_starting_weapon(0, 0);
    test_ammo_type();
    test_bonus();
    test_switch_group();
    puts("player_bounds: ok");
    return 0;
}
