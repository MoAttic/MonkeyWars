/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SKY_H
#define R_SKY_H

#include "renderer/r_sky_data.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One mesh per fan: its triangles with colour 0..1 and uv over the texture size. */
typedef struct {
    R_Vertex vertices[3 * R_SKY_FAN_MAX_TRIANGLES];
    uint32_t indices[3 * R_SKY_FAN_MAX_TRIANGLES];
    size_t vertex_count;
    size_t index_count;
} R_SkyFanMesh;

void R_SkyFanToMesh(const R_SkyVertex *vertices, size_t triangles, uint32_t texture_width,
                          uint32_t texture_height, R_SkyFanMesh *out);

#ifdef __cplusplus
}
#endif

#endif
