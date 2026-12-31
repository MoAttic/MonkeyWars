/**
 * @module What the pause bay and the options pages read from the game settings: the game mode, the seated bots and the
 * loadout of a seat.
 */
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/GAME_OPTIONS.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_arsenal.h"
#include "MENU/SETTINGS/MENU_PAUSELOADOUT.H"

extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);
extern s32 Player_HasProfileUnlockFlag(char *, s32);

/** The game mode: the controller mode byte of the game settings. */
int UI_Options_GameMode(void) {
    return g_gameSettings.controllerMode;
}

/** Whether slot holds an enabled bot. */
int UI_Options_IsBotSeated(int slot) {
    return g_gameSettings.playerSettings[slot].enabled == 1 && g_gameSettings.playerSettings[slot].locked == 1;
}

/**
 * Appends a weapon icon to a list once.
 * @param weapons_out The list.
 * @param count How many icons it holds.
 * @param max_weapons The most it takes.
 * @param icon The icon to add, negative for none.
 * @return The new count.
 */
static int pause_loadout_append_icon(int *weapons_out, int count, int max_weapons, int icon) {
    int i;
    if (icon < 0 || count >= max_weapons) {
        return count;
    }
    for (i = 0; i < count; i++) {
        if (weapons_out[i] == icon) {
            return count;
        }
    }
    weapons_out[count] = icon;
    return count + 1;
}

/**
 * The icons of the weapons a player carries.
 * @param record The settings of the player.
 * @param weapons_out Receives the icons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
static int carried_weapons(const Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons) {
    int count = 0;
    for (int i = 1; i < 22 && count < max_weapons; i++) {
        if (record->weapons[i] == 1) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Results_GetWeaponIconValue(i));
        }
    }
    /* the melee weapon at place 0 follows the guns */
    constexpr size_t PLACES = sizeof record->packWeapons / sizeof record->packWeapons[0];
    for (size_t i = 1; i <= PLACES; i++) {
        const s32 number = record->packWeapons[i % PLACES];
        if (number >= PACK_WEAPON_FIRST) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Pack_ArsenalPictureOf(number, PACK_PICTURE_ICON));
        }
    }
    return count;
}

/**
 * Tells whether a one player trial gives a player a weapon.
 * @param player The place of the player's profile.
 * @param weapon The weapon.
 * @return True for one that the profile or Unlock All Weapons opens.
 */
static bool trial_weapon_open(int player, s32 weapon) {
    return Player_HasProfileUnlockFlag((char *)&g_localPlayerProfiles[player], weapon) == 1 ||
           G_OptionToggle("g_unlockAllWeapons");
}

/* In a one player trial a weapon is listed once the player's profile has unlocked it. A player seat past the profile
   records, which only bots hold, has nothing unlocked. */
static bool weapon_listed(int player, s32 id, bool has_profile) {
    if (id <= 0) {
        return false;
    }
    if (g_gameSettings.controllerMode != 1) {
        return true;
    }
    return has_profile && trial_weapon_open(player, id);
}

/**
 * The icons of the weapons the character of a player starts with. In a one player trial those are the ones the player's
 * profile has unlocked, or all with Unlock All Weapons.
 * @param record The settings of the player.
 * @param player The place of the player's profile.
 * @param weapons_out Receives the icons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
static int character_weapons(const Shared_PlayerSettingsRecord *record, int player, int *weapons_out, int max_weapons) {
    struct Model *model = Scene_FindActorDefinition(&g_world, 11, record->character);
    const bool has_profile = (size_t)player < sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0];
    int count = 0;
    for (int i = 0; model && i < 8 && count < max_weapons; i++) {
        const s32 id = model->slots[i] - 1219;
        if (weapon_listed(player, id, has_profile)) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Results_GetWeaponIconValue(id));
        }
    }
    return count;
}

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return TrialsFlow_Loadout(player, weapons_out, max_weapons);
    }
    const bool chosen = g_gameSettings.controllerMode == 2;
    return chosen ? carried_weapons(record, weapons_out, max_weapons)
                  : character_weapons(record, player, weapons_out, max_weapons);
}

int UI_Options_GetPauseLoadout(const Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons) {
    const int carried = carried_weapons(record, weapons_out, max_weapons);
    return carried > 0 ? carried : character_weapons(record, record->slot, weapons_out, max_weapons);
}
