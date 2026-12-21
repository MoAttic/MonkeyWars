/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_AUDIO_BANK_H
#define S_AUDIO_BANK_H

#include "s_bank.h"

const MixerWave *S_AudioWave(const MixerBank *bank, uintptr_t base,
                                    size_t extent, uintptr_t table);
MixerBank *S_AudioLoadCart(const char *path, uint32_t section_table, size_t *extent);
typedef int (*ReleaseAudioRead)(void *context, uint32_t offset, void *out, uint32_t bytes);
MixerBank *S_AudioLoadReader(ReleaseAudioRead read, void *context, size_t length,
                                     uint32_t section_table, size_t *extent);

#endif
