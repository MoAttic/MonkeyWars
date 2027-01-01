#ifndef RENDER_EFFECT_UV_H
#define RENDER_EFFECT_UV_H
/**
 * @module The texture coordinates of an effect vertex, as the cartridge derives them.
 *
 * A vertex record holds s and t as s10.5 texels. The game binds a texture with the u0.16 texture scale factor that
 * multiplies them (0x10000 is one, 0xFFFF is one for ribbons, a particle sends 1 << (6 + shift)), and the cartridge samples
 * the tile, whose size is the image size. The renderer wants coordinates divided by the image size.
 */
#include <stdint.h>

/**
 * Normalizes one s10.5 vertex coordinate.
 * @param coordinate The coordinate in s10.5 texels.
 * @param scale The u0.16 scale factor, 65536 is one.
 * @param size The image size in texels along the axis, at least 1.
 * @return The coordinate in image units.
 */
static inline float Effect_UvCoord(int16_t coordinate, uint32_t scale, uint32_t size) {
    return (float)coordinate / 32.0f * ((float)scale / 65536.0f) / (float)size;
}

/**
 * Turns the wrap bits of a texture tile into a renderer wrap code.
 * @param bits Bit 0 mirror, bit 1 clamp. Clamp wins because a clamped tile has no mask to mirror.
 * @return 0 repeat, 1 clamp, 2 mirror, the order of R_Wrap.
 */
static inline unsigned Effect_WrapCode(unsigned bits) {
    return (bits & 2u) ? 1u : (bits & 1u) ? 2u : 0u;
}
#endif
