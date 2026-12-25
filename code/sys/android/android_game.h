/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANDROID_GAME_H
#define ANDROID_GAME_H
/**
 * Boots the game with its user folder at <storage>/user. Storage is the app's private directory. With no packs there
 * the game asks for a ROM and unpacks it.
 *
 * @param storage The app's internal storage path.
 * @return The game's exit code.
 */
int Android_RunGame(const char *storage);
#endif
