// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef N64C_F3D_NATIVE_SHADOW_H
#define N64C_F3D_NATIVE_SHADOW_H

#include "f3d_native_preset21.h"
#include "../gfx/n64c_dl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct N64cRasterShadowSink {
    void *user;
    int (*begin)(void *user, uint32_t address, unsigned width, const uint32_t words[4]);
    uint16_t (*pixel)(void *user, unsigned x, unsigned y, uint32_t rgba, uint32_t prior, uint32_t current);
} N64cRasterShadowSink;

// Runs a graphics task in detached memory. Callbacks run synchronously, once for each texture rectangle drawn in the
// state the request names (f3d_native_preset21.h) and for no other.
int n64c_raster_shadow(const N64cGfxMem *mem, uint32_t dl, uint32_t task_address, const N64cShadowState *request,
                       const N64cRasterShadowSink *sink);

#ifdef __cplusplus
}
#endif

#endif
