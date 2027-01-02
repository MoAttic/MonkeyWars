/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the audio tests share: a mixer whose effects and voices stand at full volume, and an echo run by the frame.
 */
#ifndef TEST_MIXER_H
#define TEST_MIXER_H

#include "audio/s_mixer.h"
#include "motech/audio.h"
#include "motech/cvar.h"
#include "motech/echo.h"

/** Creates a mixer whose effect and voice volumes are 1. The registry that holds them lives as long as the test. */
static inline S_Mixer *test_mixer(uint32_t rate, const MoTechCvar *master, const MoTechCvar *music)
{
    static MoTechCvarRegistry *registry;
    static const MoTechCvar *full;
    if (!full) {
        registry = motech_cvar_registry_create();
        full = registry ? motech_cvar_register(registry, "s_testfull", "1", 0) : nullptr;
    }
    return S_MixerCreate(rate, &(S_MixerVolumes){master, full, music, full}, MOTECH_AUDIO_MAX_VOICES);
}

/** Runs an echo for one frame and returns what is heard of it. */
static inline float test_echo(MoTechEcho *echo, float send)
{
    float wet = 0.0f;
    motech_echo_run(echo, &send, &wet, 1);
    return wet;
}

#endif
