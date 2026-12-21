/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Audio control bank container facts the PI layer needs (native_alctl.c). */
#ifndef NATIVE_ALCTL_H
#define NATIVE_ALCTL_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
/* The container header: a count, then per file an offset (flag bits included) and one auxiliary word. Returns the
 * count (0 when malformed) and stores the n-th file's byte offset in *fileOffset (may be NULL). */
int32_t native_al_ctl_file(const uint8_t *ctl, int32_t len, int32_t n, uint32_t *fileOffset);
/* Byte-order map of a whole container used in place (the PI layer turns its fields to host order on DMA): widths[i]
 * is 2 or 4 where a multibyte field of a header, bank file, bank, instrument, sound, envelope, wave table, ADPCM loop,
 * ADPCM book or raw loop starts, else 0. Every record reachable from the header is visited once. Returns 0 when the
 * container is malformed (an offset, count or field outside [0, len), misaligned, or two widths at one byte). */
int native_al_ctl_widths(const uint8_t *ctl, int32_t len, uint8_t *widths);
#endif
