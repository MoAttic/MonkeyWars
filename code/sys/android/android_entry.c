/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The process entry of the Android game library: SDL's game Activity loads libmain.so and calls main.
 */
#include "android_game.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

/**
 * Runs the game from the app's internal storage.
 *
 * @param argc Unused, the Activity passes none.
 * @param argv Unused.
 * @return The game's exit code, 1 when the app has no storage.
 */
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *storage = SDL_GetAndroidInternalStoragePath();
    if (!storage) {
        SDL_Log("fatal: no app storage");
        return 1;
    }
    return Android_RunGame(storage);
}
