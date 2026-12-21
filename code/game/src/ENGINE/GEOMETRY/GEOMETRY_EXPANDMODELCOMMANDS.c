#include "PORT/STORAGE_VIEW.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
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
extern _Bool R_CaptureModelRememberOverride(const void *expanded);
extern _Bool R_CaptureModelRemember(const void *packed, const void *expanded); /* renderer/r_model_capture.h */
extern void R_CaptureMaterialLights(const void *ambient, const void *directional);
#include "RENDER/NATIVE_MODEL.H"
extern N64cGuestPtr g_displayListCursor;
extern unsigned char g_geometryMaterialIntensityTexture[];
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
    unsigned char pixels[32 * 32];
    TextLoad_ResetTextureCache();
    for (u32 i = 0; i < sizeof pixels / 2; ++i) {
        unsigned char pair = g_geometryMaterialIntensityTexture[i];
        pixels[i * 2] = (pair >> 4) * 17;
        pixels[i * 2 + 1] = (pair & 15) * 17;
    }
    R_CaptureMaterialIntensity(pixels, 32, 32);
    R_CaptureMaterialScale(2048, 2048);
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
/* Keep expanded materials in the resource and decode triangles before replacing the packed bytes. */
void Geometry_ExpandModelCommands(s32 unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel) {
    s32 len0, len1, len3, len4, len5;
    struct CacheResourceBlockView *allocation;
    struct Pack *old;
    struct Pack *oldList;
    struct Pack *newList;
    u8 *vertices;
    s32 parts, size, count, i, offset, total;
    struct Pack *dst;
    struct Pack *srcEntry, *dstEntry;
    u32 block;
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
            struct Pack *mod_old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
            SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 1, &mod_len1);
            if (extra != 0) {
                SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 3, &mod_len3);
                SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 4, &mod_len4);
                mod_sec5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 5, &mod_len5), void *);
            }
            if (extra != 0 && mod_sec5 != 0 && mod_len5 >= 8) {
                __builtin_memcpy(&mod_bones, (const char *)mod_sec5 + 4, 4);
            }
            mod_size = Mods_ModelOverrideSize(mod_rom_key, extra, sentinel,
                                              (u32)mod_len1, (u32)mod_len3, (u32)mod_len4, (u32)mod_len5, mod_bones);
            if (mod_size != 0) {
                struct CacheResourceBlockView *mod_alloc = Cache_AllocResourceBlock(0, res, (s32)mod_size);
                if (mod_alloc != 0) {
                    void *mod_dst = GUEST_GET(mod_alloc->pack, void *);
                    mod_old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
                    mod_sec0 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 0, &mod_len0), void *);
                    mod_sec1 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 1, &mod_len1), void *);
                    if (extra != 0) {
                        mod_sec3 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 3, &mod_len3), void *);
                        mod_sec4 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 4, &mod_len4), void *);
                        mod_sec5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, mod_old), 5, &mod_len5), void *);
                    }
                    if (Mods_ModelOverrideBuild(mod_rom_key, mod_dst, mod_size, extra, sentinel,
                                                mod_sec0, (u32)mod_len0,
                                                mod_sec1, (u32)mod_len1,
                                                mod_sec3, (u32)mod_len3,
                                                mod_sec4, (u32)mod_len4,
                                                mod_sec5, (u32)mod_len5, mod_bones)) {
                        if (!R_CaptureModelRememberOverride(mod_dst)) abort();
                        Cache_ReplaceResourceBlock(0, res, mod_alloc);
                        return;
                    }
                }
            }
        }
        parts = 6;
        if (extra == 0) {
            parts = 3;
            if (sentinel != 0) parts = 4;
        }
        size = (parts * 4 + 15) & ~7;
        old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
        SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 0, &len0);
        size += len0;
        SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 1, &len1);
        size += len1;
        oldList = SetN64_GetPackSection(old, 2);
        count = oldList->count;
        size += (count * 4 + 15) & ~7;
        size += count * (16 + materialBytes);
        if (extra != 0) {
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 3, &len3);
            size += len3;
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 4, &len4);
            size += len4;
            SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 5, &len5);
            size += len5;
        }
        if (sentinel != 0) size += 8;
        allocation = Cache_AllocResourceBlock(0, res, size);
        if (allocation != 0) {
            offset = (parts * 4 + 15) & ~7;
            old = GUEST_GET(GUEST_GET(*(N64cGuestPtr *)res, struct CacheResourceBlockView *)->pack, struct Pack *);
            dst = GUEST_GET(allocation->pack, struct Pack *);
            dst->count = parts;
            dst->offsets[0] = offset;
            copySource0 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 0, &len0), void *);
            vertices = SetN64_GetPackSection(dst, 0);
            Libc_CopyBytes(vertices, copySource0, len0);
            offset += len0;
            dst->offsets[1] = offset;
            copySource1 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 1, &len1), void *);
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
                do {
                    srcEntry = SetN64_GetPackSection(oldList, i);
                    dstEntry = SetN64_GetPackSection(newList, i);
                    block = 16;
                    dstEntry->count = 1;
                    dstEntry->offsets[0] = block;
                    copySource2 = SetN64_GetPackSection(srcEntry, 0);
                    dstData = SetN64_GetPackSection(dstEntry, 0);
                    Rumble_ExpandMeshMaterial(dstData, copySource2);
                    block += materialBytes;
                    dstEntry->offsets[1] = block;
                    total += block;
                    newList->offsets[i + 1] = total;
                    i++;
                } while (i < count);
            }
            offset += total;
            dst->offsets[3] = offset;
            if (extra != 0) {
                copySource3 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 3, &len3), void *);
                dstData = SetN64_GetPackSection(dst, 3);
                Libc_CopyBytes(dstData, copySource3, len3);
                offset += len3;
                dst->offsets[4] = offset;
                copySource4 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 4, &len4), void *);
                dstData = SetN64_GetPackSection(dst, 4);
                Libc_CopyBytes(dstData, copySource4, len4);
                offset += len4;
                dst->offsets[5] = offset;
                copySource5 = GUEST_PTR(SetN64_GetSizedPackSection(GUEST_WORD(s32, old), 5, &len5), void *);
                dstData = SetN64_GetPackSection(dst, 5);
                Libc_CopyBytes(dstData, copySource5, len5);
                offset += len5;
                dst->offsets[6] = offset;
            }
            if (sentinel != 0) {
                s32 *sentinelData = SetN64_GetPackSection(dst, 3);
                offset += 8;
                sentinelData[0] = -1;
                sentinelData[1] = 0;
                dst->offsets[4] = offset;
            }
            if (!R_CaptureModelRemember(old, dst))
                abort();
        }
        Cache_ReplaceResourceBlock(0, res, allocation);
    }
}
typedef struct { s32 flagWord; char pad4[2]; u8 flags; } ModelMaterial;
s32 Geometry_ApplyMaterialLighting(void *model, void *lights, ModelMaterial *material) {
    CVector3 direction;
    CVector3 position;
    f32 matrix[4][4];
    R_CaptureMaterialLights(0, 0);
    if (g_geometryViewEffect != 0 && (material->flagWord & 0x8000)) {
        Graphu64_UnpackFixedMatrix((f32 *)matrix, model);
        Graphu64_GetMatrixTranslation((f32 *)matrix, &position);
        Graphu64_SubtractVectors(&direction, &((PlayerControllerReleaseView *)Playerai_GetFirstPlayer(&g_playerViewRenderContext))->previousPosition, &position);
        Graphu64_NormalizeVec3(&direction);
        {
            g_geometryMaterialLightDirection[0] = direction.x * g_geometryLightDirectionScale;
            g_geometryMaterialLightDirection[1] = direction.y * g_geometryLightDirectionScale;
            g_geometryMaterialLightDirection[2] = direction.z * g_geometryLightDirectionScale;
            R_CaptureMaterialLights(g_geometryMaterialLightDirection - 0x10, g_geometryMaterialLightDirection - 8);
        }
        return 1;
    }
    if (lights != 0) {
        R_CaptureMaterialLights(lights, (char *)lights + 8);
    }
    return 0;
}
#include "COMMON/GAME_SESSION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/DISPLAY.H"
extern CGameStatus g_matchRoundCounters;
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
/* Draws an actor model's parts, choosing each part by the 0x38 bits of its material byte 6: on the special
 * character 0x12 the part must equal the bits for its variant (or be a fade/bonus part whose flag is set),
 * otherwise the 0x38/0x30/0x10 groups are drawn only when the matching flag (fade, bonus, glow) is set. */
void Geometry_DrawActorModelParts(void **resource, struct Player *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    struct Pack *header;
    struct Pack *parts;
    struct Pack *part;
    MeshMaterial *material;
    s32 count;
    s32 i;
    s32 hide = 0;
    s32 bonus = 0;
    s32 glow = 0;
    CGameStatus *settings;

    settings = &g_matchRoundCounters;
    if (settings->enabled != 0) {
        AiProfile *state = GUEST_GET(owner->profile, AiProfile *);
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
    if (g_matchRoundCounters.m_bCTFOn != 0 && GUEST_GET(owner->profile, AiProfile *)->bonus == 1) {
        bonus = 1;
    }
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
    Cache_MarkResourceInUse(0, resource);
    parts = SetN64_GetPackSection(header, 2);
    count = parts->count;
    for (i = 0; i < count; i++) {
        AiProfile *state;
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        state = GUEST_GET(owner->profile, AiProfile *);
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
                    R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), part, matrix, segment ? 0u : 1u, lights != 0, textures);
                }
            }
        } else {
            u32 bits = material->mode & 0x38;
            if (bits == 0x38 && hide == 0) continue;
            if (bits == 0x30 && bonus == 0) continue;
            if (bits == 0x10 && glow == 0) continue;
            if (Geometry_SetupMaterial(material, pass) != 0) {
                R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), part, matrix, segment ? 0u : 1u, lights != 0, textures);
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
