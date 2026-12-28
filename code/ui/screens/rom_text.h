/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cartridge menu strings the screen trees show, looked up by the id the US Rev 1 menu archive gives them.
 *
 * Every string is the cartridge's own English text, upper cased as its font draws it. A screen names a string by id and
 * never holds words of its own, so a label that the cartridge does not have cannot be written.
 */
#ifndef UI_SCREENS_ROM_TEXT_H
#define UI_SCREENS_ROM_TEXT_H

#ifdef __cplusplus
extern "C" {
#endif

/** The ids of the strings the pause slice uses, as numbered in the US Rev 1 menu archive. */
enum {
    ROM_TEXT_MULTIPLAYER = 6,
    ROM_TEXT_OK = 11,
    ROM_TEXT_NAME = 218,
    ROM_TEXT_CREATE_PLAYER = 354,
    ROM_TEXT_PLAYER_STATS = 38,
    ROM_TEXT_COPY_PLAYERS = 31,
    ROM_TEXT_CREATE_PLAYERS = 40,
    ROM_TEXT_MANAGE_PAK = 48,
    ROM_TEXT_LOAD_PLAYERS = 57,
    ROM_TEXT_DELETE_PLAYERS = 59,
    ROM_TEXT_CONTROLLER_PAK = 60,
    ROM_TEXT_CONTINUE = 102,
    ROM_TEXT_SAVE = 228,
    ROM_TEXT_QUIT = 815,
    ROM_TEXT_PLAYER_3 = 208,
    ROM_TEXT_PLAYER_2 = 220,
    ROM_TEXT_PLAYER_4 = 222,
    ROM_TEXT_PLAYER_1 = 227,
    ROM_TEXT_OUT_OF_50 = 148,
    ROM_TEXT_DEATHS = 151,
    ROM_TEXT_KILLS = 152,
    ROM_TEXT_MEDALS = 154,
    ROM_TEXT_WINS = 156,
    ROM_TEXT_ICONS = 149,
    ROM_TEXT_NEW_GAME = 99,
    ROM_TEXT_NEW_PLAYER = 290,
    ROM_TEXT_DONE = 298,
    ROM_TEXT_EMPTY = 370,
    ROM_TEXT_NO_RAGE_WARS = 340,
    ROM_TEXT_DETECTED = 341,
    ROM_TEXT_PLAYERS = 342,
    ROM_TEXT_OPTIONS = 25,
    ROM_TEXT_TRIALS_2P = 24,
    ROM_TEXT_TRIALS_1P = 26,
    ROM_TEXT_ALL_WEAPONS = 32,
    ROM_TEXT_LAYOUT_2P = 42,
    ROM_TEXT_PLAYER_OPTIONS = 45,
    ROM_TEXT_ALL_CHARACTERS = 46,
    ROM_TEXT_BLOOD_COLOR = 47,
    ROM_TEXT_EXTRA_MODES = 49,
    ROM_TEXT_UNLIMITED_AMMO = 51,
    ROM_TEXT_RESOLUTION = 53,
    ROM_TEXT_BRIGHTNESS = 64,
    ROM_TEXT_SOUND_OPTIONS = 65,
    ROM_TEXT_CONTROL_CONFIG = 66,
    ROM_TEXT_GO_BACK = 101,
    ROM_TEXT_SKIP_MAP_ASK = 137,
    ROM_TEXT_YES = 138,
    ROM_TEXT_QUIT_GAME_ASK = 139,
    ROM_TEXT_NO = 140,
    ROM_TEXT_CHEATS = 50,
    ROM_TEXT_PLAYERS_EQ = 157,
    ROM_TEXT_FLAG_LIMIT = 753,
    ROM_TEXT_FRAG_LIMIT = 759,
    ROM_TEXT_TAG_LIMIT = 762,
    ROM_TEXT_START_GAME = 768,
    ROM_TEXT_RESUME_GAME = 781,
    ROM_TEXT_SKIP_MAP = 783,
    ROM_TEXT_QUIT_GAME = 784,
    ROM_TEXT_TO_CONTINUE = 811,
    ROM_TEXT_HOW_MANY_PLAYERS = 820,
    ROM_TEXT_NO_CONTROLLER = 823,
    ROM_TEXT_RUMBLE_THIS_GAME = 827,
    ROM_TEXT_RUMBLE_WISH = 830,
    ROM_TEXT_RUMBLE_COMPATIBLE = 831,
    ROM_TEXT_RUMBLE_NOW_IF = 832,
    ROM_TEXT_RUMBLE_INSERT = 833,
    ROM_TEXT_FRAGS = 796,
    /* The archive ends the first two in an equals sign and the button it names. The strap shows the word alone. */
    ROM_TEXT_SKINS = 86,
    ROM_TEXT_DEFAULT = 91,
    ROM_TEXT_FREE_SEAT = 89,
    ROM_TEXT_PLAYS_ALL = 724,
    ROM_TEXT_RANDOMLY = 739,
    ROM_TEXT_THE_GAUNTLET = 740,
    ROM_TEXT_MISSION_TREE = 741,
    ROM_TEXT_MAPS_IN_THE = 744,
    ROM_TEXT_AS_A_SERIES = 747,
    ROM_TEXT_TO_SELECT = 749,
    ROM_TEXT_A_MAP = 750,
    ROM_TEXT_TIME_LIMIT = 756,
    ROM_TEXT_MIN = 758,
    ROM_TEXT_KILL_FRIEND = 765,
    ROM_TEXT_BOT_CONFIGURATION = 767,
    ROM_TEXT_BOTS = 771,
    ROM_TEXT_BOT_SKILL = 772,
    /* The two blood colours of the cartridge's menu text pool, which the archive does not number. */
    ROM_TEXT_BLOOD_BLUE = 1001,
    ROM_TEXT_BLOOD_RED = 1002,
    /* The headings of the match results table, from the same unnumbered pool. */
    ROM_TEXT_HIT_PERCENT = 1003,
    ROM_TEXT_TAGS = 1004,
    ROM_TEXT_FLAGS = 1005,
    ROM_TEXT_TEAM = 1006,
    /* The bot skills, from the same unnumbered pool. */
    ROM_TEXT_NOVICE = 1007,
    ROM_TEXT_EASY = 1008,
    ROM_TEXT_NORMAL = 1009,
    ROM_TEXT_VETERAN = 1010,
    ROM_TEXT_EXPERT = 1011,
    /* The lines of the trial results, from the same unnumbered pool. The unlock line ends in the name of the character. */
    ROM_TEXT_YOU_HAVE_UNLOCKED = 1012,
    ROM_TEXT_MISSION_FAILED = 1013,
    ROM_TEXT_ITEM_PREVIOUSLY_ACQUIRED = 1014,
    ROM_TEXT_COMPLETED_FRAG_FEST = 1015,
    ROM_TEXT_COMPLETED_TIME_TRIAL = 1016
};

/**
 * Looks up one cartridge string.
 * @param id A string id of the US Rev 1 menu archive.
 * @return The text, or nullptr for an id this table does not hold.
 */
const char *RomText(int id);

#ifdef __cplusplus
}
#endif

#endif
