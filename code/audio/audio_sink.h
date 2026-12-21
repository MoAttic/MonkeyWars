/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_AUDIO_SINK_H
#define NATIVE_AUDIO_SINK_H

#include <SDL3/SDL.h>
#include <stdio.h>

/* The name the sound server sees for this game's streams. Without it every stream is "SDL Application". Where the
 * stream plays is the session layer's policy, not the game's. */
#define NATIVE_AUDIO_APP_NAME "MonkeyWars"
/* Cross-platform callback frame cadence (~10.7 ms at 48 kHz, ~11.6 ms at 44.1 kHz). Sets a clean default so backends
 * like AAudio do not pick brittle 2 ms MMAP bursts while keeping audio latency crisp across desktop and mobile. */
#define NATIVE_AUDIO_SAMPLE_FRAMES "512"

/* Set the app, stream name, and default device callback frame hints. Call before SDL_InitSubSystem(SDL_INIT_AUDIO). */
static inline void mw_audio_name_hints(void)
{
    SDL_SetHint(SDL_HINT_APP_NAME, NATIVE_AUDIO_APP_NAME);
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_STREAM_NAME, NATIVE_AUDIO_APP_NAME);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, NATIVE_AUDIO_SAMPLE_FRAMES, SDL_HINT_DEFAULT);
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
