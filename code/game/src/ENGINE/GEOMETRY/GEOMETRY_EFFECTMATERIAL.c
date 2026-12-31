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

/** One world texture the renderer holds, kept by its keys. */
typedef struct EffectKept {
    uint64_t frame_key;
    uint64_t palette_key;
    uint64_t epoch;
    uint32_t width;
    uint32_t height;
    R_TextureHandle texture;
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
 * Finds a world texture by its keys, loading its PNG and registering it on first use.
 * @param frame_key Frame key of the texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @return The kept texture. It holds until the next call.
 */
static const EffectKept *texture_of(uint64_t frame_key, uint64_t palette_key) {
    const uint64_t epoch = R_RegistryEpoch();
    for (size_t i = 0; i < s_kept_count; ++i) {
        const EffectKept *k = &s_kept[i];
        if (k->frame_key == frame_key && k->palette_key == palette_key && k->epoch == epoch)
            return k;
    }
    Pack_Image image = {0};
    const int status = Pack_TextureLoad(Geometry_ModelsVfs(), frame_key, palette_key, &image);
    if (status != MOTECH_OK)
        G_Fatal("Effect: textures/world/%016llx_%016llx.png failed with status %d", (unsigned long long)frame_key,
                (unsigned long long)palette_key, status);
    const EffectKept made = {frame_key, palette_key, epoch, image.width, image.height,
                             R_RegisterTexture(image.width, image.height, image.rgba)};
    Pack_ImageFree(&image);
    if (made.texture == R_TEXTURE_NONE)
        G_Fatal("Effect: the renderer refused texture %016llx", (unsigned long long)frame_key);
    if (s_kept_count == s_kept_capacity) {
        const size_t grown = s_kept_capacity ? s_kept_capacity * 2u : 128u;
        EffectKept *moved = realloc(s_kept, grown * sizeof *moved);
        if (moved == NULL)
            G_Fatal("Effect: out of memory for %zu textures", grown);
        s_kept = moved;
        s_kept_capacity = grown;
    }
    s_kept[s_kept_count] = made;
    return &s_kept[s_kept_count++];
}

uint32_t Effect_TextureRegister(uint64_t frame_key, uint64_t palette_key) {
    return texture_of(frame_key, palette_key)->texture;
}

/**
 * Registers the material of one imported world texture. The registry answers an equal material with one handle.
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
    const EffectKept *kept = texture_of(frame_key, palette_key);
    R_MaterialSpec def = R_MaterialDefault(kept->texture);
    def.state.sampler.wrap_u = wrap_of(wrapS);
    def.state.sampler.wrap_v = wrap_of(wrapT);
    def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        G_Fatal("Effect_MaterialTexture: the renderer refused the material of %016llx", (unsigned long long)frame_key);
    *width = kept->width;
    *height = kept->height;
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

/** An intensity texture and its material. */
typedef struct MaskKept {
    uint8_t *texels; /* a copy, since the caller may paint over its own */
    uint32_t width, height;
    uint64_t epoch;
    R_MaterialHandle material;
} MaskKept;

static MaskKept *s_masks;
static size_t s_mask_count;

/**
 * Keeps an intensity texture with its material. An effect asks for the same few in every view, and the copy tells them apart faster
 * than the registry, which reads every colour of a texture.
 * @param texels Intensity bytes, which are copied.
 * @param made The rest of the entry.
 */
static void mask_keep(const uint8_t *texels, const MaskKept *made) {
    const size_t bytes = (size_t)made->width * made->height;
    MaskKept *grown = realloc(s_masks, (s_mask_count + 1u) * sizeof *grown);
    uint8_t *copy = malloc(bytes);
    if (grown == NULL || copy == NULL)
        G_Fatal("Effect_MaterialIntensity: out of memory");
    memcpy(copy, texels, bytes);
    s_masks = grown;
    s_masks[s_mask_count] = *made;
    s_masks[s_mask_count++].texels = copy;
}

/**
 * Finds the material of an intensity texture that was registered before.
 * @param texels Intensity bytes.
 * @param width Width in texels.
 * @param height Height in texels.
 * @return The material handle, or R_MATERIAL_NONE.
 */
static R_MaterialHandle mask_find(const uint8_t *texels, uint32_t width, uint32_t height) {
    const uint64_t epoch = R_RegistryEpoch();
    for (size_t i = 0; i < s_mask_count; ++i) {
        const MaskKept *kept = &s_masks[i];
        const bool shaped = kept->width == width && kept->height == height && kept->epoch == epoch;
        if (shaped && memcmp(kept->texels, texels, (size_t)width * height) == 0)
            return kept->material;
    }
    return R_MATERIAL_NONE;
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
    const R_MaterialHandle known = mask_find(texels, width, height);
    if (known != R_MATERIAL_NONE)
        return known;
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
    mask_keep(texels, &(MaskKept){.width = width, .height = height, .epoch = R_RegistryEpoch(), .material = material});
    return material;
}
