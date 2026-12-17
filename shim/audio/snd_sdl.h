/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_SDL_H
#define SND_SDL_H

#include <stddef.h>
#include <stdint.h>

/* The pinned SDL resampler needs up to seven source frames plus rounding. */
enum { S_SDL_LOOKAHEAD_FRAMES = 8 };

/* The guest control thread submits copied stereo PCM. The device opens on
 * demand, independently of submission. Shutdown cancels an in-flight open. */
void S_SubmitPcm(void *user, const int16_t *pcm, size_t frames, uint32_t rate);
void S_SetPaused(int paused);
void S_Shutdown(void);

#endif
