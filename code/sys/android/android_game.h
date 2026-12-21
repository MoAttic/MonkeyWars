/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANDROID_GAME_H
#define ANDROID_GAME_H
/**
 * Boots the game from the packs the first-run setup extracted into <storage>/game/packs. Storage is the app's private
 * directory. With no packs there, or packs that cannot be linked, the run ends at once with a log line and code 1.
 *
 * @param storage The app's internal storage path.
 * @return The game's exit code.
 */
int Android_RunGame(const char *storage);
#endif
