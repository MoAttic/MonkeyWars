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
    ROM_TEXT_PRESS_A = 817,
    ROM_TEXT_HOW_MANY_PLAYERS = 820,
    ROM_TEXT_NO_CONTROLLER = 823,
    ROM_TEXT_RUMBLE_THIS_GAME = 827,
    ROM_TEXT_RUMBLE_WISH = 830,
    ROM_TEXT_RUMBLE_COMPATIBLE = 831,
    ROM_TEXT_RUMBLE_NOW_IF = 832,
    ROM_TEXT_RUMBLE_INSERT = 833,
    /* The two blood colours of the cartridge's menu text pool, which the archive does not number. */
    ROM_TEXT_BLOOD_BLUE = 1001,
    ROM_TEXT_BLOOD_RED = 1002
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
