/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_AUDIO_SAVE_FILTER_H
#define COMMON_AUDIO_SAVE_FILTER_H
#include "TYPES.H"
#include "COMMON/ALDELAY28.H"
typedef struct ALSave_u1 {
    ALFilter_u1 filter;
    s32 dramout, first;
} ALSave_u1;
#endif
