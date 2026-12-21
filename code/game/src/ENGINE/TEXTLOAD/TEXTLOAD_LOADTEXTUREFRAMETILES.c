#include "COMMON/GFX.H"
#include "TYPES.H"
#include "gbi.h"

#include "RENDER/NATIVE_EFFECT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/RESIDENTSTATE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern Gfx g_textureFrameDefaultDisplayList[], g_textureFrameWrappedDisplayList[], g_textureFrameAlternateDisplayList[], g_textureFramePaletteDisplayList[], g_enemyConstantWordsBlock5[];


extern void R_CaptureMaterialTexture(const void *pack, unsigned int frame, unsigned int palette, unsigned int wrap_s, unsigned int wrap_t);

void Textload_BindEffectFrame(void *resource, u32 frame, u32 scaleS, u32 scaleT, u32 wrap) {
    Cache_MarkResourceInUse(0, resource);
    const void *pack = GUEST_GET(*(GUEST_PTR_FIELD(void *) *)resource, const void *);
    if (!pack)
        abort();
    R_CaptureMaterialTexture(pack, frame, 0, wrap, wrap);
    R_CaptureMaterialScale(scaleS, scaleT);
}

#if defined(VERSION_US_REV1)
void Textload_LoadTextureFrameTiles(s32 *output, void **resource, s32 frame, s32 secondary, s32 scaleS, s32 scaleT, s32 wrapS, s32 wrapT, s32 mode) {
    s32 *texture;
    s32 *palette;
    void *header;
    void *entries;
    u8 *info;
    s32 changed;
    s32 paletteChanged;
    u8 maskS;
    u8 maskT;
    s32 level;
    s32 tile;
    Gfx *list;

    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
    /* The native part draw samples this frame (code/renderer/r_model_capture.h). */
    R_CaptureMaterialTexture(header, (unsigned int)frame, (unsigned int)secondary, (unsigned int)wrapS, (unsigned int)wrapT);
#else
#line 32
    header = *resource;
#endif
    info = SetN64_GetPackSection(header, 0);
    texture = SetN64_GetPackSection(SetN64_GetPackSection(header, 1), frame);
    entries = SetN64_GetPackSection(header, 2);
    if (*(s32 *)entries != 0) {
        palette = SetN64_GetPackSection(entries, secondary);
        paletteChanged = 0;
#if __SIZEOF_POINTER__ > 4
        if (g_textureCacheResource != GUEST_WORD(s32, resource) || g_textureFrameCacheVariation != secondary) paletteChanged = 1;
#else
#line 39
        if (g_textureCacheResource != (s32)resource || g_textureFrameCacheVariation != secondary) paletteChanged = 1;
#endif
#line 40
    } else {
        paletteChanged = 0;
        palette = 0;
    }
    changed = 0;
#if __SIZEOF_POINTER__ > 4
    if (g_textureCacheResource != GUEST_WORD(s32, resource) || g_textureFrameCacheFrame != frame || g_textureFrameCacheWrapS != wrapS || g_textureFrameCacheWrapT != wrapT) {
#else
#line 45
    if (g_textureCacheResource != (s32)resource || g_textureFrameCacheFrame != frame || g_textureFrameCacheWrapS != wrapS || g_textureFrameCacheWrapT != wrapT) {
#endif
#line 46
        changed = 1;
    }
    if (changed || paletteChanged) {
#if __SIZEOF_POINTER__ > 4
        g_textureCacheResource = GUEST_WORD(s32, resource);
#else
#line 49
        g_textureCacheResource = (s32)resource;
#endif
#line 50
        g_textureFrameCacheFrame = frame;
        g_textureFrameCacheVariation = secondary;
        g_textureFrameCacheWrapS = wrapS;
        g_textureFrameCacheWrapT = wrapT;
        maskS = 0;
        if (!(wrapS & G_TX_CLAMP)) {
            maskS = info[2];
        }
        maskT = 0;
        if (!(wrapT & G_TX_CLAMP)) {
            maskT = info[3];
        }
#if __SIZEOF_POINTER__ > 4
        TextLoad_ApplyArtsendTextureOverride(GUEST_WORD(s32, resource), &texture);
        TextLoad_ApplyArtsendPaletteOverride(GUEST_WORD(s32, resource), &palette);
#else
#line 62
        TextLoad_ApplyArtsendTextureOverride((s32)resource, &texture);
        TextLoad_ApplyArtsendPaletteOverride((s32)resource, &palette);
#endif
#line 64
        switch (info[0]) {
        case 0:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                {      gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8))) - 1) / (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)))));      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_8b, ((1 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#else
#line 67
                {      gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(g_displayListCursor++);      gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8))) - 1) / (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)))));      gDPPipeSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_8b, ((1 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 68
                gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                     gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 255);      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 71
                     gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(g_displayListCursor++);      gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 255);      gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 1:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                {      gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#else
#line 76
                {      gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(g_displayListCursor++);      gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));      gDPPipeSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 77
                gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                     gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 15);      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 80
                     gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(g_displayListCursor++);      gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 15);      gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 3:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                {      gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#else
#line 85
                {      gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(g_displayListCursor++);      gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));      gDPPipeSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_IA16);
#else
#line 86
                gDPSetTextureLUT(g_displayListCursor++, G_TT_IA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                     gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 15);      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 89
                     gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);      gDPTileSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);      gDPLoadSync(g_displayListCursor++);      gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 15);      gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 2:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                {      gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, 1, texture);      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8))) - 1) / (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)))));      gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));      gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, ((2 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#else
#line 94
                {      gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 1, texture);      gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPLoadSync(g_displayListCursor++);      gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8))) - 1) / (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)))));      gDPPipeSync(g_displayListCursor++);      gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, ((2 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);      gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2); };
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_NONE);
#else
#line 95
                gDPSetTextureLUT(g_displayListCursor++, G_TT_NONE);
#endif
            }
            break;
        case 4:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 100
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
#else
#line 101
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
#endif
                switch (info[5]) {
                case 2:
                default:
                    list = g_textureFrameAlternateDisplayList;
                    break;
                case 3:
                    list = g_textureFramePaletteDisplayList;
                    break;
                case 1:
#if __SIZEOF_POINTER__ > 4
                    gDPSetTextureDetail(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TD_SHARPEN);
#else
#line 111
                    gDPSetTextureDetail(g_displayListCursor++, G_TD_SHARPEN);
#endif
                    list = g_textureFrameDefaultDisplayList;
                    if (wrapS & 1) list = g_textureFrameWrappedDisplayList;
                    break;
                case 0:
#if __SIZEOF_POINTER__ > 4
                    gDPSetTextureDetail(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TD_CLAMP);
#else
#line 116
                    gDPSetTextureDetail(g_displayListCursor++, G_TD_CLAMP);
#endif
                    list = g_textureFrameDefaultDisplayList;
                    if (wrapS & 1) list = g_textureFrameWrappedDisplayList;
                    break;
                }
#if __SIZEOF_POINTER__ > 4
                gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), list);
#else
#line 121
                gSPDisplayList(g_displayListCursor++, list);
#endif
            }
            break;
        case 5:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 126
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, texture);
#else
#line 127
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_enemyConstantWordsBlock5);
#else
#line 128
                gSPDisplayList(g_displayListCursor++, g_enemyConstantWordsBlock5);
#endif
            }
            break;
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 133
        gDPPipeSync(g_displayListCursor++);
#endif
    }
    switch (info[0]) {
    case 4: level = 5; tile = 0; break;
    case 5: level = 6; tile = 0; break;
    default: level = 0; tile = 0; break;
    }
#if __SIZEOF_POINTER__ > 4
    R_CaptureMaterialScale((unsigned int)scaleS, (unsigned int)scaleT);
    gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), scaleS, scaleT, level, tile, G_ON);
#else
#line 140
    gSPTexture(g_displayListCursor++, scaleS, scaleT, level, tile, G_ON);
#endif
}
#endif
