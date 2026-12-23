/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_MODEL_UV_H
#define INST_MODEL_UV_H
/**
 * @module The texture coordinate rules of a ROM model part, as the cartridge's own display lists run them.
 *
 * A vertex record holds s and t as s10.5 texels. The RSP multiplies them by the gSPTexture scale, a u0.16 factor where
 * 0x10000 is one, and the RDP samples the tile with the result. The game sets that scale twice for a part: the material
 * setup sends the material's width and height halves (or, for a tile sized material, 1 << (shift + 6)), then the draw of
 * the part sends the material halves again when they are not zero. The last one wins, so a nonzero halves value is the
 * scale and a zero one leaves the tile sized default, which is 1 << (shift + 6) with the shift the info byte of the
 * texture holds (a log2 size, not the size of the exported PNG). A scale of zero maps every coordinate to texel 0.
 *
 * A glTF coordinate is the texel divided by the image size, so the exporter normalizes once, here, and the renderer
 * samples with plain repeat, clamp or mirror addressing. The RDP clamps when the material says clamp (the tile mask is 0)
 * and otherwise wraps the whole tile, mirrored when the mirror bit is set. Both bits set clamps, as the mask is 0.
 */
#include <stdint.h>

#include "packaging/native/inst_glb.h"

/* The part material flag bits that pick the tile addressing and the default scale. */
enum {
    INST_UV_FLAG_TILE_SIZED = 0x10, /* the default scale is the tile size, 1 << (shift + 6) */
    INST_UV_FLAG_CLAMP = 0x20,      /* G_TX_CLAMP on both axes */
    INST_UV_FLAG_MIRROR = 0x800     /* G_TX_MIRROR on both axes */
};

/**
 * Gives the gSPTexture scale of a part.
 * @param flags The part material flag word.
 * @param material_scale The u0.16 scale halves of the material record, 0 when unset.
 * @param shift The texture info shift byte, the log2 of the tile size.
 * @return The u0.16 scale, 0 when the part has neither a material scale nor a tile sized default.
 */
static inline uint32_t inst_uv_scale(uint32_t flags, uint32_t material_scale, uint32_t shift)
{
    if (material_scale) return material_scale & 0xFFFFu;
    return (flags & INST_UV_FLAG_TILE_SIZED) && shift < 10u ? 1u << (shift + 6u) : 0u;
}

/**
 * Normalizes one s10.5 texture coordinate of a vertex.
 * @param coordinate The coordinate in s10.5 texels.
 * @param scale The u0.16 gSPTexture scale, 0x10000 for a coordinate that is already scaled.
 * @param size The tile size in texels along the axis, 0 for an untextured part.
 * @return The glTF coordinate, 0 for an untextured part or a zero scale.
 */
static inline float inst_uv_coord(int16_t coordinate, uint32_t scale, uint32_t size)
{
    if (!size) return 0.0f;
    return ((float)coordinate / 32.0f) * ((float)scale / 65536.0f) / (float)size;
}

/**
 * Picks the glTF wrap codes of a part.
 * @param flags The part material flag word.
 * @param wrap_s Receives the s wrap, an INST_GLB_ code.
 * @param wrap_t Receives the t wrap.
 */
static inline void inst_uv_wrap(uint32_t flags, uint32_t *wrap_s, uint32_t *wrap_t)
{
    const uint32_t wrap = (flags & INST_UV_FLAG_CLAMP)    ? INST_GLB_CLAMP
                          : (flags & INST_UV_FLAG_MIRROR) ? INST_GLB_MIRROR
                                                          : INST_GLB_REPEAT;
    *wrap_s = *wrap_t = wrap;
}
#endif
