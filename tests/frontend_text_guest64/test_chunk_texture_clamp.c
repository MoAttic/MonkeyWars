/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Proves Combine_DrawTextureRectangleChunks clamps every final short chunk's load size and tile lrt to the texture's
 * actual remaining rows (preventing out-of-bounds green/magenta clamp artifacts) and extends the bottom strip cleanly
 * to y1 = 221 (full 222 rows, zero bottom gap). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GFX.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "gbi.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer chunked texture path"
#endif

extern void Combine_DrawTextureRectangleChunks(s32 x0, s32 y0, s32 x1, s32 y1, f32 u0, f32 v0, f32 u1, f32 v1);

#define GUEST_BASE 0x80100000u

static struct {
    Texture tex;
    Gfx dl[1024];
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

N64cGuestPtr g_displayListCursor;
N64cGuestPtr g_combineBoundImage;
s32 g_combineBoundImagePixelType;
s32 g_combineImageChunkState;
s32 g_combineImageRequiresChunks;
f32 g_textureRectangleDerivativeScale = 1024.0f;
f32 g_textureRectangleCoordinateScales[2] = {1024.0f, 1024.0f};

static void verify_8bpp_stretch(s16 width, s16 height, s16 stride, s32 target_y1) {
    const u32 tex_base = 0x80200000u;
    const u32 tex_end = tex_base + (u32)height * (u32)stride;
    const s32 chunk = (0x800 / stride) & ~1;
    const s32 tail_rows = height % chunk ? height % chunk : chunk;
    memset(&arena, 0, sizeof arena);
    arena.tex.width = width;
    arena.tex.height = height;
    arena.tex.stride = stride;
    arena.tex.rows = height;
    arena.tex.data = tex_base;
    GUEST_SET(g_combineBoundImage, &arena.tex);
    GUEST_SET(g_displayListCursor, arena.dl);
    g_combineBoundImagePixelType = 8;
    g_combineImageRequiresChunks = 1;

    Combine_DrawTextureRectangleChunks(2, 0, 101, target_y1, 0.0f, 0.0f, 1.0f, 1.0f);

    Gfx *end = GUEST_GET(g_displayListCursor, Gfx *);
    assert(end > arena.dl);
    u32 cur_timg = 0;
    s32 cur_tile_lrt = -1;
    s32 load_count = 0;
    s32 last_lry = -1;
    s32 last_tile_lrt = -1;
    for (Gfx *cmd = arena.dl; cmd < end; ++cmd) {
        const u32 op = cmd->words.w0 >> 24;
        if (op == (u32)G_SETTIMG) {
            cur_timg = cmd->words.w1;
            assert(cur_timg >= tex_base && cur_timg < tex_end);
        } else if (op == (u32)G_SETTILESIZE) {
            cur_tile_lrt = (s32)(cmd->words.w1 & 0xFFFu);
        } else if (op == (u32)G_LOADBLOCK) {
            const u32 lrs = (cmd->words.w1 >> 12) & 0xFFFu;
            const u32 loaded_bytes = (lrs + 1u) * 2u; /* 16-bit texel loads for 8bpp */
            assert(cur_timg + loaded_bytes <= tex_end);
            ++load_count;
            last_tile_lrt = cur_tile_lrt;
        } else if (op == (u32)G_TEXRECT) {
            last_lry = (s32)(cmd->words.w0 & 0xFFFu);
            cmd += 2; /* skip G_RDPHALF_1 and G_RDPHALF_2 */
        }
    }
    assert(load_count == (height + chunk - 1) / chunk);
    assert(last_tile_lrt == (tail_rows - 1) * 4);
    assert(last_lry == (target_y1 << 2) + 4);
}

int main(void) {
    /* Case 1: 104-stride 217-row left metallic frame bar (chunk=18, 1-row tail at y=216) stretched to y=0..221 (222 rows). */
    verify_8bpp_stretch(100, 217, 104, 221);
    /* Case 2: 100-stride 217-row bar (chunk=20, 17-row tail at y=200) stretched to y=0..221 (222 rows). */
    verify_8bpp_stretch(100, 217, 100, 221);
    /* Case 3: Exact multiple of chunk (104-stride, 216 rows = 12 * 18) must not emit an out-of-bounds 13th chunk. */
    verify_8bpp_stretch(100, 216, 104, 221);
    /* Case 4: Narrow right metallic frame bar (32-stride, 209 rows) stretched to y=0..221 (222 rows). */
    verify_8bpp_stretch(26, 209, 32, 221);
    puts("chunk_texture_clamp ok");
    return 0;
}
