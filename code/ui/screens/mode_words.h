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

#ifdef __cplusplus
}
#endif

#endif
