#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/LONE/GEOMETRY_EFFECT_GEOMETRY_MODE.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/RANGENODE.H"
#include "TYPES.H"
#include "RENDER/NATIVE_MODEL.H"
extern N64cGuestPtr g_displayListCursor;
void Geometry_SetCombineMode(u32 mode) {
    if (mode > 41)
        abort();
    g_geometryPreviousModePreset = mode;
    R_CaptureMaterialCombine(mode);
}
s32 Geometry_SetModePreset(s32 tailEnum) {
    const int changed = g_geometryPreviousCombineMode != tailEnum;
    g_geometryPreviousCombineMode = tailEnum;
    switch (tailEnum) {
    case 0: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x0C1849D8, 0); } else { R_CaptureMaterialRender(0x0C184A50, 0); }
        break;
    }
    case 1: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x001049D8); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104A50); }
        break;
    }
    case 2: {
        { R_CaptureMaterialRender(0x0C184A50, 0); }
        break;
    }
    case 3: {
        { R_CaptureMaterialRender(0x0C184B50, 0); }
        break;
    }
    case 4: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104DD8); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104E50); }
        break;
    }
    case 5: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x001041F8); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x001041F0); }
        break;
    }
    case 6: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00113078); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00113078); }
        break;
    }
    case 7: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112E10); }
        break;
    }
    case 8: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112478); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112478); }
        break;
    }
    case 9: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112438); }
        break;
    }
    case 10: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112078); } else { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112230); }
        break;
    }
    case 11: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00112038); }
        break;
    }
    case 12: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x005045D8, 0); } else { R_CaptureMaterialRender(0x004045D0, 0); }
        break;
    }
    case 13: {
        { R_CaptureMaterialRender(0x00504B50, 0); }
        break;
    }
    case 14: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x005049D8, 0); } else { R_CaptureMaterialRender(0x00504A50, 0); }
        break;
    }
    case 15: {
        { R_CaptureMaterialRender(0x00504E50, 0); }
        break;
    }
    case 16: {
        { R_CaptureMaterialRender(0x00504B53, 0); }
        break;
    }
    case 17: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x00553078, 0); } else { R_CaptureMaterialRender(0x00553078, 0); }
        break;
    }
    case 18: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x00553048, 0); } else { R_CaptureMaterialRender(0x0F0A7008, 0); }
        break;
    }
    case 19: {
        { R_CaptureMaterialRender(0x00504340, 0); }
        break;
    }
    case 20: {
        { R_CaptureMaterialRender(0, 0); }
        break;
    }
    case 21: {
        { R_CaptureMaterialRender(0x00504240, 0); }
        break;
    }
    case 22: {
        { R_CaptureMaterialRender(0x0FA54040, 0); }
        break;
    }
    case 23: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104B50); }
        break;
    }
    case 24: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104E50); }
        break;
    }
    case 25: {
        { R_CaptureMaterialRender(0x0C184240, 0); }
        break;
    }
    case 26: {
        { R_CaptureMaterialRender(0x0C184340, 0); }
        break;
    }
    case 27: {
        { R_CaptureMaterialRender(0x0F0A4000, 0); }
        break;
    }
    case 28: {
        if (g_geometryAntialiasingEnabled) { R_CaptureMaterialRender(0x00507048, 0); } else { R_CaptureMaterialRender(0x00507040, 0); }
        break;
    }
    case 29: {
        { R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104F50); }
        break;
    }
    case 30: {
        { R_CaptureMaterialRender(g_geometryOpaqueRenderMode, 0x00104F50); }
        break;
    }
    default:
        abort();
    }
    return changed;
}
extern void TextLoad_ResetTextureCache(void);
extern unsigned char g_particleQuadVertices[4 * 16]; /* the shared particle quad (EFFECTCONTRIBUTION.H), as records */
extern void R_CaptureMaterialIntensity(const void *texels, unsigned int width, unsigned int height);
extern void R_CaptureMaterialZbuffer(_Bool on);
void Geometry_DrawIntensityMask(void *matrix, s32 pass, u32 alpha) {
    R_CaptureMaterialIntensity(g_materialIntensityMaskTexture, 16, 16);
    R_CaptureMaterialCombine(34);
    R_CaptureMaterialRender(pass ? 0xC8104E50u : 0xC8104B50u, 0);
    R_CaptureMaterialPrim(255, 255, 255, alpha);
    R_CaptureMaterialScale(0x8000u, 0x8000u);
    R_CaptureMaterialZbuffer(0);
    R_CaptureViewModelview(matrix);
    SubmitParticleQuad(GUEST_GET(g_displayListCursor, const void *), g_particleQuadVertices);
    R_CaptureMaterialZbuffer(1);
    g_geometryPreviousCombineMode = -1;
    g_geometryPreviousModePreset = -1;
    TextLoad_ResetTextureCache();
}
struct GeometryMaterialRecord {
    u32 flags;
    u8 pad4[3];
    u8 cachedTextureIndex;
    s32 textureResource;
    u8 padC[4];
    u8 primitiveRed;
    u8 primitiveGreen;
    u8 primitiveBlue;
    u8 primitiveAlpha;
    u8 environmentRed;
    u8 environmentGreen;
    u8 environmentBlue;
    u8 environmentAlpha;
    u16 textureMaskS;
    u16 textureMaskT;
};
extern u32 g_gameLoopFrameCount;
void *Textload_RequestTextureVariation(s32 *, s32);
void Textload_ReadTextureAnimationInfo(void *, struct Shared_AnimInfo *);
void Geometry_SetCombineMode(u32);
s32 Geometry_SetModePreset(s32);
void Cache_UnlockResource(void *, void *);
s32 Graphu64_NextRandom(void);
s32 Geometry_SetupMaterial(struct GeometryMaterialRecord *mat, s32 pass) {
    struct Shared_AnimInfo info;
    void *node;
    u32 flags;
    s32 tailEnum;
    s32 a;
    s32 b;
    s32 idx;
    u32 maskS;
    u32 maskT;
    u32 extra;
    u32 extra2;
    flags = mat->flags;
    if (g_geometryViewEffect != 0 && (flags & 0x8040) != 0x8000) {
        flags |= 2;
    }
    if ((flags & 0x100) && mat->primitiveAlpha == 0) {
        return 0;
    }
    tailEnum = -1;
    if (mat->textureResource != 0 && !(g_gameSettings.flags & 0x400) && !(g_geometryViewEffect != 0 && (flags & 0x8000))) {
        node = Textload_RequestTextureVariation(&mat->textureResource, pass);
        if (node == 0) {
            return 0;
        }
        Textload_ReadTextureAnimationInfo(node, &info);
        switch (pass) {
            case -2:
                if (info.count < 2) {
                    a = 0;
                    b = 0;
                    break;
                }
                idx = (u8)(g_gameLoopFrameCount / GUEST_GET(info.frame, struct Shared_AnimFrame *)->frameDuration);
                if (mat->cachedTextureIndex != idx) {
a = Graphu64_NextRandom() % info.count;
 if (info.variationCount != 0) { b = a; if (b >= info.variationCount) { b = 0; } } else { b = 0; }
                    mat->cachedTextureIndex = idx;
                } else {
                    a = idx % info.count;
                    b = info.variationCount ? idx % info.variationCount : 0;
                }
                break;
            case -1:
                idx = g_gameLoopFrameCount / GUEST_GET(info.frame, struct Shared_AnimFrame *)->frameDuration;
                a = idx % info.count;
                b = (info.variationCount == 0) ? 0 : idx % info.variationCount;
                break;
            default:
                a = pass % info.count;
                if (info.variationCount != 0) {
                    b = pass % info.variationCount;
                } else {
                    b = 0;
                }
                break;
        }
        if (flags & 0x10) {
            maskS = 1 << (GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftS + 6);
            maskT = 1 << (GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftT + 6);
        } else {
            maskS = mat->textureMaskS;
            maskT = mat->textureMaskT;
        }
        if (flags & 0x20) {
            extra = 2u;
            extra2 = 2u;
        } else {
            extra = 0u;
            extra2 = 0u;
        }
        if (flags & 0x800) {
            extra |= 1u;
            extra2 |= 1u;
        }
        Textload_BindMaterialFrame(node, a, b, maskS, maskT, extra, extra2);
        if (g_geometryViewEffect != 0) {
            u32 avg = (u32)(mat->primitiveRed + mat->primitiveGreen + mat->primitiveBlue) / 3;
            { R_CaptureMaterialPrim(0, 0, avg, mat->primitiveAlpha); }
        } else {
            { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
        }
        if (flags & 0x400) {
            if (g_geometryViewEffect != 0) {
                u32 avg = (u32)(mat->environmentRed + mat->environmentGreen + mat->environmentBlue) / 3;
                { R_CaptureMaterialEnv(0, 0, avg, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
            } else {
                { R_CaptureMaterialEnv(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
            }
            if (flags & 2) {
                if (!(flags & 0x1000)) {
                    Geometry_SetCombineMode(2);
                } else if (g_menuModelFillEnabled == 0) {
                    Geometry_SetCombineMode(0);
                } else {
                    Geometry_SetCombineMode(1);
                }
            } else if (!(flags & 0x1000)) {
                Geometry_SetCombineMode(4);
            } else {
                Geometry_SetCombineMode(3);
            }
            Cache_UnlockResource(0, node);
        } else if (flags & 2) {
            if (flags & 0x2000) {
                switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->materialCombineKind) {
                    case 4:
                    case 5:
                        { R_CaptureMaterialEnv(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
                        Geometry_SetCombineMode(35);
                        break;
                    default:
                        Geometry_SetCombineMode(5);
                        break;
                }
            } else if (g_menuModelFillEnabled == 0) {
                Geometry_SetCombineMode(6);
            } else {
                { R_CaptureMaterialEnv(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
                switch (g_menuModelFillEnabled) {
                    case 1:
                    case 2:
                        Geometry_SetCombineMode(7);
                        break;
                    case 3:
                        Geometry_SetCombineMode(8);
                        break;
                    case 7:
                        Geometry_SetCombineMode(9);
                        break;
                    case 4:
                    case 5:
                        Geometry_SetCombineMode(10);
                        break;
                    case 6:
                        { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
                        Geometry_SetCombineMode(11);
                        break;
                    default:
                        break;
                }
            }
            Cache_UnlockResource(0, node);
        } else {
            if (flags & 0x2000) {
                switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->materialCombineKind) {
                    case 4:
                        { R_CaptureMaterialEnv(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
                        Geometry_SetCombineMode(37);
                        break;
                    case 5:
                        { R_CaptureMaterialEnv(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
                        Geometry_SetCombineMode(36);
                        break;
                    default:
                        Geometry_SetCombineMode(12);
                        break;
                }
            } else if (g_menuModelFillEnabled == 0) {
                Geometry_SetCombineMode(13);
            } else {
                { R_CaptureMaterialEnv(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
                switch (g_menuModelFillEnabled) {
                    case 1:
                    case 2:
                        Geometry_SetCombineMode(14);
                        break;
                    case 3:
                        Geometry_SetCombineMode(15);
                        break;
                    case 7:
                        Geometry_SetCombineMode(9);
                        break;
                    case 4:
                    case 5:
                        Geometry_SetCombineMode(16);
                        break;
                    case 6:
                        { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
                        Geometry_SetCombineMode(17);
                        break;
                    default:
                        break;
                }
            }
            Cache_UnlockResource(0, node);
        }
    } else {
        if (g_primitiveColorOverrideEnabled != 0) {
            if (g_primitiveAlphaOverrideEnabled != 0) {
                { R_CaptureMaterialPrim(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, g_primitiveAlphaOverride); }
            } else {
                { R_CaptureMaterialPrim(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, mat->primitiveAlpha); }
            }
        } else if (g_primitiveAlphaOverrideEnabled != 0) {
            { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_primitiveAlphaOverride); }
        } else if (flags & 0x8000) {
            if (flags & 0x40) {
                { R_CaptureMaterialPrim(255, 0, 0, mat->primitiveAlpha); }
            } else {
                { R_CaptureMaterialPrim(255, 255, 0, mat->primitiveAlpha); }
            }
        } else {
            { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
        }
        R_CaptureMaterialUntextured();
        if (flags & 2) {
            Geometry_SetCombineMode(18);
        } else if (g_menuModelFillEnabled == 0) {
            Geometry_SetCombineMode(19);
        } else {
            { R_CaptureMaterialEnv(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
            switch (g_menuModelFillEnabled) {
                case 1:
                case 2:
                    Geometry_SetCombineMode(20);
                    break;
                case 3:
                    Geometry_SetCombineMode(21);
                    break;
                case 7:
                    Geometry_SetCombineMode(22);
                    break;
                case 4:
                case 5:
                    Geometry_SetCombineMode(23);
                    break;
                case 6:
                    { R_CaptureMaterialPrim(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
                    Geometry_SetCombineMode(17);
                    break;
                default:
                    break;
            }
        }
    }
    if ((flags & 0x100) || g_menuModelFillEnabled == 1 || g_menuModelFillEnabled == 4 || g_menuModelFillEnabled == 6) {
        if (g_menuModelFillEnabled == 0) {
            tailEnum = 3;
            if (!(flags & 0x1000)) {
                tailEnum = 1;
                if (flags & 0x200) {
                    tailEnum = 4;
                }
            }
        } else {
            tailEnum = 5;
            if (flags & 0x1000) {
                tailEnum = 3;
            }
        }
    } else if (flags & 0x80) {
        Geometry_SetModePreset(6);
    } else {
        tailEnum = 7;
        if (!(flags & 0x200)) {
            if (g_geometryTextureFilterOverride != 0) {
                tailEnum = 9;
                if (g_geometryTexturePerspectiveOverride != 0) {
                    tailEnum = 8;
                }
            } else {
                tailEnum = 11;
                if (g_geometryTexturePerspectiveOverride != 0) {
                    tailEnum = 10;
                }
            }
        }
    }
    if (tailEnum != -1) {
        Geometry_SetModePreset(tailEnum);
    }
    return 1;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_SETUPMATERIAL_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_SETUPMATERIAL_C.H"
#endif
#endif
/* end of guest layout checks */
