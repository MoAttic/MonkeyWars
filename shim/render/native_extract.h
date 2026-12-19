/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_EXTRACT_H
#define N64C_NATIVE_EXTRACT_H
#include "renderer/r_native.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The host side mesh extractor. It reads a translated host display list (the pairs of pointer wide words
 * n64c_dl_translate returns, F3DEX2 words with host operand pointers) once and builds native draws from it: vertices,
 * triangles, the model view and projection matrices, the combiner, depth, cull and alpha state, and the texture the
 * tile names. The result is cached by the caller, so a static room is decoded once and drawn every frame from the
 * stored draws (n64c_native_render_submit_draw).
 *
 * Lit actors: G_MOVEMEM lights and G_MW_NUMLIGHT are read, and under G_LIGHTING each vertex is lit on the CPU at load
 * time (ambient plus clamped directional cosine, through the current pose matrix) into its colour. The draw also carries
 * unit object space normals and lit true, so the backend adds the frame's dynamic lights. Primitive and environment
 * colour fold into the vertex colours. G_SETSCISSOR becomes a per draw scissor in a 1280 by 960 design space (quarter
 * pixels of the 320 by 240 screen) that the backend scales to the surface, so it holds at any resolution.
 * A whole screen scissor means none, and an empty one draws nothing.
 *
 * It fails closed. A list that uses something it does not model (texture generation, a viewport, a combiner that
 * reads texel one or the combined colour, lighting with no lights loaded, a texture the resolver refuses) makes
 * n64c_extract_mesh return false and name the opcode, and the caller keeps drawing that list as guest GBI.
 * A G_DL call runs the callee with the caller's state and comes back, a branch does not (a room that calls its parts).
 * Nothing here has a fixed count (ruling 2143). The RSP's 32 vertex slots are the hardware's, not a limit of ours. */

/* What the render tile points at when a triangle run draws. The resolver turns it into pixels. */
typedef struct {
    uint32_t tile_w0, tile_w1;          /* G_SETTILE of the render tile */
    uint32_t size_w0, size_w1;          /* G_SETTILESIZE of the render tile, zero when never set */
    uint32_t load_w0, load_w1;          /* the G_LOADBLOCK or G_LOADTILE that filled the tile's TMEM address */
    uint32_t timg_w0;                   /* G_SETTIMG at that load: format, size and width */
    uintptr_t timg_ptr;                 /* its host pointer */
    uint32_t tlut_w0;                   /* the last G_LOADTLUT, zero when none */
    uintptr_t tlut_ptr;
} N64cExtractTex;

typedef struct {
    /* Decodes the texture to RGBA8 and registers it (R_RegisterTexture). Returns R_TEXTURE_NONE to refuse. width and
     * height are the texel size of the image the tile shows. */
    R_TextureHandle (*resolve_texture)(void *user, const N64cExtractTex *tex, uint32_t *width, uint32_t *height);
    void *user;
} N64cExtractHooks;

typedef struct {
    R_NativeDraw **draws; /* owned clones, in list order */
    size_t count;
} N64cExtractMesh;

/* Extracts the list that starts at pairs[0] and ends at its G_ENDDL or after count pairs. On false mesh holds
 * nothing and *unsupported_op, when not NULL, names the first opcode (or 0x100 for a refused texture) that stopped it. */
bool n64c_extract_mesh(const uintptr_t *pairs, size_t count, const N64cExtractHooks *hooks, N64cExtractMesh *mesh,
                       uint32_t *unsupported_op);
void n64c_extract_mesh_free(N64cExtractMesh *mesh);

#ifdef __cplusplus
}
#endif
#endif
