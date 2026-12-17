/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_MEDIA_H
#define INST_MEDIA_H
#include "packaging/native/inst.h"

typedef struct {
    size_t start, size;
    const char *kind;
} InstPayload;

/* Derive physical payloads from the tables preceding the image or sample data.
 * The compact index contains those same tables with payloads omitted. */
InstPayload *inst_payloads(const InstPackSlice *slice, const uint8_t *data, size_t available,
                           size_t *count);
#endif
