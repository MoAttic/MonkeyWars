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
 * G_MOVEMEM viewport becomes a per draw viewport in the same design space (centre minus half size, a whole screen box
 * means none). Only the full depth range is modelled.
 *
 * It fails closed. A list that uses something it does not model (texture generation, a reduced depth range, a combiner that
 * reads texel one or the combined colour, lighting with no lights loaded, a texture the resolver refuses) makes
 * n64c_extract_mesh return false and name the opcode, and the caller keeps drawing that list as guest GBI.
 * A G_DL call runs the callee with the caller's state and comes back, a branch does not (a room that calls its parts).
 * Nothing here has a fixed count. The RSP's 32 vertex slots are the hardware's, not a limit of ours. */

/* The G_TEXTURE scale is 0.16 fixed point: one is this many units. */
#define N64C_EXTRACT_TEXSCALE_ONE 65536.0

/* A vertex texture coordinate as the RSP's vertex transform leaves it: times the G_TEXTURE scale in force when the vertex
 * loads, in the same s10.5 units, kept with its fraction. A G_TEXTURE that comes after the load leaves the loaded
 * coordinate as it is, so a viewmodel that loads its vertices and then changes the scale for one part draws every part
 * on the scale its vertices loaded under. */
static inline float n64c_extract_scaled_st(int16_t st, uint32_t scale)
{
    return (float)((double)st * (double)scale / N64C_EXTRACT_TEXSCALE_ONE);
}

/* The texels a tile shows along one axis before the sampler repeats. The RDP wraps a coordinate by the tile mask, so a
 * repeating or mirrored tile whose G_SETTILESIZE box is wider than 2 to the mask repeats every 2 to the mask texels: the
 * image is that period, and reading the whole box would walk past the loaded row into the next one. A box no wider than
 * the period is read whole. A clamped tile, or one with mask 0, holds its edge and shows the box. box is in texels. */
static inline uint32_t n64c_extract_tile_extent(uint32_t box, uint32_t mask, uint32_t cm)
{
    enum { CM_CLAMP = 2u };
    if (mask == 0u || (cm & CM_CLAMP) != 0u)
        return box;
    const uint32_t period = 1u << mask;
    return box < period ? box : period;
}

/* What the render tile points at when a triangle run draws. The resolver turns it into pixels. */
typedef struct {
    uint32_t tile_w0, tile_w1;          /* G_SETTILE of the render tile */
    uint32_t size_w0, size_w1;          /* G_SETTILESIZE of the render tile, zero when never set */
    uint32_t load_w0, load_w1;          /* the G_LOADBLOCK or G_LOADTILE that filled the tile's TMEM address */
    uint32_t timg_w0;                   /* G_SETTIMG at that load: format, size and width */
    uintptr_t timg_ptr;                 /* its host pointer */
    uint32_t tlut_w0;                   /* the last G_LOADTLUT, zero when none */
    uintptr_t tlut_ptr;
    uint32_t tlut_w1;                   /* its second word, the entry count minus one in bits 14 to 23 */
    uint32_t tlut_tmem;                 /* the TMEM word address its tile put the palette at */
    uint32_t other_h;                   /* the high other mode word, its bits 14 and 15 name the palette format */
    uint32_t lerp;                      /* non zero: a combiner that blends lerp_lo to lerp_hi (rgb bytes) by the texel */
    uint8_t lerp_hi[3], lerp_lo[3];     /* so the resolver bakes lo + (hi - lo) * texel into the image rgb */
} N64cExtractTex;

typedef struct {
    /* Decodes the texture to RGBA8 and registers it (R_RegisterTexture). Returns R_TEXTURE_NONE to refuse. width and
     * height are the texel size of the image the tile shows. */
    R_TextureHandle (*resolve_texture)(void *user, const N64cExtractTex *tex, uint32_t *width, uint32_t *height);
    void *user;
    /* The guest screen in pixels, the box a scissor and a viewport are measured on. 0 means 320 by 240. A scissor or
     * viewport that covers it whole is no scissor or viewport, and one that does not keeps its fraction of it, so it
     * scales to any surface. */
    uint32_t screen_width, screen_height;
    /* The engine's published sample (the previous and current tick matrices and kind) of the matrix operand a G_MTX holds,
     * keyed by the host pointer of the command's operand. False, or a sample that did not move, means the matrix is
     * fixed for the frame. NULL means no matrix moves. A draw built from moving matrices keeps their factors
     * (R_NativeInterpFactor) so the picture can be drawn at any alpha between ticks. */
    bool (*matrix_sample)(void *user, const void *matrix, R_NativeInterpFactor *out);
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

/* The ordered rewrite of a translated root. Where n64c_extract_mesh takes a whole list or none, this keeps the root as the
 * guest wrote it and swaps in native draws where it can: every triangle command the extractor models becomes a no-op, and
 * the first command of each run of them becomes a tag that draws the run's native draw in its place. Every other command
 * stays, so the guest still runs its state, matrices and loads, and a triangle the extractor refuses stays a guest
 * triangle, drawn after the native draw that came before it. The root and the lists it calls are copied first, because a
 * list is called many times with different matrices and each call is covered on its own. The originals do not change.
 * A command the extractor does not model that could change its state (an unknown opcode, a matrix it cannot follow, a
 * viewport) stops all covering for the rest of the root. A command that only draws somewhere else (a texture rectangle,
 * a fill, a new colour image) ends the open run and covering goes on. */
typedef struct {
    /* Memory for the copies. It must live as long as the rewritten root does. NULL refuses the rewrite. */
    void *(*alloc)(void *user, size_t bytes);
    /* Stores a draw and returns its id, or 0 to refuse it (its triangles then stay guest). */
    uint64_t (*submit)(void *user, const R_NativeDraw *draw);
    void *user;
    /* Optional. Called for each triangle command kept because its combiner is not modelled, with the G_SETCOMBINE words. */
    void (*combiner_refused)(void *user, uint32_t w0, uint32_t w1);
} N64cExtractRewrite;

typedef struct {
    size_t draws;     /* native draws submitted */
    size_t covered;   /* triangle commands now drawn by them */
    size_t kept;      /* triangle commands left to the guest */
    uint32_t first_kept_state; /* 0 unless a kept triangle names a reason: 0x100 texture, 0x101 shift, 0x102 state */
    bool poisoned;    /* covering stopped before the end of the root */
    uint32_t poison_op; /* the opcode that stopped it */
    uint32_t poison_w0; /* its first word, for the form of the command */
    size_t kept_detail[16]; /* kept triangles refused by state, by reason (native_extract.c triangle) */
    int16_t bad_viewport[8]; /* the first viewport (scale then translate) that was not the plain form */
    bool bad_viewport_known;
    uint32_t bad_combine_w0, bad_combine_w1; /* the first combiner word that was not modelled */
    uint32_t refusals[256]; /* every command the extractor could not follow, by opcode, also after the first */
} N64cRewriteStats;

/* Returns the rewritten root, or NULL when nothing was covered (the caller keeps the root it has). */
const uintptr_t *n64c_extract_rewrite(const uintptr_t *root, const N64cExtractHooks *hooks, const N64cExtractRewrite *rw,
                                      N64cRewriteStats *stats);

#ifdef __cplusplus
}
#endif
#endif
