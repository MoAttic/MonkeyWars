/* SPDX-License-Identifier: GPL-3.0-or-later */
/* AI output adapter. The guest buffer has the audio ABI's word-swapped layout. */
#ifndef N64C_AUDIO_H
#define N64C_AUDIO_H
#include "../n64c_os.h"
#include "../audio_abi/n64a_abi.h"

/* Called synchronously on the guest thread. NULL restores the default sink:
 * SDL3 in a full build, a null sink in a shim-only build. Set while idle. */
void n64c_set_audio_sink(N64aPcmSink sink, void *user);
void n64c_audio_reset(void); /* also closes the tap */
/* A tap sees every block the guest hands the sink, before the sink does. Only the debug flavour sets one
 * (n64c_audio_tap.c). NULL removes it. */
typedef void (*N64cAudioTap)(const int16_t *frames, size_t count, uint32_t rate);
void n64c_audio_set_tap(N64cAudioTap tap);
/* The debug flavour's tap (n64c_audio_tap.c, its stand-in n64c_audio_tap_off.c does nothing). n64c_audio_tap appends every PCM
 * frame the sink gets to path (s16 stereo, host order) and keeps path.rate = "<rate>\n"; NULL closes it. Returns 0 when path
 * cannot be opened. A write error closes the tap, never the audio. The tap keeps to wall time (at most 250 ms ahead of it): a
 * guest faster than real time is tapped in snippets, the rest skipped. n64c_audio_tap_close closes it. */
int n64c_audio_tap(const char *path);
void n64c_audio_tap_close(void);
#endif
