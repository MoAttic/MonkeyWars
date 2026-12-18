/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_SKY_H
#define N64C_NATIVE_SKY_H

#include "render/native_sky_data.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One mesh per fan: its triangles with colour 0..1 and uv over the texture size. */
typedef struct {
    R_Vertex vertices[3 * N64C_SKY_FAN_MAX_TRIANGLES];
    uint32_t indices[3 * N64C_SKY_FAN_MAX_TRIANGLES];
    size_t vertex_count;
    size_t index_count;
} N64cSkyFanMesh;

void n64c_sky_fan_to_mesh(const N64cSkyVertex *vertices, size_t triangles, uint32_t texture_width,
                          uint32_t texture_height, N64cSkyFanMesh *out);

#ifdef __cplusplus
}
#endif

#endif
