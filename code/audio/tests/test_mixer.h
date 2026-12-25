/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A mixer for the tests that steer the master and music volumes only: effects and voices stand at full volume.
 */
#ifndef TEST_MIXER_H
#define TEST_MIXER_H

#include "audio/s_mixer.h"
#include "motech/cvar.h"

/** Creates a mixer whose effect and voice volumes are 1. The registry that holds them lives as long as the test. */
static inline S_Mixer *test_mixer(uint32_t rate, const MoTechCvar *master, const MoTechCvar *music)
{
    static MoTechCvarRegistry *registry;
    static const MoTechCvar *full;
    if (!full) {
        registry = motech_cvar_registry_create();
        full = registry ? motech_cvar_register(registry, "s_testfull", "1", 0) : nullptr;
    }
    return S_MixerCreate(rate, &(S_MixerVolumes){master, full, music, full});
}

#endif
