#ifndef COMMON_TEXTURE_REQUEST_H
#define COMMON_TEXTURE_REQUEST_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
struct ResourceHandleView;
extern s32 g_textureVariationBypassEnabled;
extern void Textload_PrepareTextureVariation(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern char s_textureText[];
/**
 * Requests a texture resource in a variation and a palette.
 * @param resource The address and the size of the texture.
 * @param variation The one frame to keep, or -1 for the whole texture.
 * @param palette A TEXTURE_PALETTE value.
 * @param wait Non zero to read on the caller.
 * @return The cache handle, or null while the read is on its way.
 */
static __inline__ void *rw_request_texture(const s32 *resource, s32 variation, s32 palette, s32 wait)
{
    const bool whole = g_textureVariationBypassEnabled != 0;
    const s32 kept = whole ? -1 : variation;
    const u32 shade = whole ? 0U : g_texturePaletteOverrideEnabled * 128U;
    const u32 address = (u32)resource[0];

    return Cache_RequestResource(0, Texture_PaletteCacheKey(address + (u32)kept + shade, palette), address,
                                 (u32)resource[1], 0, (uintptr_t)kept, (void *)Textload_PrepareTextureVariation,
                                 s_textureText, (u32)wait);
}
#endif
