/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RELEASE_AUDIO_BANK_H
#define RELEASE_AUDIO_BANK_H

#include "mixer_bank.h"

const MixerWave *release_audio_wave(const MixerBank *bank, uintptr_t base,
                                    size_t extent, uintptr_t table);
MixerBank *release_audio_load_cart(const char *path, uint32_t section_table, size_t *extent);
typedef int (*ReleaseAudioRead)(void *context, uint32_t offset, void *out, uint32_t bytes);
MixerBank *release_audio_load_reader(ReleaseAudioRead read, void *context, size_t length,
                                     uint32_t section_table, size_t *extent);

#endif
