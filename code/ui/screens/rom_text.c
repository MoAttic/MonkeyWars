/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cartridge menu strings the screen trees show. See rom_text.h.
 */
#include "ui/screens/rom_text.h"

#include <stddef.h>

/** One cartridge string and its id in the US Rev 1 menu archive. */
typedef struct RomWord {
    int id;
    const char *text;
} RomWord;

static const RomWord k_rom_words[] = {
    {ROM_TEXT_MULTIPLAYER, "MULTIPLAYER"},
    {ROM_TEXT_OK, "OK"},
    {ROM_TEXT_NAME, "NAME"},
    {ROM_TEXT_CREATE_PLAYER, "CREATE PLAYER"},
    {ROM_TEXT_PLAYER_STATS, "PLAYER STATS"},
    {ROM_TEXT_COPY_PLAYERS, "COPY PLAYERS"},
    {ROM_TEXT_CREATE_PLAYERS, "CREATE PLAYERS"},
    {ROM_TEXT_MANAGE_PAK, "MANAGE CONTROLLER PAK"},
    {ROM_TEXT_LOAD_PLAYERS, "LOAD PLAYERS"},
    {ROM_TEXT_DELETE_PLAYERS, "DELETE PLAYERS"},
    {ROM_TEXT_CONTROLLER_PAK, "CONTROLLER PAK"},
    {ROM_TEXT_CONTINUE, "CONTINUE"},
    {ROM_TEXT_SAVE, "SAVE"},
    {ROM_TEXT_QUIT, "QUIT"},
    {ROM_TEXT_PLAYER_3, "PLAYER 3"},
    {ROM_TEXT_PLAYER_2, "PLAYER 2"},
    {ROM_TEXT_PLAYER_4, "PLAYER 4"},
    {ROM_TEXT_PLAYER_1, "PLAYER 1"},
    {ROM_TEXT_OUT_OF_50, "/50"},
    {ROM_TEXT_DEATHS, "DEATHS"},
    {ROM_TEXT_KILLS, "KILLS"},
    {ROM_TEXT_MEDALS, "MEDALS"},
    {ROM_TEXT_WINS, "WINS"},
    {ROM_TEXT_ICONS, "ICONS"},
    {ROM_TEXT_NEW_GAME, "NEW GAME"},
    {ROM_TEXT_NEW_PLAYER, "NEW PLAYER"},
    {ROM_TEXT_DONE, "DONE"},
    {ROM_TEXT_EMPTY, "<EMPTY>"},
    {ROM_TEXT_NO_RAGE_WARS, "NO RAGE WARS"},
    {ROM_TEXT_DETECTED, "DETECTED."},
    {ROM_TEXT_OPTIONS, "OPTIONS"},
    {ROM_TEXT_ALL_WEAPONS, "ALL WEAPONS:"},
    {ROM_TEXT_LAYOUT_2P, "2 PLAYER LAYOUT:"},
    {ROM_TEXT_PLAYER_OPTIONS, "PLAYER OPTIONS"},
    {ROM_TEXT_ALL_CHARACTERS, "ALL CHARACTERS:"},
    {ROM_TEXT_BLOOD_COLOR, "BLOOD COLOR:"},
    {ROM_TEXT_EXTRA_MODES, "EXTRA MODES:"},
    {ROM_TEXT_CHEATS, "CHEATS"},
    {ROM_TEXT_UNLIMITED_AMMO, "UNLIMITED AMMO:"},
    {ROM_TEXT_RESOLUTION, "RESOLUTION:"},
    {ROM_TEXT_BRIGHTNESS, "BRIGHTNESS:"},
    {ROM_TEXT_SOUND_OPTIONS, "SOUND OPTIONS"},
    {ROM_TEXT_CONTROL_CONFIG, "CONTROL CONFIG:"},
    {ROM_TEXT_GO_BACK, "GO BACK"},
    {ROM_TEXT_SKIP_MAP_ASK, "SKIP MAP?"},
    {ROM_TEXT_YES, "YES"},
    {ROM_TEXT_QUIT_GAME_ASK, "QUIT GAME?"},
    {ROM_TEXT_NO, "NO"},
    {ROM_TEXT_PLAYERS_EQ, "PLAYERS ="},
    {ROM_TEXT_FLAG_LIMIT, "FLAG LIMIT:"},
    {ROM_TEXT_FRAG_LIMIT, "FRAG LIMIT:"},
    {ROM_TEXT_TAG_LIMIT, "TAG LIMIT:"},
    {ROM_TEXT_START_GAME, "START GAME"},
    {ROM_TEXT_RESUME_GAME, "RESUME GAME"},
    {ROM_TEXT_SKIP_MAP, "SKIP MAP"},
    {ROM_TEXT_QUIT_GAME, "QUIT GAME"},
    {ROM_TEXT_HOW_MANY_PLAYERS, "HOW MANY PLAYERS?"},
    {ROM_TEXT_NO_CONTROLLER, "NO CONTROLLER"},
    {ROM_TEXT_BLOOD_BLUE, "BLUE BLOOD"},
    {ROM_TEXT_BLOOD_RED, "RED BLOOD"},
    {ROM_TEXT_FRAGS, "FRAGS"},
    {ROM_TEXT_HIT_PERCENT, "HIT%"},
    {ROM_TEXT_TAGS, "TAGS"},
    {ROM_TEXT_FLAGS, "FLAGS"},
    {ROM_TEXT_TEAM, "TEAM"},
    {ROM_TEXT_DEFAULT, "DEFAULT"},
    {ROM_TEXT_FREE_SEAT, ". . . ."},
    {ROM_TEXT_TIME_LIMIT, "TIME LIMIT:"},
    {ROM_TEXT_MIN, "MIN"},
    {ROM_TEXT_KILL_FRIEND, "KILL FRIEND:"},
    {ROM_TEXT_EASY, "EASY"},
    {ROM_TEXT_NORMAL, "NORMAL"},
    {ROM_TEXT_YOU_HAVE_UNLOCKED, "YOU HAVE UNLOCKED"},
    {ROM_TEXT_MISSION_FAILED, "MISSION FAILED"},
    {ROM_TEXT_ITEM_PREVIOUSLY_ACQUIRED, "ITEM PREVIOUSLY ACQUIRED"},
    {ROM_TEXT_COMPLETED_FRAG_FEST, "CONGRATULATIONS! YOU HAVE COMPLETED FRAG FEST"},
    {ROM_TEXT_COMPLETED_TIME_TRIAL, "CONGRATULATIONS! YOU HAVE COMPLETED TIME TRIAL"},
};

/**
 * Looks up one cartridge string.
 * @param id A string id of the US Rev 1 menu archive.
 * @return The text, or nullptr for an id this table does not hold.
 */
const char *RomText(int id) {
    for (size_t i = 0; i < sizeof k_rom_words / sizeof k_rom_words[0]; i++) {
        if (k_rom_words[i].id == id) {
            return k_rom_words[i].text;
        }
    }
    return nullptr;
}
