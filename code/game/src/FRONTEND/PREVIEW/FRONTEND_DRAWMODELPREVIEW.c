#include "PORT/STORAGE_VIEW.H"
extern void Cache_UnlockResource(void *, void *);
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LABEL.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"

#include "COMMON/WORLD.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/ACTOR_DEFINITION.H"
#if __SIZEOF_POINTER__ > 4
extern s32 SetN64_GetDirectoryEntry(void *, s32, s32);
extern s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);
extern void *Cache_RequestResource(s32, u32, u32, u32, s32, s32, void *, void *, s32);
extern void *SetN64_GetPackSection(void *, s32);
extern void *Scene_GetActorDefinition(void *, int);
extern void Gobjinst_LoadModel(void *, void *, s32, s32);
#else
#line 13
extern void *SetN64_GetPackSection(void *, s32);
extern void *Cache_RequestResource(s32, u32, u32, u32, s32, s32, void *, void *, s32);
extern int SetN64_GetDirectoryEntry(void *, int, s32);
extern int SetN64_LocatePackSection(void *, int, s32, s32 *);
extern void *Scene_GetActorDefinition(void *, int);
extern void Gobjinst_LoadModel(void *, void *, int, s32);
#endif
typedef struct FrontendModelHeader {
    u8 prefix[28];
    u16 definitionIndex;
} FrontendModelHeader;
/* Scans the world's preview model id table for entries equal to id. For each one it loads the model's index and info
 * resources; when the model's actor definition has the expected character and the preview's kind, it binds model i to
 * the preview (Gobjinst_LoadModel with extra) and stops. */
void Preview_SelectMatchingPreviewModel(ModelPreview *preview, s32 id, s32 extra, s32 expected) {
    ModelPreviewActor *previewState = &preview->sub190;
    Shared_World *scene = &g_world;
#if __SIZEOF_POINTER__ > 4
    struct SceneModelIdTable *list = GUEST_GET(scene->modelIds, struct SceneModelIdTable *);
#else
#line 27
    struct SceneModelIdTable *list = scene->modelIds;
#endif
#line 28
    s32 count = list->count;
    u16 *entries = list->entries;
    s32 i;
    s32 found = 0;
    void *modelName;
    void **indexResource;
    void **modelResource;
    void *modelData;
    ActorDefinitionHeader *definition;
    s32 modelSize;

    for (i = 0; i < count && !found; i++) {
        Shared_World *world = &g_world;

        if (entries[i] == id) {
#if __SIZEOF_POINTER__ > 4
            {
                s32 modelOffset = SetN64_GetDirectoryEntry(GUEST_GET(world->indexedDirectory, void *), world->indexedBank, i);
                indexResource = Cache_RequestResource(0, (u32)modelOffset, (u32)modelOffset, 24, 0, 0, 0, "anim object index", 1);
                if (indexResource != 0) {
                    s32 modelDataOffset = SetN64_LocatePackSection(GUEST_GET(*(N64cGuestPtr *)indexResource, void *), modelOffset, 0, &modelSize);
                    modelResource = Cache_RequestResource(0, (u32)modelDataOffset, (u32)modelDataOffset, modelSize, 0, 0, 0, "anim object info", 1);
                    if (modelResource != 0) {
                        definition = Scene_GetActorDefinition(world, ((FrontendModelHeader *)SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)modelResource, void *), 0))->definitionIndex);
                        if (definition->character == expected && definition->kind == preview->actorKind) {
                            previewState->modelIndex = i;
                            previewState->type = id;
                            Gobjinst_LoadModel(previewState, GUEST_GET(world->indexedDirectory, void *), world->indexedBank, extra);
                            found = 1;
                        }
                        Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
                    }
                    Cache_UnlockResource(0, (struct CacheResourceNode *)indexResource);
                }
            }
#else
#line 43
            modelName = GUEST_PTR(SetN64_GetDirectoryEntry(world->indexedDirectory, GUEST_WORD(int, (void *)world->indexedBank), i), void *);
            indexResource = Cache_RequestResource(0, (u32)modelName, (u32)modelName, 24, 0, 0, 0, "anim object index", 1);
            if (indexResource != 0) {
                modelData = GUEST_PTR(SetN64_LocatePackSection(*indexResource, GUEST_WORD(int, modelName), 0, &modelSize), void *);
                modelResource = Cache_RequestResource(0, (u32)modelData, (u32)modelData, modelSize, 0, 0, 0, "anim object info", 1);
                if (modelResource != 0) {
                    definition = Scene_GetActorDefinition(world, ((FrontendModelHeader *)SetN64_GetPackSection(*modelResource, 0))->definitionIndex);
                    if (definition->character == expected && definition->kind == preview->actorKind) {
                        previewState->modelIndex = i;
                        previewState->type = id;
                        Gobjinst_LoadModel(previewState, world->indexedDirectory, GUEST_WORD(int, (void *)world->indexedBank), extra);
                        found = 1;
                    }
                    Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
                }
                Cache_UnlockResource(0, (struct CacheResourceNode *)indexResource);
            }
#endif
        }
    }
}
#include "COMMON/GFX.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/TRIPLE.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "TYPES.H"
#include "gbi.h"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "ui/n64c_preview_idle.h"
s32 Gobjinst_UpdateActorRootDisplacement(void *);
s32 Gobjinst_DrawVisibleCachedActor(void *, void *);
s32 Gobjinst_RotatePoseMatrixBuffers(void *);
s32 PitchMatrixLocal(void *, f32);
#undef g_fallbackScreenMessageEmitter
extern unsigned char g_fallbackScreenMessageEmitter[];
#define g_fallbackScreenMessageEmitter STORAGE_VIEW(g_fallbackScreenMessageEmitter, MenuModelScreen [])
/* Optional dedicated guest projection matrix so an in-match preview (Pause Bay) never collides with the match
 * camera's projection buffer at g_fallbackScreenMessageEmitter->matrices[g_lightingBufferIndex]. */
static void *s_preview_proj_override;
extern float g_frameElapsedTime;
extern s32 N64Eng_GetFrameCounter(void);
static N64cPreviewIdle s_preview_idle;
void Preview_SetProjectionOverride(void *mtx) {
    s_preview_proj_override = mtx;
}
void Preview_DrawModelPreview(ModelPreview *self) {
    CVector3 local10;
    CVector3 local20;
    MenuModelScreen *view;
    ModelPreviewActor *draw;
    s32 saved;
    view = g_fallbackScreenMessageEmitter;
    draw = &self->sub190;
    if (self->modelLoaded != 0) {
        saved = g_geometryFogEffectEnabled;
        g_geometryFogEffectEnabled = 0;
        {
#if __SIZEOF_POINTER__ > 4
            Gfx *g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
            u32 address;
            if (s_preview_proj_override != 0) {
                address = GUEST_WORD(u32, s_preview_proj_override);
            } else {
                address = (u32)(g_lightingBufferIndex << 6);
                address += ((char *)&((GameplayCamera *)0)->projection - (char *)0);
                address += GUEST_WORD(u32, view);
            }
#else
#line 92
            Gfx *g = g_displayListCursor++;
            u32 address;
            if (s_preview_proj_override != 0) {
                address = (u32)s_preview_proj_override;
            } else {
                address = (u32)(g_lightingBufferIndex << 6);
                address += ((char *)&((GameplayCamera *)0)->projection - (char *)0);
                address += (u32)view;
            }
#endif
#line 96
            gSPMatrix(g, (u32)address, G_MTX_LOAD | G_MTX_PROJECTION);
        }
        local10 = self->facing;
        Graphu64_TransformPoint(&view->camera, &local10, &local20);
        if (Cache_GetResourceActivityState() == 0) {
            Cache_SetResourceActivityState(1);
        }
        Combine_ConfigurePrimitiveRenderFlags(0x33335);
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 104
        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 105
        gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetTexturePersp(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TP_PERSP);
#else
#line 106
        gDPSetTexturePersp(g_displayListCursor++, G_TP_PERSP);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_BILERP);
#else
#line 107
        gDPSetTextureFilter(g_displayListCursor++, G_TF_BILERP);
#endif
        Geometry_InitializeModelRenderState();
        draw->position = local20;
        draw->referencePosition = local20;
        Gobjinst_RotatePoseMatrixBuffers(draw);
        draw->position = local20;
        draw->referencePosition = local20;
        if (self->updatePose != 0 || draw->animationPending == 0) {
            /* The menu runs with no elapsed time and the actor unflagged for menu mode, so the idle pose never moved:
             * give the preview its own step (ui/n64c_preview_idle.h) for this one update and put the game's back. */
            const float savedStep = g_frameElapsedTime;
            g_frameElapsedTime = n64c_preview_idle_step(&s_preview_idle, (uintptr_t)self, N64Eng_GetFrameCounter(), savedStep);
            draw->flags = n64c_preview_idle_flags(draw->flags);
            Gobjinst_UpdateActorRootDisplacement(draw);
            g_frameElapsedTime = savedStep;
            if (self->pitchDegrees != 0) {
                PitchMatrixLocal(&draw->transform, (f32)self->pitchDegrees * 0.017453294f);
            }
        }
        draw->yaw = self->angleDegrees * 0.017453294f;
        draw->position = local20;
        draw->referencePosition = local20;
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(draw, view);
        draw->lightingZero = g_menuModelPreviewLighting;
        draw->lightingOne = g_menuModelPreviewLighting;
        Geometry_FlushModelBatch();
        /* Gobjinst_DrawVisibleCachedActor caches g_displayListCursor in padC0 (+0xC0) for same-frame
         * reuse; Gobjinst_RotatePoseMatrixBuffers zeroes it next frame, and freeing the preview screen
         * otherwise leaves a stale display-list cursor word in freed heap memory. */
        draw->padC0[0] = 0;
        draw->padC0[1] = 0;
        draw->padC0[2] = 0;
        draw->padC0[3] = 0;
        g_geometryFogEffectEnabled = saved;
    }
}

#include "COMMON/WORLD.H"
#include "RESMGR/X_PLUS.H"
extern void *Scene_FindActorDefinition(void *, s32, s32);
extern void Gobjinst_InitializeActor(void *, s32, s32, s32, void *, s32, s32, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(char *actor);
/* Starts a menu model preview: loads the projection, spawns the model through Scene_FindActorDefinition, keeps a copy
 * of its record, places it scaled to the screen and runs its first update. Returns the copy, or 0 when no model. */
void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 extra, CVector3 position, CVector3 facing,
                       f32 scale, s32 pitchDegrees) {
    CVector3 scales;
    CVector3 local60;
    CVector3 local70;
    CVector3 local80;
    MenuModelScreen *view;
    ModelPreviewActor *draw;
    Gfx *g;
    f32 ratio;
    PreviewActorDefinition *source;
    XPlus_FillMemory(&local60, 0, sizeof(local60));
#if __SIZEOF_POINTER__ > 4
    g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 151
    g = g_displayListCursor++;
#endif
    view = g_fallbackScreenMessageEmitter;
#if __SIZEOF_POINTER__ > 4
    gSPMatrix(g, GUEST_WORD(u32, &view->matrices[g_lightingBufferIndex]), G_MTX_LOAD | G_MTX_PROJECTION);
#else
#line 153
    gSPMatrix(g, &view->matrices[g_lightingBufferIndex], G_MTX_LOAD | G_MTX_PROJECTION);
#endif
    self->updatePose = 1;
    self->pitchDegrees = pitchDegrees;
    draw = &self->sub190;
    source = Scene_FindActorDefinition(&g_world, id, modelKind);
    if (source == 0) {
        self->modelLoaded = 0;
        return 0;
    }
    self->angleDegrees = scale;
    self->actorKind = id;
    self->modelLoaded = 1;
    self->copy4 = *source;
    self->position = position;
    self->facing = facing;
    self->copy4.kind = 0;
    self->copy4.gate = 0;
    self->copy4.flags = 0;
    self->copy4.boundsA = 0;
    self->copy4.boundsB = 0;
    self->copy4.presetFloat = 10240.0f;
    ratio = view->width / (f32)g_hudReferenceViewportWidth;
    scales.x = self->position.x * ratio;
    scales.z = self->position.z * ratio;
    scales.y = self->position.y * (view->height / (f32)g_hudReferenceViewportHeight);
    draw->scale = scales;
    local70 = self->facing;
    Graphu64_TransformPoint(&view->camera, &local70, &local80);
    Gobjinst_InitializeActor(draw, -1, previewModelId, g_defaultCameraSurfaceType, &self->copy4, -1, 0, self->angleDegrees * 0.017453294f, local80, 0,
                     self->position, local60);
    Gobjinst_DispatchActorTypeUpdate(draw);
    if (self->actorKind == 9) {
        Preview_SelectPreviewModel(self, previewModelId, extra, modelKind);
    }
    return &self->copy4;
}

/* Copies the three-word vector passed by value into the object's vector at 0x480. */





void Preview_SetPreviewPosition(PreviewPositionView *preview, CVector3 v) {
    preview->position = v;
}

/* Copies the three-word vector passed by value into the object's vector at 0x48C. */





void Preview_SetPreviewFacing(PreviewFacingView *preview, CVector3 v) {
    preview->facing = v;
}

/* Stores angle into the word at 0x498 of the object preview. */



void Preview_SetPreviewAngle(PreviewAngleView *preview, s32 angle) {
    preview->angle = angle;
}

/* Stores a value into the word at offset 0x49C of an object; Menu_ApplySlotValueGfx_FrontendDrawmodelpreview and Frontend_ConfirmEquipmentSelection call
   it with zero, Preview_InitModelPreview writes the same word directly and Preview_DrawModelPreview reads it. */


void Preview_SetPreviewTransformUpdate(struct Object49C *object, s32 value) {
    object->value = value;
}

/* Clears the preview model type (sub190.type = 0xFFFF), then selects the matching preview model. */
void Preview_SelectPreviewModel(ModelPreview *preview, s32 id, s32 extra, s32 expected) {
    preview->sub190.type = 0xFFFF;
    Preview_SelectMatchingPreviewModel(preview, id, extra, expected);
}

#if defined(VERSION_US)
unsigned int func_8041CEA8_us_padding_180EA8[2] = {
    0x35657175, 0xD60F0000,
};
#endif

#if defined(VERSION_EU_X)
unsigned int func_8041D278_eu_x_padding_10D278[2] = {
    0x0C1077AB, 0x2404006E,
};
#endif

#if defined(VERSION_EU)
unsigned int func_8041D278_eu_padding_193278[2] = {
    0x00021200, 0x00621825,
};
#endif

#if defined(VERSION_DE)
unsigned int func_8041CE38_de_padding_182E38[2] = {
    0x24423834, 0x08102BBC,
};
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_PREVIEW_FRONTEND_DRAWMODELPREVIEW_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_PREVIEW_FRONTEND_DRAWMODELPREVIEW_C.H"
#endif
#endif
/* end of guest layout checks */
