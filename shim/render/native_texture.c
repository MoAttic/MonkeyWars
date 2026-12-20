/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_texture.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FMT_RGBA = 0, FMT_YUV = 1, FMT_CI = 2, FMT_IA = 3, FMT_I = 4 };
enum { OP_LOADBLOCK = 0xF3, OP_LOADTILE = 0xF4 };

static uint8_t expand5(uint32_t v)
{
    return (uint8_t)(v << 3 | v >> 2);
}

static uint8_t expand4(uint32_t v)
{
    return (uint8_t)(v << 4 | v);
}

static uint8_t expand3(uint32_t v)
{
    return (uint8_t)(v << 5 | v << 2 | v >> 1);
}

/* One texel of a row, bits wide, at texel index x of the row (big endian, as the cartridge holds it). */
static uint32_t texel_at(const uint8_t *row, uint32_t bits, uint32_t x)
{
    switch (bits) {
    case 4:
        return row[x >> 1] >> ((x & 1u) ? 0 : 4) & 0xFu;
    case 8:
        return row[x];
    case 16:
        return (uint32_t)row[x * 2u] << 8 | row[x * 2u + 1u];
    default:
        return (uint32_t)row[x * 4u] << 24 | (uint32_t)row[x * 4u + 1u] << 16 | (uint32_t)row[x * 4u + 2u] << 8 | row[x * 4u + 3u];
    }
}

static void rgba16(uint8_t *out, uint32_t v)
{
    out[0] = expand5(v >> 11 & 31u);
    out[1] = expand5(v >> 6 & 31u);
    out[2] = expand5(v >> 1 & 31u);
    out[3] = (v & 1u) ? 255 : 0;
}

static void ia16(uint8_t *out, uint32_t v)
{
    out[0] = out[1] = out[2] = (uint8_t)(v >> 8);
    out[3] = (uint8_t)v;
}

R_TextureHandle n64c_native_resolve_texture(void *user, const N64cExtractTex *t, uint32_t *width, uint32_t *height)
{
    (void)user;
    if (!t || !t->timg_ptr || !width || !height)
        return R_TEXTURE_NONE;
    const uint32_t fmt = t->tile_w0 >> 21 & 7u, siz = t->tile_w0 >> 19 & 3u, line = t->tile_w0 >> 9 & 0x1FFu;
    const uint32_t bits = 4u << siz;
    const uint32_t pal = t->tile_w1 >> 20 & 15u, masks = t->tile_w1 >> 4 & 15u, maskt = t->tile_w1 >> 14 & 15u;
    const uint32_t load_op = t->load_w0 >> 24 & 0xFFu;
    const uint32_t src_bits = 4u << (t->timg_w0 >> 19 & 3u);
    if (fmt == FMT_YUV || fmt > FMT_I || (fmt == FMT_CI && siz > 1u) || (fmt == FMT_RGBA && siz < 2u) ||
        (fmt == FMT_IA && siz == 3u) || (fmt == FMT_I && siz > 1u))
        return R_TEXTURE_NONE;
    /* The box the tile shows, in whole texels. Without a G_SETTILESIZE the masks name it. The RDP takes the tile's upper
     * left off every coordinate before it reads TMEM, so the first texel of the box is the first texel the load put in
     * TMEM, whatever uls and ult are: the extractor takes the same corner off the texture coordinates. */
    uint32_t w, h;
    if (t->size_w0 || t->size_w1) {
        const uint32_t uls = t->size_w0 >> 12 & 0xFFFu, ult = t->size_w0 & 0xFFFu;
        const uint32_t lrs = t->size_w1 >> 12 & 0xFFFu, lrt = t->size_w1 & 0xFFFu;
        if (lrs < uls || lrt < ult)
            return R_TEXTURE_NONE;
        w = n64c_extract_tile_extent(((lrs - uls) >> 2) + 1u, masks, t->tile_w1 >> 8 & 3u);
        h = n64c_extract_tile_extent(((lrt - ult) >> 2) + 1u, maskt, t->tile_w1 >> 18 & 3u);
    } else if (masks && maskt) {
        w = 1u << masks;
        h = 1u << maskt;
    } else
        return R_TEXTURE_NONE;
    /* Where the rows of the loaded image start and how far apart they are. A block load packs rows line words apart,
     * a tile load keeps the width of the image it read from. */
    size_t stride;
    size_t first_row = 0; /* the image row the load started on */
    size_t first_col;     /* the texel of the tile's own size it started on: a 4 bit tile may load through 8 or 16 bit units */
    const uint32_t load_uls = t->load_w0 >> 12 & 0xFFFu, load_ult = t->load_w0 & 0xFFFu;
    if (load_op == OP_LOADBLOCK) {
        if (!line)
            return R_TEXTURE_NONE;
        stride = (size_t)line * 8u;
        first_col = (size_t)load_uls * src_bits / bits;
    } else if (load_op == OP_LOADTILE) {
        /* The rows of a tile load are the image's: its width in the units of G_SETTIMG, rounded up to whole bytes. A 4 bit
         * tile loaded as 8 bit units names its columns in bytes, so a column is two of its texels. */
        stride = (((size_t)(t->timg_w0 & 0xFFFu) + 1u) * src_bits + 7u) / 8u;
        first_row = load_ult >> 2;
        first_col = (size_t)(load_uls >> 2) * src_bits / bits;
    } else
        return R_TEXTURE_NONE;
    const bool palette = fmt == FMT_CI;
    const uint32_t tlut_type = t->other_h >> 14 & 3u;
    const uint32_t tlut_count = (t->tlut_w1 >> 14 & 0x3FFu) + 1u;
    const uint8_t *tlut = (const uint8_t *)t->tlut_ptr;
    if (palette && (!tlut || !t->tlut_w0))
        return R_TEXTURE_NONE;
    if (w > SIZE_MAX / 4u / h)
        return R_TEXTURE_NONE;
    uint8_t *rgba = malloc((size_t)w * h * 4u);
    if (!rgba)
        return R_TEXTURE_NONE;
    const uint8_t *base = (const uint8_t *)t->timg_ptr;
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *row = base + (first_row + y) * stride;
        for (uint32_t x = 0; x < w; x++) {
            uint8_t *out = rgba + ((size_t)y * w + x) * 4u;
            const uint32_t v = texel_at(row, bits, (uint32_t)(first_col + x));
            switch (fmt) {
            case FMT_RGBA:
                if (siz == 2u)
                    rgba16(out, v);
                else {
                    out[0] = (uint8_t)(v >> 24);
                    out[1] = (uint8_t)(v >> 16);
                    out[2] = (uint8_t)(v >> 8);
                    out[3] = (uint8_t)v;
                }
                break;
            case FMT_CI: {
                /* A palette entry sits at TMEM word 256 plus its number, and the load put the palette at its own address. */
                const int64_t entry = (int64_t)(siz == 0u ? pal * 16u : 0u) + v + 256 - (int64_t)(t->tlut_tmem ? t->tlut_tmem : 256u);
                if (entry < 0 || entry >= (int64_t)tlut_count) {
                    free(rgba);
                    return R_TEXTURE_NONE;
                }
                const uint32_t pv = (uint32_t)tlut[entry * 2] << 8 | tlut[entry * 2 + 1];
                if (tlut_type == 3u)
                    ia16(out, pv);
                else
                    rgba16(out, pv);
                break;
            }
            case FMT_IA:
                if (siz == 0u) {
                    out[0] = out[1] = out[2] = expand3(v >> 1);
                    out[3] = (v & 1u) ? 255 : 0;
                } else if (siz == 1u) {
                    out[0] = out[1] = out[2] = expand4(v >> 4);
                    out[3] = expand4(v & 15u);
                } else
                    ia16(out, v);
                break;
            default: /* FMT_I: the intensity is the colour and the alpha */
                out[0] = out[1] = out[2] = out[3] = siz == 0u ? expand4(v) : (uint8_t)v;
                break;
            }
            if (t->lerp) /* (hi - lo) * texel + lo, per channel, rounded */
                for (int c = 0; c < 3; c++)
                    out[c] = (uint8_t)(((uint32_t)t->lerp_lo[c] * (255u - out[c]) + (uint32_t)t->lerp_hi[c] * out[c] + 127u) / 255u);
        }
    }
    const R_TextureHandle handle = R_RegisterTexture(w, h, rgba);
    free(rgba);
    if (handle == R_TEXTURE_NONE)
        return R_TEXTURE_NONE;
    *width = w;
    *height = h;
    return handle;
}
