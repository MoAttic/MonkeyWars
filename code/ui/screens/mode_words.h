/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The words of the game modes and of their rules. A mode names them by key, and the cartridge has none of them.
 */
#ifndef UI_SCREENS_MODE_WORDS_H
#define UI_SCREENS_MODE_WORDS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Gives the words of a key.
 * @param key The title of a mode or the label of a rule.
 * @return The words, or nullptr for no key or one without words.
 */
const char *ModeWords(const char *key);

/** The lines that say how to win a mode. */
enum { MODE_GOAL_LINES = 4 };

/**
 * Gives one line of how to win a mode, short enough for the upper bay of a console.
 * @param key The title of the mode.
 * @param line 0 to MODE_GOAL_LINES - 1.
 * @return The line, or nullptr for another key or line.
 */
const char *ModeGoal(const char *key, int line);

/**
 * Gives the title of a match type of the cartridge.
 * @param type 0 to 3, as the game numbers its match types.
 * @return The word key of the title, or nullptr for any other number.
 */
const char *ModeTypeTitle(int type);

#ifdef __cplusplus
}
#endif

#endif
