/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "release_audio_rig.h"
#include "../debug/n64c_debug_switches.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *capture;

/* <path>.rate holds "<rate>\n", so a reader can wrap the raw file as WAV. */
static int write_rate(const char *path, int rate)
{
    char name[4096];
    int len = snprintf(name, sizeof name, "%s.rate", path);
    if (len < 0 || (size_t)len >= sizeof name) return 0;
    FILE *file = fopen(name, "w");
    if (!file) return 0;
    int ok = fprintf(file, "%d\n", rate) > 0;
    return fclose(file) == 0 && ok;
}

int release_audio_rig_wanted(void)
{
    const char *path = n64c_debug_env(N64cDebugReleaseAudioCapture);
    return path && *path;
}

int release_audio_rig_open(int rate)
{
    if (!release_audio_rig_wanted()) return 0;
    const char *path = n64c_debug_env(N64cDebugReleaseAudioCapture);
    capture = fopen(path, "wb");
    if (!capture) return -1;
    if (!write_rate(path, rate)) {
        fprintf(stderr, "release-audio: cannot write capture rate for %s\n", path);
        _Exit(78);
    }
    return 1;
}

void release_audio_rig_mixer(MixerSynth *mixer)
{
    const char *effect = n64c_debug_env(N64cDebugReleaseAudioCaptureFx);
    mixer_synth_mute_effect(mixer, capture && effect && !strcmp(effect, "off"));
}

int release_audio_rig_write(const float *pcm, size_t frames)
{
    if (!capture) return 0;
    for (size_t at = 0; at < frames * 2;) {
        int16_t samples[1024];
        size_t count = frames * 2 - at < sizeof samples / sizeof *samples ? frames * 2 - at : sizeof samples / sizeof *samples;
        for (size_t i = 0; i < count; i++) {
            float sample = pcm[at + i];
            if (!isfinite(sample)) return 0;
            if (sample > 1) sample = 1;
            if (sample < -1) sample = -1;
            samples[i] = (int16_t)(sample * 32767);
        }
        if (fwrite(samples, sizeof samples[0], count, capture) != count || fflush(capture)) return 0;
        at += count;
    }
    return 1;
}

int release_audio_rig_close(void)
{
    const int ok = !capture || fclose(capture) == 0;
    capture = NULL;
    return ok;
}
