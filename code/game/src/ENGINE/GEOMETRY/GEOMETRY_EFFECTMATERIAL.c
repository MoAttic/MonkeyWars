/**
 * @module Effect materials over Pack_TextureLoad and the renderer registry.
 */
#include <stdlib.h>
#include <string.h>

#include "RENDER/EFFECT_MATERIAL.H"
#include "RENDER/EFFECT_UV.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_texture.h"
#include "motech/status.h"
#include "renderer/r_draw.h"

/** One texture material kept by its keys. */
typedef struct EffectKept {
    uint64_t frame_key;
    uint64_t palette_key;
    unsigned int wrapS;
    unsigned int wrapT;
    uint32_t width;
    uint32_t height;
    uint32_t material;
    uint64_t epoch;
} EffectKept;

static EffectKept *s_kept;
static size_t s_kept_count;
static size_t s_kept_capacity;

/**
 * Turns the wrap bits of a texture tile into a renderer wrap mode.
 * @param bits Bit 0 mirror, bit 1 clamp.
 * @return The R_Wrap value.
 */
static uint32_t wrap_of(unsigned int bits) {
    return Effect_WrapCode(bits);
}

_Static_assert(R_WRAP_REPEAT == 0 && R_WRAP_CLAMP == 1 && R_WRAP_MIRROR == 2, "Effect_WrapCode returns R_Wrap values");

/**
 * Registers the material of one imported world texture, loading its PNG on first use.
 * @param frame_key Frame key of the texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @param wrapS Wrap bits of s.
 * @param wrapT Wrap bits of t.
 * @param width Receives the image width in texels.
 * @param height Receives the image height in texels.
 * @return The material handle.
 */
uint32_t Effect_MaterialTexture(uint64_t frame_key, uint64_t palette_key, unsigned int wrapS, unsigned int wrapT,
                                uint32_t *width, uint32_t *height) {
    const uint64_t epoch = R_RegistryEpoch();
    for (size_t i = 0; i < s_kept_count; ++i) {
        const EffectKept *k = &s_kept[i];
        if (k->frame_key == frame_key && k->palette_key == palette_key && k->wrapS == wrapS && k->wrapT == wrapT &&
            k->epoch == epoch) {
            *width = k->width;
            *height = k->height;
            return k->material;
        }
    }
    Pack_Image image = {0};
    const int status = Pack_TextureLoad(Geometry_ModelsVfs(), frame_key, palette_key, &image);
    if (status != MOTECH_OK)
        G_Fatal("Effect_MaterialTexture: images/world/%016llx_%016llx.png failed with status %d",
                (unsigned long long)frame_key, (unsigned long long)palette_key, status);
    const R_TextureHandle texture = R_RegisterTexture(image.width, image.height, image.rgba);
    const uint32_t w = image.width, h = image.height;
    Pack_ImageFree(&image);
    if (texture == R_TEXTURE_NONE)
        G_Fatal("Effect_MaterialTexture: the renderer refused texture %016llx", (unsigned long long)frame_key);
    R_MaterialSpec def = R_MaterialDefault(texture);
    def.state.sampler.wrap_u = wrap_of(wrapS);
    def.state.sampler.wrap_v = wrap_of(wrapT);
    def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        G_Fatal("Effect_MaterialTexture: the renderer refused the material of %016llx", (unsigned long long)frame_key);
    if (s_kept_count == s_kept_capacity) {
        const size_t grown = s_kept_capacity ? s_kept_capacity * 2u : 128u;
        EffectKept *moved = realloc(s_kept, grown * sizeof *moved);
        if (moved == NULL)
            G_Fatal("Effect_MaterialTexture: out of memory");
        s_kept = moved;
        s_kept_capacity = grown;
    }
    s_kept[s_kept_count++] = (EffectKept){frame_key, palette_key, wrapS, wrapT, w, h, material, epoch};
    *width = w;
    *height = h;
    return material;
}

/**
 * Registers the material of an effect with no texture. The registry answers an equal material with one handle.
 * @return The material handle.
 */
uint32_t Effect_MaterialUntextured(void) {
    const R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        G_Fatal("Effect_MaterialUntextured: the renderer refused the material");
    return material;
}

/**
 * Registers the material of an intensity texture, one byte per texel copied into every channel, clamped.
 * @param texels Intensity bytes, row 0 on top.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return The material handle.
 */
uint32_t Effect_MaterialIntensity(const uint8_t *texels, uint32_t width, uint32_t height) {
    if (texels == NULL || width == 0 || height == 0)
        G_Fatal("Effect_MaterialIntensity: empty intensity texture");
    const size_t count = (size_t)width * height;
    uint8_t *rgba = malloc(count * 4u);
    if (rgba == NULL)
        G_Fatal("Effect_MaterialIntensity: out of memory");
    for (size_t i = 0; i < count; ++i)
        memset(rgba + i * 4u, texels[i], 4u);
    const R_TextureHandle texture = R_RegisterTexture(width, height, rgba);
    free(rgba);
    if (texture == R_TEXTURE_NONE)
        G_Fatal("Effect_MaterialIntensity: the renderer refused the texture");
    R_MaterialSpec def = R_MaterialDefault(texture);
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        G_Fatal("Effect_MaterialIntensity: the renderer refused the material");
    return material;
}
