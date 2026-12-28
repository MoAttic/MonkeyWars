#ifndef RENDER_EFFECT_MATERIAL_H
#define RENDER_EFFECT_MATERIAL_H
/**
 * @module Effect materials: textures read from the pack and registered with the renderer as materials.
 */
#include <stddef.h>
#include <stdint.h>

/**
 * Registers the material of one imported world texture, loading its PNG on first use. A missing image stops the game.
 * @param frame_key Frame key of the texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @param wrapS Wrap bits of s, 1 mirror, 2 clamp, 0 repeat.
 * @param wrapT Wrap bits of t, 1 mirror, 2 clamp, 0 repeat.
 * @param width Receives the image width in texels.
 * @param height Receives the image height in texels.
 * @return The material handle. Any number is a valid handle, 0 too.
 */
uint32_t Effect_MaterialTexture(uint64_t frame_key, uint64_t palette_key, unsigned int wrapS, unsigned int wrapT,
                                uint32_t *width, uint32_t *height);

/**
 * Registers one imported world texture, loading its PNG on first use. A missing image stops the
 * game.
 * @param frame_key Frame key of the texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @return The texture handle.
 */
uint32_t Effect_TextureRegister(uint64_t frame_key, uint64_t palette_key);

/**
 * Registers the material of an intensity texture, one byte per texel copied into every channel, clamped.
 * @param texels Intensity bytes, row 0 on top.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return The material handle. Any number is a valid handle, 0 too.
 */
uint32_t Effect_MaterialIntensity(const uint8_t *texels, uint32_t width, uint32_t height);

/**
 * Registers the material of an effect with no texture, which shows its vertex colours alone.
 * @return The material handle. Any number is a valid handle, 0 too.
 */
uint32_t Effect_MaterialUntextured(void);

#endif
