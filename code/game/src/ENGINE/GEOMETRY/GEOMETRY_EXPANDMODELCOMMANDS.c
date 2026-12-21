#include "PORT/STORAGE_VIEW.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/FRUSTUM.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "RENDER/RUMBLE_EXPANDMESHMATERIAL.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#if __SIZEOF_POINTER__ > 4
extern _Bool n64c_native_model_remember(const void *packed, const void *expanded); /* render/native_model.h */
extern void n64c_native_material_lights(const void *ambient, const void *directional);
extern unsigned long long n64c_native_model_submit_part(const void *expanded, unsigned int part, const void *bones,
                                                        unsigned int bone_count, _Bool lit, const void *vertex_base);
extern void n64c_native_queue_draw(const void *at, unsigned long long id); /* render/native_queue.h */
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 21
extern Gfx *g_displayListCursor;
#endif

extern char g_geometryMaterialIntensityTexture;

extern u32 g_geometryEffectGeometryMode;

extern s32 Geometry_SetModePreset(s32);

s32 SetN64_GetSizedPackSection(s32 packAddress, s32 sectionIndex, s32 *sectionSizeOut);

extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32, void *, s32);

void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement);



extern s32 g_geometryViewEffect;

extern signed char g_geometryMaterialLightDirection[3];

#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char)

extern void Graphu64_UnpackFixedMatrix(f32 *matrix, void *model);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern char *Playerai_GetFirstPlayer(void *players);

extern void Graphu64_SubtractVectors(CVector3 *out, void *a, CVector3 *b);


void Geometry_SetupIntensityPass(void) {
    Gfx *cmd;

    TextLoad_ResetTextureCache();

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 57
    cmd = g_displayListCursor++;
#endif
    gDPSetTextureImage(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 1, GUEST_SYMBOL_VALUE(g_geometryMaterialIntensityTexture));
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 59
    cmd = g_displayListCursor++;
#endif
    gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 5, 0, G_TX_WRAP, 5, 0);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 61
    cmd = g_displayListCursor++;
#endif
    gDPLoadSync(cmd);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 63
    cmd = g_displayListCursor++;
#endif
    gDPLoadBlock(cmd, G_TX_LOADTILE, 0, 0, 255, 1024);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 65
    cmd = g_displayListCursor++;
#endif
    gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 67
    cmd = g_displayListCursor++;
#endif
    gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_4b, 2, 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 5, 0, G_TX_WRAP, 5, 0);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 69
    cmd = g_displayListCursor++;
#endif
    gDPSetTileSize(cmd, G_TX_RENDERTILE, 0, 0, 124, 124);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 71
    cmd = g_displayListCursor++;
#endif
    gSPTexture(cmd, 2048, 2048, 0, 0, G_ON);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 73
    cmd = g_displayListCursor++;
#endif
    gDPSetTextureLUT(cmd, G_TT_NONE);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 75
    cmd = g_displayListCursor++;
#endif
    gSPGeometryMode(cmd, 0, g_geometryEffectGeometryMode | 0x00260404);

    Geometry_SetModePreset(29);
}

extern u32 Mods_ModelOverrideSize(u32 rom_offset, s32 extra, s32 sentinel,
                                  u32 len1, u32 len3, u32 len4, u32 len5, u32 bone_count);
extern s32 Mods_ModelOverrideBuild(u32 rom_offset, void *dst, u32 dst_size,
                                   s32 extra, s32 sentinel,
                                   const void *old_sec0, u32 old_len0,
                                   const void *sec1, u32 len1,
                                   const void *sec3, u32 len3,
                                   const void *sec4, u32 len4,
                                   const void *sec5, u32 len5, u32 bone_count);
#line 136
/* Expand packed geometry commands into display lists while rebuilding resource offsets. */
void Geometry_ExpandModelCommands(s32 unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel) {
    s32 len0, len1, len3, len4, len5;
    struct CacheResourceBlockView *allocation;
    struct Pack *old;
    struct Pack *oldList;
    struct Pack *newList;
    u8 *vertices;
    u8 *vertexData;
    s32 vertexCount;
    s32 parts, size, count, i, commandSize, offset, total;
    struct Pack *dst;
    struct Pack *srcEntry, *dstEntry;
    u8 *input;
    Gfx *output;
    s32 tag;
    u32 value, a, b, c, n, block;
    s32 b2, c2;
    s32 vertexSlot, vertexOffset;
    const u32 vertexSegment = 0x02000000;
    const u32 matrixSegment = 0x01000000;
    s32 l, q, r;
    /* Expanded material records have the same size in both passes. */
    s32 materialBytes = 32;
    void *dstData;
    void *copySource4, *copySource5, *copySource3, *copySource2, *copySource1, *copySource0;
    if (Ppdecom_UnpackResource(res, 1) != 0) {
        {
            u32 mod_rom_key = 0;
            s32 mod_len0 = 0, mod_len1 = 0, mod_len3 = 0, mod_len4 = 0, mod_len5 = 0;
            void *mod_sec0 = 0, *mod_sec1 = 0, *mod_sec3 = 0, *mod_sec4 = 0, *mod_sec5 = 0;
            u32 mod_bones = 0;
            u32 mod_size;
            __builtin_memcpy(&mod_rom_key, (const char *)res + 8, 4);
#if __SIZEOF_POINTER__ > 4
            struct Pack *mod_old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
            SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 1, &mod_len1);
            if (extra != 0) {
                SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 3, &mod_len3);
                SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 4, &mod_len4);
                mod_sec5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 5, &mod_len5), void *);
            }
#else
            struct Pack *mod_old = (*res)->pack;
            SetN64_GetSizedPackSection((s32)mod_old, 1, &mod_len1);
            if (extra != 0) {
                SetN64_GetSizedPackSection((s32)mod_old, 3, &mod_len3);
                SetN64_GetSizedPackSection((s32)mod_old, 4, &mod_len4);
                mod_sec5 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 5, &mod_len5);
            }
#endif
            if (extra != 0 && mod_sec5 != 0 && mod_len5 >= 8) {
                __builtin_memcpy(&mod_bones, (const char *)mod_sec5 + 4, 4);
            }
            mod_size = Mods_ModelOverrideSize(mod_rom_key, extra, sentinel,
                                              (u32)mod_len1, (u32)mod_len3, (u32)mod_len4, (u32)mod_len5, mod_bones);
            if (mod_size != 0) {
                struct CacheResourceBlockView *mod_alloc = Cache_AllocResourceBlock(0, res, (s32)mod_size);
                if (mod_alloc != 0) {
#if __SIZEOF_POINTER__ > 4
                    void *mod_dst = GUEST_GET(mod_alloc->pack, void *);
                    mod_old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
                    mod_sec0 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 0, &mod_len0), void *);
                    mod_sec1 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 1, &mod_len1), void *);
                    if (extra != 0) {
                        mod_sec3 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 3, &mod_len3), void *);
                        mod_sec4 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 4, &mod_len4), void *);
                        mod_sec5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 5, &mod_len5), void *);
                    }
#else
                    void *mod_dst = mod_alloc->pack;
                    mod_old = (*res)->pack;
                    mod_sec0 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 0, &mod_len0);
                    mod_sec1 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 1, &mod_len1);
                    if (extra != 0) {
                        mod_sec3 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 3, &mod_len3);
                        mod_sec4 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 4, &mod_len4);
                        mod_sec5 = (void *)SetN64_GetSizedPackSection((s32)mod_old, 5, &mod_len5);
                    }
#endif
                    if (Mods_ModelOverrideBuild(mod_rom_key, mod_dst, mod_size, extra, sentinel,
                                                mod_sec0, (u32)mod_len0,
                                                mod_sec1, (u32)mod_len1,
                                                mod_sec3, (u32)mod_len3,
                                                mod_sec4, (u32)mod_len4,
                                                mod_sec5, (u32)mod_len5, mod_bones)) {
                        Cache_ReplaceResourceBlock(0, res, mod_alloc);
                        return;
                    }
                }
            }
        }
#line 163
        parts = 6;
        if (extra == 0) {
            parts = 3;
            if (sentinel != 0) parts = 4;
        }
        size = (parts * 4 + 15) & ~7;
#if __SIZEOF_POINTER__ > 4
        old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
#else
#line 114
        old = (*res)->pack;
#endif
#line 115
#if __SIZEOF_POINTER__ > 4
        SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 0, &len0);
        size += len0;
        SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 1, &len1);
#else
#line 115
        SetN64_GetSizedPackSection(GUEST_WORD(int, old), 0, &len0);
        size += len0;
        SetN64_GetSizedPackSection(GUEST_WORD(int, old), 1, &len1);
#endif
#line 118
        size += len1;
        oldList = SetN64_GetPackSection(old, 2);
        count = oldList->count;
        i = 0;
        size += (count * 4 + 15) & ~7;
        if (count > 0) do {
            srcEntry = SetN64_GetPackSection(oldList, i);
            size += 16;
            size += materialBytes;
            input = SetN64_GetPackSection(srcEntry, 1);
            {
                s32 countTag;
                commandSize = 0;
                while ((countTag = *input) != 0) {

                    if (countTag & 0x80) {
                        input += 2;
                        commandSize += 8;
                        if (*input & 0x80) input += 2;
                    } else {
                        countTag &= 0x60;
                        switch (countTag) {
                        case 32: input += 2; commandSize += 8; break;
                        case 64: input += 2; commandSize += 8; break;
                        case 96: input += 5; commandSize += 8; break;
                        }
                    }
                }
                size += (commandSize + 15) & ~7;
            }
            i++;
        } while (i < count);
        if (extra != 0) {
#if __SIZEOF_POINTER__ > 4
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 3, &len3);
            size += len3;
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 4, &len4);
            size += len4;
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 5, &len5);
#else
#line 151
            SetN64_GetSizedPackSection(GUEST_WORD(int, old), 3, &len3);
            size += len3;
            SetN64_GetSizedPackSection(GUEST_WORD(int, old), 4, &len4);
            size += len4;
            SetN64_GetSizedPackSection(GUEST_WORD(int, old), 5, &len5);
#endif
#line 156
            size += len5;
        }
        if (sentinel != 0) size += 8;
        allocation = Cache_AllocResourceBlock(0, res, size);
        if (allocation != 0) {
            offset = (parts * 4 + 15) & ~7;
#if __SIZEOF_POINTER__ > 4
            old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
#else
#line 162
            old = (*res)->pack;
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
            dst = GUEST_GET(allocation->pack, struct Pack *);
#else
#line 163
            dst = allocation->pack;
#endif
#line 164
            dst->count = parts;
            dst->offsets[0] = offset;
#if __SIZEOF_POINTER__ > 4
            copySource0 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 0, &len0), void *);
#else
#line 166
            copySource0 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, old), 0, &len0), void *);
#endif
#line 167
            vertexCount = 0;
            vertices = SetN64_GetPackSection(dst, 0);
            Libc_CopyBytes(vertices, copySource0, len0);
            offset += len0;
            dst->offsets[1] = offset;
#if __SIZEOF_POINTER__ > 4
            copySource1 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 1, &len1), void *);
#else
#line 172
            copySource1 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, old), 1, &len1), void *);
#endif
#line 173
            dstData = SetN64_GetPackSection(dst, 1);
            Libc_CopyBytes(dstData, copySource1, len1);
            offset += len1;
            dst->offsets[2] = offset;
            oldList = SetN64_GetPackSection(old, 2);
            newList = SetN64_GetPackSection(dst, 2);
            count = oldList->count;
            i = 0;
            newList->count = count;
            total = (count * 4 + 15) & ~7;
            newList->offsets[0] = total;
            if (count > 0) {
                vertexData = vertices + 8;
                do {
                    srcEntry = SetN64_GetPackSection(oldList, i);
                    dstEntry = SetN64_GetPackSection(newList, i);
                    block = (srcEntry->count * 4 + 15) & ~7;
                    dstEntry->count = srcEntry->count;
                    dstEntry->offsets[0] = block;
                    copySource2 = SetN64_GetPackSection(srcEntry, 0);
                    dstData = SetN64_GetPackSection(dstEntry, 0);
                    Rumble_ExpandMeshMaterial(dstData, copySource2);
                    block += materialBytes;
                    dstEntry->offsets[1] = block;
                    input = SetN64_GetPackSection(srcEntry, 1);
                    output = SetN64_GetPackSection(dstEntry, 1);
                    if ((tag = *input) != 0) {
                        do {
                            commandSize = tag & 0x60;
                            if (tag & 0x80) {
                                value = *input++ << 8;
                                value |= *input++;
                                a = (s32)value >> 10 & 0x1F;
                                b = (s32)value >> 5 & 0x1F;
                                c = value & 0x1F;
                                if (*input & 0x80) {
                                    {
                                        s32 hi = *input++;
                                        s32 lo = *input++;
                                        value = hi << 8;
                                        value |= lo;
                                        commandSize = (s32)value >> 10 & 31;
                                        b2 = (s32)value >> 5 & 31;
                                        c2 = value & 31;
                                        gSP2Triangles(output++, a, b, c, 0, commandSize, b2, c2, 0);
                                    }
                                } else {
                                    gSP1Triangle(output++, a, b, c, 0);
                                }
                            } else {
                                switch (commandSize) {
                                case 32:
                                    value = *input++ << 8;
                                    value |= *input++;
                                    vertexSlot = (s32)value >> 5 & 31;
                                    n = value & 0x1F;
                                    if (n == 0) n = 32;
                                    vertexOffset = vertexCount;
                                    /* Segment 2 holds vertex data, following its eight-byte header. */
                                    gSPVertex(output++, (vertexData + vertexOffset * 16 - vertices) + vertexSegment, n, vertexSlot);
                                    vertexCount += n;
                                    break;
                                case 64:
                                    input++;
                                    {
                                        s32 matrixIndex = *input++;
                                        /* Segment 1 holds 64-byte matrices. */
                                        gSPMatrix(output++, matrixSegment + matrixIndex * 64,
                                                  G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
                                    }
                                    break;
                                case 96:
                                    vertexSlot = tag & 31;
                                    input++;
                                    value = *input++;
                                    l = *input++;
                                    q = *input++;
                                    r = *input++;
                                    value <<= 24;
                                    value |= l << 16;
                                    value |= q << 8;
                                    value |= r;
                                    gSPModifyVertex(output++, vertexSlot, G_MWO_POINT_ST, value);
                                    break;
                                }
                            }
                            tag = *input;
                        } while (tag != 0);
                    }
                    gSPEndDisplayList(output++);
                    dstData = SetN64_GetPackSection(dstEntry, 1);
                    commandSize = (u8 *)output - (u8 *)dstData;
                    block += (commandSize + 7) & ~7;
                    total += block;
                    dstEntry->offsets[2] = block;
                    newList->offsets[i + 1] = total;
                    i++;
                } while (i < count);
            }
            offset += total;
            dst->offsets[3] = offset;
            if (extra != 0) {
#if __SIZEOF_POINTER__ > 4
                copySource3 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 3, &len3), void *);
#else
#line 275
                copySource3 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, old), 3, &len3), void *);
#endif
#line 276
                dstData = SetN64_GetPackSection(dst, 3);
                Libc_CopyBytes(dstData, copySource3, len3);
                offset += len3;
                dst->offsets[4] = offset;
#if __SIZEOF_POINTER__ > 4
                copySource4 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 4, &len4), void *);
#else
#line 280
                copySource4 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, old), 4, &len4), void *);
#endif
#line 281
                dstData = SetN64_GetPackSection(dst, 4);
                Libc_CopyBytes(dstData, copySource4, len4);
                offset += len4;
                dst->offsets[5] = offset;
#if __SIZEOF_POINTER__ > 4
                copySource5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 5, &len5), void *);
#else
#line 285
                copySource5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(int, old), 5, &len5), void *);
#endif
#line 286
                dstData = SetN64_GetPackSection(dst, 5);
                Libc_CopyBytes(dstData, copySource5, len5);
                offset += len5;
                dst->offsets[6] = offset;
            }
            if (sentinel != 0) {
                Gfx *sentinelData = SetN64_GetPackSection(dst, 3);
                offset += 8;
                sentinelData->words.w0 = -1;
                sentinelData->words.w1 = 0;
                dst->offsets[4] = offset;
            }
#if __SIZEOF_POINTER__ > 4
            /* The native mesh of the model, decoded from the packed commands while they are still here
             * (render/native_model.h): the draws find it by the expanded pack. */
            n64c_native_model_remember(old, dst);
#endif
        }
        Cache_ReplaceResourceBlock(0, res, allocation);
    }
}

typedef struct { s32 flagWord; char pad4[2]; u8 flags; } ModelMaterial;

s32 Geometry_ApplyMaterialLighting(void *model, void *lights, ModelMaterial *material) {
    CVector3 direction;
    CVector3 position;
    f32 matrix[4][4];
#if __SIZEOF_POINTER__ > 4
    n64c_native_material_lights(0, 0);
#endif

    if (g_geometryViewEffect != 0 && (material->flagWord & 0x8000)) {
        Graphu64_UnpackFixedMatrix((f32 *)matrix, model);
        Graphu64_GetMatrixTranslation((f32 *)matrix, &position);
        Graphu64_SubtractVectors(&direction, &((PlayerControllerReleaseView *)Playerai_GetFirstPlayer(&g_playerViewRenderContext))->previousPosition, &position);
        Graphu64_NormalizeVec3(&direction);
        {
            Gfx *cmd;
            Gfx *light;
            Gfx *ambient;

            g_geometryMaterialLightDirection[0] = direction.x * g_geometryLightDirectionScale;
            g_geometryMaterialLightDirection[1] = direction.y * g_geometryLightDirectionScale;
            g_geometryMaterialLightDirection[2] = direction.z * g_geometryLightDirectionScale;
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 323
            cmd = g_displayListCursor++;
#endif
            gSPMoveWord(cmd, G_MW_NUMLIGHT, 0, 0x18);
#if __SIZEOF_POINTER__ > 4
            n64c_native_material_lights(g_geometryMaterialLightDirection - 0x10, g_geometryMaterialLightDirection - 8);
            gSPMoveMem(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MV_LIGHT, 48, 16, GUEST_WORD(unsigned int, (g_geometryMaterialLightDirection - 8)));
            gSPMoveMem(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MV_LIGHT, 72, 16, GUEST_WORD(unsigned int, (g_geometryMaterialLightDirection - 0x10)));
#else
#line 325
            gSPMoveMem(g_displayListCursor++, G_MV_LIGHT, 48, 16, (unsigned int)(g_geometryMaterialLightDirection - 8));
            gSPMoveMem(g_displayListCursor++, G_MV_LIGHT, 72, 16, (unsigned int)(g_geometryMaterialLightDirection - 0x10));
#endif
#line 327
        }
        return 1;
    }
    if (lights != 0) {
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_NUMLIGHT, 0, 0x18);
#else
#line 331
        gSPMoveWord(g_displayListCursor++, G_MW_NUMLIGHT, 0, 0x18);
#endif
#if __SIZEOF_POINTER__ > 4
        n64c_native_material_lights(lights, (char *)lights + 8);
        gSPMoveMem(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MV_LIGHT, 48, 16, GUEST_WORD(unsigned int, ((char *)lights + 8)));
        gSPMoveMem(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MV_LIGHT, 72, 16, GUEST_WORD(unsigned int, lights));
#else
#line 332
        gSPMoveMem(g_displayListCursor++, G_MV_LIGHT, 48, 16, (unsigned int)((char *)lights + 8));
        gSPMoveMem(g_displayListCursor++, G_MV_LIGHT, 72, 16, (unsigned int)lights);
#endif
#line 334
    }
    return 0;
}

#include "COMMON/GAME_SESSION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/DISPLAY.H"
extern u32 g_displayListCapacityUsRev1;
extern CGameStatus g_matchRoundCounters;
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
/* Draws an actor model's parts, choosing each part by the 0x38 bits of its material byte 6: on the special
 * character 0x12 the part must equal the bits for its variant (or be a fade/bonus part whose flag is set),
 * otherwise the 0x38/0x30/0x10 groups are drawn only when the matching flag (fade, bonus, glow) is set. */
#if __SIZEOF_POINTER__ > 4
/* Draws one part of an actor model natively at its place in the list (render/native_model.h), posed by the segment's
 * matrix array or the one loaded matrix, or writes the part's display list call when the native path cannot draw it:
 * a lit part with no lights loaded, a material or view it does not model. */
static void Geometry_DrawActorPart(struct Pack *header, s32 part, void *matrix, s32 segment, void *lights,
                                   void *textures, void *list) {
    /* textures, when set, is the vertex buffer segment 2 names in place of the model's own */
    unsigned long long id =
        n64c_native_model_submit_part(header, (unsigned int)part, matrix, segment != 0 ? 0u : 1u, lights != 0, textures);
    if (id != 0) {
        n64c_native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), id);
        return;
    }
    gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), list);
}
#endif

void Geometry_DrawActorModelParts(void **resource, struct Player *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    struct Pack *header;
    void *base;
    struct Pack *parts;
    struct Pack *part;
    MeshMaterial *material;
    s32 count;
    s32 i;
    s32 hide = 0;
    s32 bonus = 0;
    s32 glow = 0;
    CGameStatus *settings;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 362
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 363
        return;
    }
    settings = &g_matchRoundCounters;
    if (settings->enabled != 0) {
#if __SIZEOF_POINTER__ > 4
        AiProfile *state = GUEST_GET(owner->profile, AiProfile *);
#else
#line 367
        AiProfile *state = owner->profile;
#endif
#line 368
        if (state->character == 11 && state->enabled != 0) {
            hide = 0 < settings->m_nBastilleShield;
        }
    }
    if (owner->reactionFlags & 0x8000) {
        hide = 1;
    }
    if (0.0f < owner->glow) {
        glow = 1;
    }
#if __SIZEOF_POINTER__ > 4
    if (g_matchRoundCounters.m_bCTFOn != 0 && GUEST_GET(owner->profile, AiProfile *)->bonus == 1) {
#else
#line 378
    if (g_matchRoundCounters.m_bCTFOn != 0 && owner->profile->bonus == 1) {
#endif
#line 379
        bonus = 1;
    }
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 472
    header = *resource;
#endif
    Cache_MarkResourceInUse(0, resource);
    if (segment != 0) {
#if __SIZEOF_POINTER__ > 4
        gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix);
#else
#line 384
        gSPSegment(g_displayListCursor++, 1, matrix);
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD);
#else
#line 386
        gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD);
#endif
    }
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 392
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 393
    parts = SetN64_GetPackSection(header, 2);
    count = parts->count;
    for (i = 0; i < count; i++) {
        AiProfile *state;
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(owner->profile, AiProfile *);
#else
#line 402
        state = owner->profile;
#endif
#line 403
        if (state->character == 18 && (g_matchRoundCounters.m_bFragTagOn == 0 || state->bonus == 0)) {
            u32 bits;
            u32 wanted;
            if (state->variant == 0) {
                wanted = 40;
            } else if (state->variant == 1) {
                wanted = 32;
            } else {
                wanted = 24;
            }
            bits = material->mode & 0x38;
            if (bits == wanted || (bits == 0x38 && hide != 0) || (bits == 0x30 && bonus != 0)) {
                if (Geometry_SetupMaterial(material, pass) != 0) {
                    void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                    Geometry_DrawActorPart(header, i, matrix, segment, lights, textures, list);
#else
#line 417
                    gSPDisplayList(g_displayListCursor++, list);
#endif
                }
            }
        } else {
            u32 bits = material->mode & 0x38;
            if (bits == 0x38 && hide == 0) continue;
            if (bits == 0x30 && bonus == 0) continue;
            if (bits == 0x10 && glow == 0) continue;
            if (Geometry_SetupMaterial(material, pass) != 0) {
                void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                Geometry_DrawActorPart(header, i, matrix, segment, lights, textures, list);
#else
#line 427
                gSPDisplayList(g_displayListCursor++, list);
#endif
            }
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_EXPANDMODELCOMMANDS_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_EXPANDMODELCOMMANDS_C.H"
#endif
#endif
/* end of guest layout checks */
