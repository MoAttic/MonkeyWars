/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio tap (n64c_audio_tap.c) in a build with RAGE_DEBUG_SWITCHES off: no tap is ever open. */
#include "n64c_audio.h"

int n64c_audio_tap(const char *path)
{
    (void)path;
    return 1;
}
void n64c_audio_tap_close(void) {}
