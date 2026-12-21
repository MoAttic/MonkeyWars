#include "PORT/STORAGE_VIEW.H"
extern int Geometry_ApplyMaterialLighting(void *, void *, void *);
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MODEL_RENDER.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "abi.h"
#include "gbi.h"
#include "TYPES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

#if __SIZEOF_POINTER__ > 4
/* The effect parts as native part draws (render/native_model.h, render/native_queue.h). */
extern unsigned long long native_model_submit_list(const void *list, const void *bones, unsigned int bone_count,
                                                   _Bool lit, const void *vertex_base);
extern void native_queue_draw(const void *at, unsigned long long id);
extern void native_material_render(unsigned int c1, unsigned int c2);
extern void native_material_lights(const void *ambient, const void *directional);
#endif
/* Draws every part of a model resource with the shared material g_tintedModelSharedMaterial when the frame's command buffer still has 3000 commands free and Geometry_SetupMaterial accepts the material: sets the render mode, selects blend 2 through Geometry_SetCombineMode_GeometryDrawcharactereffectparts, loads the model matrix (or sets it as segment 1), loads an optional two-light block, registers the resource, sets segment 2 to the given texture base or the model's own and emits each part's display list. Adapted from Geometry_DrawWithMaterialOverride with the render mode, blend and light commands added and the per-part lighting call removed. */




#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 19
extern Gfx *g_displayListCursor;
#endif
#include "COMMON/DISPLAY.H"
extern unsigned char g_tintedModelSharedMaterial[];
#define g_tintedModelSharedMaterial STORAGE_VIEW(g_tintedModelSharedMaterial, char)
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
extern void Geometry_SetCombineMode(u32 mode);

void Geometry_DrawSharedMaterialModel(void **resource, s32 matrix, s32 segment, s32 lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    s32 count;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 34
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 35
        return;
    }
    if (Geometry_SetupMaterial(&g_tintedModelSharedMaterial, pass) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    { native_material_render(0x0C184F50, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184F50, 0); }
#else
#line 40
    gDPSetRenderMode(g_displayListCursor++, 0x0C184F50, 0);
#endif
    Geometry_SetCombineMode(2);
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 42
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    if (lights != 0) {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 44
        Gfx *cmd = g_displayListCursor++;
#endif
        gSPMoveWord(cmd, G_MW_NUMLIGHT, 0, 0x18);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 46
        cmd = g_displayListCursor++;
#endif
        gSPMoveMem(cmd, G_MV_LIGHT, 48, 16, lights + 8);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 48
        cmd = g_displayListCursor++;
#endif
        gSPMoveMem(cmd, G_MV_LIGHT, 72, 16, lights);
#if __SIZEOF_POINTER__ > 4
        native_material_lights(GUEST_PTR((u32)lights, void *), GUEST_PTR((u32)lights + 8, void *));
#endif
    }
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 53
    header = *resource;
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 57
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 58
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        SetN64_GetPackSection(part, 0);
        {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 67
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, GUEST_PTR((u32)matrix, void *), segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 68
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 69
        }
    }
}

/* Draws every part of a model resource with the shared material g_geometryOverrideMaterial when the frame's command buffer still has 3000 commands free and Geometry_SetupMaterial accepts the material: prepares through XPlus_NextRandomInteger, flags the material 0x20 and sets g_menuModelFillEnabled, sets the render mode, loads the model matrix (or sets it as segment 1), loads an optional two-light block, registers the resource, sets segment 2 to the given texture base or the model's own and emits each part's display list, skipping parts whose material blend bits are all set unless the owner's 0x122C flag 0x400 is set. Adapted from Geometry_DrawSharedMaterialModel with the preparation and flag stores added, the blend call removed and the per-part owner test added. */




#include "COMMON/DISPLAY.H"

extern s32 XPlus_NextRandomInteger(void);






void Geometry_DrawOwnerFilteredPass(void **resource, void *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;
    s32 *shared;
    Gfx **start;
    u32 used;

    XPlus_NextRandomInteger();
#if __SIZEOF_POINTER__ > 4
    start = &GUEST_GET(g_gameSession.ring.current, Frame *)->commands;
#else
#line 100
    start = &g_gameSession.ring.current->commands;
#endif
#line 101
    shared = &g_geometryOverrideMaterial;
    *shared |= 0x20;
#if __SIZEOF_POINTER__ > 4
    used = GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - GUEST_GET_WORD(*(N64cGuestPtr *)start);
#else
#line 103
    used = (u32)g_displayListCursor - (u32)*start;
#endif
#line 104
    g_menuModelFillEnabled = 1;
    if (g_displayListCapacityUsRev1 - used / sizeof(Gfx) < 3000) {
        return;
    }
    if (Geometry_SetupMaterial(shared, pass) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    { native_material_render(0x0C184DD8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184DD8, 0); }
#else
#line 111
    gDPSetRenderMode(g_displayListCursor++, 0x0C184DD8, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 112
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    if (lights != 0) {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 114
        Gfx *cmd = g_displayListCursor++;
#endif
        gSPMoveWord(cmd, G_MW_NUMLIGHT, 0, 0x18);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 116
        cmd = g_displayListCursor++;
#endif
        gSPMoveMem(cmd, G_MV_LIGHT, 48, 16, lights->diffuse);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 118
        cmd = g_displayListCursor++;
#endif
        gSPMoveMem(cmd, G_MV_LIGHT, 72, 16, lights);
#if __SIZEOF_POINTER__ > 4
        native_material_lights(lights, lights->diffuse);
#endif
    }
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 123
    header = *resource;
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 127
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 128
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if ((((Material *)material)->flags & 0x38) != 0x38 || (((PlayerDamageFlagsView *)(owner))->flags & 0x400)) {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 137
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 138
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 139
        }
    }
}

#include "COMMON/AIPROFILE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
extern f32 g_geometryDefaultTintColor, g_geometryDefaultTintAlpha;
extern CGameStatus g_matchRoundCounters;
/* Draws a character model's parts with the shared material g_tintedModelSharedMaterial, choosing each part by the 0x38 bits of
 * its material byte 6: on the special state 0x12 the part must equal the bits for the variant at 0x81, otherwise
 * the 0x38/0x30/0x10 groups are drawn only when the matching flag (fade, bonus, glow) was computed first. */
void Geometry_DrawCharacterEffectParts(void **resource, struct Player *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    MeshMaterial *material;
    s32 count;
    s32 i;
    s32 hide = 0;
    s32 bonus = 0;
    s32 glow = 0;
    s32 flags;
    MeshMaterial *shared;
    CGameStatus *settings;

    if (matrix == 0) {
        return;
    }
    settings = &g_matchRoundCounters;
    if (settings->enabled != 0) {
#if __SIZEOF_POINTER__ > 4
        AiProfile *state = GUEST_GET(owner->profile, AiProfile *);
#else
#line 172
        AiProfile *state = owner->profile;
#endif
#line 173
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
#line 183
    if (g_matchRoundCounters.m_bCTFOn != 0 && owner->profile->bonus == 1) {
#endif
#line 184
        bonus = 1;
    }
    shared = (MeshMaterial *)&g_tintedModelSharedMaterial;
    flags = shared->flags;
    shared->flags = flags | 0x400;
    g_menuModelFillColor[0] = g_menuModelFillColor[1] = g_menuModelFillColor[2] = g_geometryDefaultTintColor;
    g_menuModelFillColor[3] = g_geometryDefaultTintAlpha;
    shared->flags = flags | 0x1402;
    g_menuModelFillEnabled = 3;
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 193
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 194
        return;
    }
    if (Geometry_SetupMaterial(shared, pass) != 0) {
#if __SIZEOF_POINTER__ > 4
        { native_material_render(0x0C184DD8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184DD8, 0); }
#else
#line 197
        gDPSetRenderMode(g_displayListCursor++, 0x0C184DD8, 0);
#endif
        Geometry_SetCombineMode(1);
        if (segment != 0) {
#if __SIZEOF_POINTER__ > 4
            gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix);
#else
#line 200
            gSPSegment(g_displayListCursor++, 1, matrix);
#endif
        } else {
#if __SIZEOF_POINTER__ > 4
            gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD);
#else
#line 202
            gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD);
#endif
        }
        if (lights != 0) {
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 205
            Gfx *cmd = g_displayListCursor++;
#endif
            gSPMoveWord(cmd, G_MW_NUMLIGHT, 0, 0x18);
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 207
            cmd = g_displayListCursor++;
#endif
            gSPMoveMem(cmd, G_MV_LIGHT, 48, 16, lights->diffuse);
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 209
            cmd = g_displayListCursor++;
#endif
            gSPMoveMem(cmd, G_MV_LIGHT, 72, 16, lights);
#if __SIZEOF_POINTER__ > 4
            native_material_lights(lights, lights->diffuse);
#endif
        }
        Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
        header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 214
        header = *resource;
#endif
        base = textures;
        if (base == 0) {
            base = SetN64_GetPackSection(header, 0);
        }
#if __SIZEOF_POINTER__ > 4
        gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 218
        gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 219
        parts = SetN64_GetPackSection(header, 2);
        count = *(s32 *)parts;
        for (i = 0; i < count; i++) {
            AiProfile *state;
            u32 bits;
            part = SetN64_GetPackSection(parts, i);
            material = SetN64_GetPackSection(part, 0);
            if (i == 0) {
                Geometry_ApplyMaterialLighting(matrix, lights, material);
            }
#if __SIZEOF_POINTER__ > 4
            state = GUEST_GET(owner->profile, AiProfile *);
#else
#line 229
            state = owner->profile;
#endif
#line 230
            if (state->character == 18 && (g_matchRoundCounters.m_bFragTagOn == 0 || state->bonus == 0)) {
                switch (state->variant) {
                case 0:
                    if ((material->mode & 0x38) == 0x28) {
                        if (Geometry_SetupMaterial(material, pass) != 0) {
                            void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 236
                            Gfx *cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
                            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 237
                            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 238
                        }
                    }
                    break;
                case 1:
                    if ((material->mode & 0x38) == 0x20) {
                        if (Geometry_SetupMaterial(material, pass) != 0) {
                            void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 245
                            Gfx *cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
                            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 246
                            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 247
                        }
                    }
                    break;
                case 2:
                    if ((material->mode & 0x38) == 0x18) {
                        if (Geometry_SetupMaterial(material, pass) != 0) {
                            void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 254
                            Gfx *cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
                            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 255
                            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 256
                        }
                    }
                    break;
                }
            } else {
                bits = material->mode & 0x38;
                if (bits == 0x38 && hide == 0) continue;
                if (bits == 0x30 && bonus == 0) continue;
                if (bits == 0x10 && glow == 0) continue;
                if (Geometry_SetupMaterial(material, pass) != 0) {
                    void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
                    Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 267
                    Gfx *cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
                    { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 268
                    gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 269
                }
            }
        }
    }
    g_menuModelFillEnabled = 0;
}

#include "COMMON/GAME_SESSION.H"
extern const f32 g_geometryOpaqueTintAlpha;
/* Draws every part of a model resource with the shared material g_tintedModelSharedMaterial after setting its fixed colour
 * bytes (0x10..0x17) and flags 0x1402, when the frame's command buffer still has 3000 commands free; the first
 * part's material is registered through Geometry_ApplyMaterialLighting with the caller's two inputs. */
void Geometry_DrawModelWithSharedMaterial(void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;
    MeshMaterial *shared;
    u32 flags;
    if (matrix == 0) {
        return;
    }
    XPlus_NextRandomInteger();
    shared = (MeshMaterial *)&g_tintedModelSharedMaterial;
    flags = shared->flags;
    shared->secondaryColor[0] = 128;
    shared->secondaryColor[1] = 95;
    shared->secondaryColor[2] = 34;
    shared->secondaryColor[3] = 240;
    shared->primaryColor[0] = 219;
    shared->primaryColor[1] = 184;
    shared->primaryColor[2] = 119;
    shared->primaryColor[3] = 64;
    shared->flags = flags | 0x400;
    g_menuModelFillColor[3] = g_geometryOpaqueTintAlpha;
    shared->flags = flags | 0x1402;
    g_menuModelFillEnabled = 1;
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 310
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 311
        return;
    }
    if (Geometry_SetupMaterial(shared, pass) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    { native_material_render(0x0C184DD8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184DD8, 0); }
#else
#line 316
    gDPSetRenderMode(g_displayListCursor++, 0x0C184DD8, 0);
#endif
    Geometry_SetCombineMode(1);
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 318
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 321
    header = *resource;
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 325
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 326
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 337
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            { unsigned long long nativeId; if (lights == 0) { native_material_lights(0, 0); } nativeId = native_model_submit_list(list, matrix, segment != 0 ? 0u : 1u, lights != 0, base); if (nativeId != 0) { gDPNoOp(cmd); native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(cmd, GUEST_WORD(unsigned int, list)); } }
#else
#line 338
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 339
        }
    }
}
