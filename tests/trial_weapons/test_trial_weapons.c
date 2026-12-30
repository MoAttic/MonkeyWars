/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game boot gives every local profile what a new player holds, the same record a card gets. A one player trial then gives
 * its human the weapons of the character that the profile unlocked, each in its slot, and a bot none. */
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "input/in_pakfmt.h"
#include "input/in_players.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "test_check.h"

extern void Player_InitializeProfiles(void);
extern void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex);

enum { WEAPON_BASE = 1219, SEAT = 2, UNLOCKED_LATER = 10, LOCKED = 13 };

static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;
static Model model;

/** Seats the player with a character of six weapons, two of them locked for a new player, and no weapon in hand. */
static void seat(void)
{
    static const s32 slots[8] = {WEAPON_BASE,      WEAPON_BASE + 3, WEAPON_BASE + UNLOCKED_LATER, 0,
                                 WEAPON_BASE + LOCKED, WEAPON_BASE + 4, WEAPON_BASE + 2,              911};
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memcpy(model.slots, slots, sizeof slots);
    player.actor.definition = &model;
    player.record = &settings;
    settings.enabled = 1;
    settings.slot = SEAT;
}

static int weapons_held(void)
{
    int held = 0;
    for (size_t i = 0; i < sizeof player.slots / sizeof player.slots[0]; ++i)
        held += player.slots[i].kind == 1;
    return held;
}

int main(void)
{
    uint8_t card[IN_PAKFMT_PROFILE_BYTES];
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig), .tick_rate = SYS_ENGINE_TICK_RATE};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "an engine with the options");
    Sys_EngineBind(engine);

    memset(g_localPlayerProfiles, 0xA5, sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();
    in_pakfmt_profile_blank(card);
    for (int i = 0; i < IN_PLAYERS; ++i) {
        const Profile *profile = &g_localPlayerProfiles[i];
        Profile fresh;
        memcpy(&fresh, card, sizeof fresh);
        Test_Check(profile->player == -1, "no player is seated after the boot");
        Test_Check(memcmp(profile->achievementFlags, fresh.achievementFlags, sizeof fresh.achievementFlags) == 0 &&
                       memcmp(profile->unlockFlags, fresh.unlockFlags, sizeof fresh.unlockFlags) == 0 &&
                       memcmp(profile->levelProgress, fresh.levelProgress, sizeof fresh.levelProgress) == 0 &&
                       memcmp(profile->levelFlags, fresh.levelFlags, sizeof fresh.levelFlags) == 0 &&
                       memcmp(profile->setting, fresh.setting, sizeof fresh.setting) == 0,
                   "a new profile of the game and of a card hold the same characters, weapons, lives, trials and settings");
    }

    Player_SetAchievementFlag2F(&g_localPlayerProfiles[SEAT], UNLOCKED_LATER);
    seat();
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 5 && player.slots[LOCKED].kind == 0, "the human gets the unlocked weapons of the character");
    Test_Check(player.slots[0].category == 0 && player.slots[3].category == 1 && player.slots[UNLOCKED_LATER].category == 2 &&
                   player.slots[4].category == 5 && player.slots[2].category == 6,
               "each weapon takes its slot of the character");

    seat();
    settings.slot = 0;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 4 && player.slots[UNLOCKED_LATER].kind == 0, "the weapons come from the profile of the seat");

    seat();
    settings.locked = 1;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 0, "a bot takes no weapon from a profile");
    seat();
    settings.enabled = 0;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 0, "an empty seat takes no weapon from a profile");

    seat();
    settings.slot = IN_PLAYERS;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 0, "a seat past the profiles takes no weapon");
    seat();
    player.actor.definition = NULL;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(weapons_held() == 0, "a player with no character takes no weapon");
    seat();
    player.record = NULL;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Achieve_ApplyProfileWeaponUnlocks(NULL);
    Test_Check(weapons_held() == 0, "a missing record or player is left alone");
    return 0;
}
