/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_AUDIO_SINK_H
#define N64C_AUDIO_SINK_H

#include <SDL3/SDL.h>
#include <stdio.h>

/* The name the sound server sees for this game's streams. Without it every stream is "SDL Application". Where the
 * stream plays is the session layer's policy, not the game's. */
#define N64C_AUDIO_APP_NAME "MonkeyWars"

/* Set the app and stream name hints. Call before SDL_InitSubSystem(SDL_INIT_AUDIO). */
static inline void mw_audio_name_hints(void)
{
    SDL_SetHint(SDL_HINT_APP_NAME, N64C_AUDIO_APP_NAME);
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_STREAM_NAME, N64C_AUDIO_APP_NAME);
}

/* Log that the audio subsystem did not start, once, with SDL's reason. */
static inline void mw_audio_init_failed(void)
{
    static int logged;
    if (logged) return;
    logged = 1;
    fprintf(stderr, "audio: SDL audio did not start: %s\n", SDL_GetError());
}

#endif
