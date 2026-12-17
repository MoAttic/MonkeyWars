/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_REVERB_INTERNAL_H
#define COMMON_AUDIO_REVERB_INTERNAL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ALDELAY28.H"
#include "acmd.h"
void *_filterBuffer(void *filter, s32 buffer, s32 samples, void *commands);
f32 _getDelta(ALDelay28 *delay, s32 samples);
Acmd *_loadBuffer(ALFx *effect, s16 *buffer, s32 count, s32 offset, Acmd *commands);
#endif
