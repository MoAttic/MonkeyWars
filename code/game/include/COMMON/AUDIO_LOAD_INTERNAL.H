/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_LOAD_INTERNAL_H
#define COMMON_AUDIO_LOAD_INTERNAL_H
#include "TYPES.H"
#include "acmd.h"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
u32 Sound_GetCachedAudioBlockAddress(void *book, s32 size);
Acmd *_decodeChunk(Acmd *commands, ALLoadFilter48_2 *filter, s32 samples,
                   s32 bytes, s16 output, s16 input, u32 flags);
#endif
