/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wave 2 hook: one shadow map atlas pass for the Vulkan and GLES3 backends.
 *
 * Design. Every shadow casting light of a frame (N64C_LIGHT_SHADOW, ranked and capped by the light budget in
 * n64c_lights.h) owns one square tile of a single depth atlas. The frame draws the casters into the atlas in ONE render
 * pass, one viewport and scissor per tile, and the world pass then samples the atlas with a comparison sampler. One
 * atlas means one attachment, one pass and one binding for every light, on both backends.
 *
 * The plan is fixed by the Shadow Quality setting alone: tile size, how many lights are shadowed and the filter width
 * are constants of the quality. The plan never reads the screen size, the render scale or the frame rate, so the cost is
 * the same at 640x480 and at 100k wide, and the pass is a fixed few draws a frame at 60 or at 10k frames a second. A
 * light that holds no tile, and a frame with Shadow Quality Off, take the existing blob shadows.
 *
 * Backend contract (the backend owns every GPU object, this file owns the layout and the order of calls):
 *   Vulkan: one VK_FORMAT_D32_SFLOAT image of atlas_size squared, one render pass with a depth only subpass, a depth
 *           bias in the pipeline, and a VkSampler with compareEnable (VK_COMPARE_OP_LESS_OR_EQUAL). The pass ends with a
 *           barrier from depth attachment write to fragment shader read.
 *   GLES3:  one DEPTH_COMPONENT24 (or DEPTH_COMPONENT32F) texture of atlas_size squared, one framebuffer with only a
 *           depth attachment, glPolygonOffset for the bias, and TEXTURE_COMPARE_MODE set to COMPARE_REF_TO_TEXTURE with a
 *           sampler2DShadow in the world shader. GLES3 needs no barrier.
 * A backend that cannot make the atlas leaves create unset to fail, and the run reports zero tiles. */
#ifndef R_SHADOW_ATLAS_H
#define R_SHADOW_ATLAS_H

#include "gfx/n64c_lights.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_SHADOW_ATLAS_GRID = 4,                  /* tiles on one side of the atlas */
    R_SHADOW_ATLAS_MAX_TILES = 8              /* the most lights any quality shadows */
};

typedef struct R_ShadowAtlasPlan {
    int quality;    /* N64C_SHADOW_*, clamped */
    int tile_size;  /* texels on a tile side, 0 when Off */
    int atlas_size; /* texels on the atlas side (tile_size times R_SHADOW_ATLAS_GRID), 0 when Off */
    int max_tiles;  /* lights this quality shadows */
    int filter_taps; /* the comparison filter's width in texels (1 hard, 3 or 5 soft) */
} R_ShadowAtlasPlan;

typedef struct R_ShadowTile {
    int light;      /* index into the frame's lights */
    int x, y, size; /* the tile's rectangle in texels, y down from the top left */
} R_ShadowTile;

typedef struct R_ShadowAtlasBackend {
    const char *name; /* "vulkan" or "gles3" */
    bool (*create)(void *user, const R_ShadowAtlasPlan *plan); /* once, or again when the plan changes */
    void (*begin_pass)(void *user);                              /* bind and clear the atlas */
    void (*draw_tile)(void *user, const R_ShadowTile *tile, const N64cDynamicLight *light,
                      const N64cShadowCaster *casters, int caster_count);
    void (*end_pass)(void *user);                                /* make the atlas readable by the world pass */
    void (*destroy)(void *user);
} R_ShadowAtlasBackend;

/* The plan of a quality. Off gives an all zero plan. */
void R_ShadowAtlasBuildPlan(int quality, R_ShadowAtlasPlan *plan);
/* Gives the shadow casting lights of the frame a tile each, in the order the frame ranks them, up to the plan's
 * max_tiles. Returns the tile count. The tiles of one frame never overlap and lie inside the atlas. */
int R_ShadowAtlasAssign(const R_ShadowAtlasPlan *plan, const N64cLightFrame *frame,
                             R_ShadowTile tiles[R_SHADOW_ATLAS_MAX_TILES]);
/* Runs the one pass: create when the plan changed since the last run, begin, a draw per tile, end. A frame with no
 * tile calls nothing. Returns the tiles drawn (0 when create fails). */
typedef struct R_ShadowAtlasState {
    R_ShadowAtlasPlan created; /* the plan the backend last created, all zero before the first */
} R_ShadowAtlasState;
int R_ShadowAtlasRun(const R_ShadowAtlasBackend *backend, void *user, R_ShadowAtlasState *state,
                          const R_ShadowAtlasPlan *plan, const N64cLightFrame *frame);

#ifdef __cplusplus
}
#endif

#endif /* R_SHADOW_ATLAS_H */
