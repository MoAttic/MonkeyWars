/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANDROID_GAME_H
#define ANDROID_GAME_H
/* Boot from bundled packs or use the developer ROM picker. Storage is the app's private directory.
 * Returns the game's exit code. */
int Android_RunGame(const char *storage);
#endif
