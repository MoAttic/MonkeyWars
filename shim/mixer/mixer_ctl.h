/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXER_CTL_H
#define MIXER_CTL_H
#include "../n64c_os.h"
/* Wave tables of a container, each once (shared sounds visited once), for the native mixer (mixer/). type is
 * N64C_AL_ADPCM_WAVE or N64C_AL_RAW16_WAVE; base and len are bytes of the tbl image; loop and book are byte offsets
 * of the wave's loop record and ADPCM book in the container (0 when absent). */
enum { N64C_AL_ADPCM_WAVE = 0, N64C_AL_RAW16_WAVE = 1 };
typedef struct {
    u32 offset; /* the wave record's own byte offset: its identity */
    u32 base, len;
    u32 loop, book;
    u8 type;
} N64cAlWave;
/* Stores up to max waves in out (may be NULL to only count); returns the number of distinct waves in the container,
 * or -1 when it is malformed. */
s32 n64c_al_ctl_waves(const u8 *ctl, s32 len, N64cAlWave *out, s32 max);
/* A loop record in host order: start, end, count (0xFFFFFFFF loops forever). state, when non-NULL, receives the 16
 * ADPCM decoder state samples that follow (an ADPCM loop record); pass NULL for a raw loop. Returns 0 when the record
 * lies outside the container. */
typedef struct { u32 start, end, count; } N64cAlLoop;
int n64c_al_ctl_loop(const u8 *ctl, s32 len, u32 offset, N64cAlLoop *loop, s16 *state);
/* An ADPCM book in host order: order and predictor count; the codebook (order * npredictors * 8 halfwords) goes to
 * out when out is non-NULL and cap is large enough. Returns 0 when the record is malformed or cap too small. */
int n64c_al_ctl_book(const u8 *ctl, s32 len, u32 offset, s32 *order, s32 *npredictors, s16 *out, s32 cap);
#endif
