#ifndef COMMON_TEXTURE_REQUEST_H
#define COMMON_TEXTURE_REQUEST_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
struct ResourceHandleView;
extern s32 g_textureVariationBypassEnabled;
extern void Textload_PrepareTextureVariation(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern char s_textureText[];
/* Request the texture resource for this bank and variation. */
static __inline__ void *rw_request_texture(s32 *resource, s32 variation, s32 wait)
{
    if (g_textureVariationBypassEnabled == 0) {
        return Cache_RequestResource(0, resource[0] + variation + g_texturePaletteOverrideEnabled * 128,
                              resource[0], resource[1], 0, variation,
                              (void *)Textload_PrepareTextureVariation, s_textureText, wait);
    }
    return Cache_RequestResource(0, resource[0] - 1, resource[0], resource[1],
                          0, -1, (void *)Textload_PrepareTextureVariation, s_textureText, wait);
}

/* Request and wait for this texture resource. */
static __inline__ void **rw_request_texture_sync(s32 *resource, s32 variation)
{
    if (g_textureVariationBypassEnabled == 0) {
        return (void **)Cache_RequestResource(0, resource[0] + variation + g_texturePaletteOverrideEnabled * 128,
                              resource[0], resource[1], 0, variation,
                              (void *)Textload_PrepareTextureVariation, s_textureText, 1);
    }
    return (void **)Cache_RequestResource(0, resource[0] - 1, resource[0], resource[1],
                          0, -1, (void *)Textload_PrepareTextureVariation, s_textureText, 1);
}
#endif
