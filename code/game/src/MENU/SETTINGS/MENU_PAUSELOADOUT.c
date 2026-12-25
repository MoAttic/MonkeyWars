/**
 * @module What the pause bay and the options pages read from the game settings: the blood and screen layout bytes, the
 * game mode, the seated bots and the loadout of the seat the pause bay shows.
 */
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "PORT/GAME_OPTIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"
#include "MENU/PAUSELOADOUT.H"

extern struct PlayerSettingsOptionRow g_characterPortraitRecords[];
extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);
extern s32 Player_HasProfileUnlockFlag(char *, s32);

/** The blood color byte of the game settings. */
int UI_Options_GetBloodColor(void) {
    return g_gameSettings.bloodMode;
}

/** Sets the blood color byte of the game settings. */
void UI_Options_SetBloodColor(int value) {
    g_gameSettings.bloodMode = value;
}

/** The two player screen layout: 1 for side by side, from the g_twoPlayerLayout cvar. */
int UI_Options_GetTwoPlayerLayout(void) {
    return G_TwoPlayerColumns() ? 1 : 0;
}

/** Sets the two player screen layout through the g_twoPlayerLayout cvar: non zero for side by side. */
void UI_Options_SetTwoPlayerLayout(int value) {
    G_TwoPlayerColumnsSet(value != 0);
}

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
 * The seat the pause page shows.
 * @return The first enabled human, else the first enabled seat, else seat 0.
 */
static int pause_loadout_player(void) {
    int player = -1;
    int i;
    for (i = 0; i < 8; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1 && g_gameSettings.playerSettings[i].locked == 0) {
            player = i;
            break;
        }
    }
    if (player < 0) {
        for (i = 0; i < 8; i++) {
            if (g_gameSettings.playerSettings[i].enabled == 1) {
                player = i;
                break;
            }
        }
    }
    if (player < 0) {
        player = 0;
    }
    return player;
}

/**
 * The character of the seat the pause page shows.
 * @param row_out Receives the character row, or nullptr.
 * @return The character key, or -1 when it has no row.
 */
int UI_Options_GetPauseCharacter(int *row_out) {
    const int character = (int)g_gameSettings.playerSettings[pause_loadout_player()].character;
    const int row = Key_FindKeyIndex(character);
    if (row_out) {
        *row_out = row;
    }
    return row >= 0 ? character : -1;
}

/**
 * The icons of the weapons a seat carries.
 * @param player The seat.
 * @param weapons_out Receives the icons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
static int carried_weapons(int player, int *weapons_out, int max_weapons) {
    int count = 0;
    for (int i = 1; i < 22 && count < max_weapons; i++) {
        if (g_gameSettings.playerSettings[player].weapons[i] == 1) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Results_GetWeaponIconValue(i));
        }
    }
    return count;
}

/**
 * The icons of the weapons the character of a seat starts with. In a one player trial those are the ones the player's profile
 * has unlocked.
 * @param player The seat.
 * @param weapons_out Receives the icons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
static int character_weapons(int player, int *weapons_out, int max_weapons) {
    struct Model *model = Scene_FindActorDefinition(&g_world, 11, g_gameSettings.playerSettings[player].character);
    /* Seats past the profile records, which only bots hold, have nothing unlocked. */
    const bool has_profile = (size_t)player < sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0];
    int count = 0;
    for (int i = 0; model && i < 8 && count < max_weapons; i++) {
        const s32 id = model->slots[i] - 1219;
        if (id > 0 && (g_gameSettings.controllerMode != 1 ||
                       (has_profile && Player_HasProfileUnlockFlag((char *)&g_localPlayerProfiles[player], id) == 1))) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Results_GetWeaponIconValue(id));
        }
    }
    return count;
}

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    return g_gameSettings.controllerMode == 2 ? carried_weapons(player, weapons_out, max_weapons)
                                              : character_weapons(player, weapons_out, max_weapons);
}

/**
 * The portrait and weapon icons of the seat the pause page shows.
 * @param portrait_out Receives the portrait, or -1.
 * @param weapons_out Receives the weapon icons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int UI_Options_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons) {
    const int player = pause_loadout_player();
    s32 character;
    s32 row;

    if (portrait_out) {
        *portrait_out = -1;
    }
    if (max_weapons < 0) {
        max_weapons = 0;
    }
    character = (s32)g_gameSettings.playerSettings[player].character;
    row = Key_FindKeyIndex(character);
    if (portrait_out && row >= 0) {
        *portrait_out = g_characterPortraitRecords[row].portrait;
    }
    if (!weapons_out || max_weapons == 0) {
        return 0;
    }
    const int carried = carried_weapons(player, weapons_out, max_weapons);
    return carried > 0 ? carried : character_weapons(player, weapons_out, max_weapons);
}
