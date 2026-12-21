#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "TYPES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

extern s32 g_texturePaletteOverrideEnabled;

extern s32 Ppdecom_UnpackResource(void *, s32);
extern s32 SetN64_GetSizedPackSection(s32 packAddress, s32 sectionIndex, s32 *sectionSizeOut);
extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);
extern s32 **Cache_AllocResourceBlock(s32, void *, s32);
extern void Cache_ReplaceResourceBlock(s32, void *, s32 **);


#if __SIZEOF_POINTER__ > 4
typedef struct {
    N64cGuestPtr handle;
    s32 reservedWord;
    u32 flags;
} Resource;
#else
#line 15
typedef struct {
    s32 **handle;
    s32 reservedWord;
    u32 flags;
} Resource;
#endif

/* Recolours the RGBA5551 frames of a resource by the global or per-resource colour mode, then rebuilds it as a three-part block holding the header, one selected entry of list 1 and one of list 2. */
void Textload_PrepareTextureVariation(s32 textureResource, Resource *handle) {
    u32 size;
    s32 rem1;
    s32 rem2;
    s32 *obj;
    s32 *list2;
    s32 *list1;
    s32 count;
    s32 mode;
    s32 i;
    s32 j;
    s32 n;
    s32 kind;
    s32 len0;
    s32 len1;
    s32 len2;
    s32 off1;
    s32 off2;
    s32 total;
    s32 **res;
    s32 *hdr;
    s32 *entry;

    if (Ppdecom_UnpackResource(handle, textureResource >= 0) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    obj = GUEST_GET(*(N64cGuestPtr *)GUEST_GET(handle->handle, void *), s32 *);
#else
#line 57
    obj = *handle->handle;
#endif
    if (*obj == 0) {
        return;
    }
    list2 = SetN64_GetPackSection(obj, 2);
    count = *list2;
    if (count != 0) {
        rem2 = textureResource % count;
    } else {
        rem2 = 0;
    }
    list1 = SetN64_GetPackSection(obj, 1);
    rem1 = textureResource % *list1;
    if (g_texturePaletteOverrideEnabled != 0) {
        mode = 4;
    } else {
        mode = handle->flags >> 30;
    }
    if (mode != 0) {
        kind = *(u8 *)SetN64_GetPackSection(obj, 0);
        if (kind < 2) if (kind >= 0) {
            for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
                u16 *data = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, list2), i, &size), u16 *);
#else
#line 70
                u16 *data = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, list2), i, &size), void *);
#endif
#line 71
                n = size >> 1;
                for (j = 0; j < n; j++) {
                    u32 r = (data[j] >> 8) & 0xF8;
                    u32 g = (data[j] >> 3) & 0xF8;
                    u32 b = (data[j] << 2) & 0xF8;
                    u32 a = data[j] & 1;
                    switch (mode) {
                    case 1:
                        data[j] = (g << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 2:
                        data[j] = (r << 8) | (r << 3) | (b >> 2) | a;
                        break;
                    case 3:
                        data[j] = (g << 8) | (g << 3) | (b >> 2) | a;
                        break;
                    case 4:
                        data[j] = (r + b + g) / 12 | a;
                        break;
                    }
                }
            }
        }
    }
    if (textureResource < 0) {
        return;
    }
    len0 = SetN64_GetPackSectionSize(obj, 0);
    len1 = SetN64_GetPackSectionSize(list1, rem1) + 16;
    if (count != 0) {
        len2 = SetN64_GetPackSectionSize(list2, rem2) + 16;
    } else {
        len2 = 8;
    }
    total = ((len0 + 7) & ~7) + 24;
    off1 = total;
    total += (len1 + 7) & ~7;
    off2 = total;
    total += (len2 + 7) & ~7;
    res = Cache_AllocResourceBlock(0, handle, total);
    if (res != 0) {
#if __SIZEOF_POINTER__ > 4
        hdr = GUEST_GET(*(N64cGuestPtr *)res, s32 *);
#else
#line 112
        hdr = *res;
#endif
        hdr[0] = 3;
        hdr[1] = 24;
        hdr[2] = off1;
        hdr[3] = off2;
        Libc_CopyBytes(SetN64_GetPackSection(hdr, 0), SetN64_GetPackSection(obj, 0), SetN64_GetPackSectionSize(obj, 0));
        entry = SetN64_GetPackSection(hdr, 1);
        entry[0] = 1;
        entry[1] = 16;
        Libc_CopyBytes(SetN64_GetPackSection(entry, 0), SetN64_GetPackSection(list1, rem1), SetN64_GetPackSectionSize(list1, rem1));
        entry = SetN64_GetPackSection(hdr, 2);
        if (count != 0) {
            entry[0] = 1;
            entry[1] = 16;
            Libc_CopyBytes(SetN64_GetPackSection(entry, 0), SetN64_GetPackSection(list2, rem2), SetN64_GetPackSectionSize(list2, rem2));
        } else {
            entry[0] = 0;
        }
    }
    Cache_ReplaceResourceBlock(0, handle, res);
}

#if !(defined(VERSION_US_REV1))
#include "COMMON/GFX.H"
#include "gbi.h"
/* Command packing uses the clean libgfxd gbi.h interface above. */

extern void Cache_MarkResourceInUse(s32 heap, void **resource);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 146
extern Gfx *g_displayListCursor;
#endif
extern int g_textureCacheResource;
extern s32 g_textureCacheFrame;
extern s32 g_textureCacheVariation;
extern s32 g_textureCacheWrapS;
extern s32 g_textureCacheWrapT;
extern Gfx g_textureTileDefaultDisplayList[16], g_textureTileWrappedDisplayList[16], g_textureTileAlternateDisplayList[19], g_textureTilePaletteDisplayList[19], g_textureTileFinishDisplayList[19];

/* Non-rev1 copy of func_80295FB4_us_rev1 (the texture state setter): the same gDP texture/TLUT load per header
   format, without rev1's two resource relocation calls before the switch. */
#if __SIZEOF_POINTER__ > 4
extern void n64c_native_material_texture(const void *pack, unsigned int frame, unsigned int palette, unsigned int wrap_s, unsigned int wrap_t);
extern void n64c_native_material_scale(unsigned int scale_s, unsigned int scale_t);
#endif
void Textload_LoadTextureFrame(s32 *output, void **resource, s32 frame, s32 secondary, s32 scaleS, s32 scaleT, s32 wrapS, s32 wrapT, s32 mode) {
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
    /* The native part draw samples this frame (shim/render/native_model.h). */
    n64c_native_material_texture(header, (unsigned int)frame, (unsigned int)secondary, (unsigned int)wrapS, (unsigned int)wrapT);
#else
#line 172
    header = *resource;
#endif
    info = SetN64_GetPackSection(header, 0);
    texture = SetN64_GetPackSection(SetN64_GetPackSection(header, 1), frame);
    entries = SetN64_GetPackSection(header, 2);
    if (*(s32 *)entries != 0) {
        palette = SetN64_GetPackSection(entries, secondary);
        paletteChanged = 0;
        if (g_textureCacheResource != (s32)resource || g_textureCacheVariation != secondary) paletteChanged = 1;
    } else {
        paletteChanged = 0;
        palette = 0;
    }
    changed = 0;
    if (g_textureCacheResource != (s32)resource || g_textureCacheFrame != frame || g_textureCacheWrapS != wrapS || g_textureCacheWrapT != wrapT) {
        changed = 1;
    }
    if (changed || paletteChanged) {
        g_textureCacheResource = (s32)resource;
        g_textureCacheFrame = frame;
        g_textureCacheVariation = secondary;
        g_textureCacheWrapS = wrapS;
        g_textureCacheWrapT = wrapT;
        maskS = 0;
        if (!(wrapS & G_TX_CLAMP)) {
            maskS = info[2];
        }
        maskT = 0;
        if (!(wrapT & G_TX_CLAMP)) {
            maskT = info[3];
        }
        switch (info[0]) {
        case 0:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#else
#line 204
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 205
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 206
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8))) - 1) / (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)))));
#else
#line 207
                gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (1)) >> (1)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8))) - 1) / (1 > ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)) ? 1 : ((1) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (1)) / 8)))));
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 208
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_8b, ((1 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 209
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_8b, ((1 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#else
#line 210
                gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 211
                gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#else
#line 214
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 215
                gDPTileSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#else
#line 216
                gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 217
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 255);
#else
#line 218
                gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 255);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 219
                gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 1:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#else
#line 224
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 225
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 226
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));
#else
#line 227
                gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 228
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 229
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#else
#line 230
                gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 231
                gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#else
#line 234
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 235
                gDPTileSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#else
#line 236
                gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 237
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 15);
#else
#line 238
                gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 15);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 239
                gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 3:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#else
#line 244
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 245
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 246
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));
#else
#line 247
                gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (3)) >> (2)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8))) - 1) / (1 > ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)) ? 1 : ((0) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (0)) / 8)))));
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 248
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 249
                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, (((1 << info[2]) >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#else
#line 250
                gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_IA16);
#else
#line 251
                gDPSetTextureLUT(g_displayListCursor++, G_TT_IA16);
#endif
            }
            if (paletteChanged) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#else
#line 254
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, palette);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 255
                gDPTileSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#else
#line 256
                gDPSetTile(g_displayListCursor++, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 257
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 15);
#else
#line 258
                gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 15);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 259
                gDPPipeSync(g_displayListCursor++);
#endif
            }
            break;
        case 2:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, 1, texture);
#else
#line 264
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 265
                gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 0, 0, G_TX_LOADTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 266
                gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8))) - 1) / (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)))));
#else
#line 267
                gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) < 2047 ? ((((1 << info[2]) * (1 << info[3]) + (0)) >> (0)) - 1) : 2047), (((1 << G_TX_DXT_FRAC) + (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8))) - 1) / (1 > ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)) ? 1 : ((4) == 0 ? ((1 << info[2]) / 16) : (((1 << info[2]) * (4)) / 8)))));
#endif
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 268
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_32b, ((2 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#else
#line 269
                gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_32b, ((2 << info[2]) + 7) >> 3, 0, G_TX_RENDERTILE, 0, wrapT, maskT, mode, wrapS, maskS, mode);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#else
#line 270
                gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, ((1 << info[2]) - 1) << 2, ((1 << info[3]) - 1) << 2);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_NONE);
#else
#line 271
                gDPSetTextureLUT(g_displayListCursor++, G_TT_NONE);
#endif
            }
            break;
        case 4:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 276
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
#else
#line 277
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
#endif
                switch (info[5]) {
                case 2:
                default:
                    list = g_textureTileAlternateDisplayList;
                    break;
                case 3:
                    list = g_textureTilePaletteDisplayList;
                    break;
                case 1:
#if __SIZEOF_POINTER__ > 4
                    gDPSetTextureDetail(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TD_SHARPEN);
#else
#line 287
                    gDPSetTextureDetail(g_displayListCursor++, G_TD_SHARPEN);
#endif
                    list = g_textureTileDefaultDisplayList;
                    if (wrapS & 1) list = g_textureTileWrappedDisplayList;
                    break;
                case 0:
#if __SIZEOF_POINTER__ > 4
                    gDPSetTextureDetail(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TD_CLAMP);
#else
#line 292
                    gDPSetTextureDetail(g_displayListCursor++, G_TD_CLAMP);
#endif
                    list = g_textureTileDefaultDisplayList;
                    if (wrapS & 1) list = g_textureTileWrappedDisplayList;
                    break;
                }
#if __SIZEOF_POINTER__ > 4
                gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), list);
#else
#line 297
                gSPDisplayList(g_displayListCursor++, list);
#endif
            }
            break;
        case 5:
            if (changed) {
#if __SIZEOF_POINTER__ > 4
                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 302
                gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, texture);
#else
#line 303
                gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, texture);
#endif
#if __SIZEOF_POINTER__ > 4
                gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_textureTileFinishDisplayList);
#else
#line 304
                gSPDisplayList(g_displayListCursor++, g_textureTileFinishDisplayList);
#endif
            }
            break;
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 309
        gDPPipeSync(g_displayListCursor++);
#endif
    }
    switch (info[0]) {
    case 4: level = 5; tile = 0; break;
    case 5: level = 6; tile = 0; break;
    default: level = 0; tile = 0; break;
    }
#if __SIZEOF_POINTER__ > 4
    n64c_native_material_scale((unsigned int)scaleS, (unsigned int)scaleT);
    gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), scaleS, scaleT, level, tile, G_ON);
#else
#line 316
    gSPTexture(g_displayListCursor++, scaleS, scaleT, level, tile, G_ON);
#endif
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_TEXTLOAD_TEXTLOAD_LOADTEXTUREFRAME_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_TEXTLOAD_TEXTLOAD_LOADTEXTUREFRAME_C.H"
#endif
#endif
/* end of guest layout checks */
