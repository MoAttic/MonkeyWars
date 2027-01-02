/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANDROID_GAME_H
#define ANDROID_GAME_H

/** The most launch words one start may carry. */
#define ANDROID_LAUNCH_WORDS 64

/** The room of one launch word, its NUL included. */
#define ANDROID_WORD_SIZE 256

/**
 * Boots the game with its user folder at <storage>/user and the launch words of the start intent on its command line.
 * Storage is the app's private directory. With no packs there the game asks for a ROM and unpacks it.
 *
 * A start is refused whole, never trimmed, when it carries more than ANDROID_LAUNCH_WORDS words, a word that does not fit
 * ANDROID_WORD_SIZE, or a -h or -- option: the app alone names its folders.
 *
 * @param storage The app's internal storage path.
 * @param argc Count of argv, at least 1.
 * @param argv SDL's program name, then the launch words (+set, +exec, +demo, +quit). The engine refuses an unknown one.
 * @return The game's exit code, 2 when the launch words are refused.
 */
int Android_RunGame(const char *storage, int argc, char **argv);
#endif
