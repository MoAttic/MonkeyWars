/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_ENVELOPE_INTERNAL_H
#define COMMON_AUDIO_ENVELOPE_INTERNAL_H
#include "TYPES.H"
s16 _getRate(f64 volume, f64 target, s32 samples, u16 *fraction);
f64 _ldexpf(f64 value, s32 exponent);
f32 _getVol(f32 initial, s32 samples, s32 integer, s32 fraction);
#endif
