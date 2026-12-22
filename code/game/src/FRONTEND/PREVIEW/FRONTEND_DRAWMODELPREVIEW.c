#include "COMMON/LEVEL_ACTOR.H"
#include <stddef.h>
extern void Cache_UnlockResource(void *, void *);
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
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
extern s32 GetDirectoryEntry(void *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
extern void *GetPackSection(void *, s32);
extern void *Scene_GetActorDefinition(void *, int);
extern void Gobjinst_LoadModel(void *, void *, s32, s32);
typedef struct FrontendModelHeader {
    u8 prefix[28];
    u16 definitionIndex;
} FrontendModelHeader;
_Static_assert(sizeof(FrontendModelHeader) == 30, "the model header is 28 prefix bytes and a halfword");
/* Scans the world's preview model id table for entries equal to id. For each one it loads the model's index and info
 * resources; when the model's actor definition has the expected character and the preview's kind, it binds model i to
 * the preview (Gobjinst_LoadModel with extra) and stops. */
void Preview_SelectMatchingPreviewModel(ModelPreview *preview, s32 id, s32 extra, s32 expected) {
    LevelActor *previewState = &preview->sub190;
    Shared_World *scene = &g_world;
    struct SceneModelIdTable *list = ((struct SceneModelIdTable *)(scene->modelIds));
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
            {
                s32 modelOffset = GetDirectoryEntry(((void *)(world->indexedDirectory)), world->indexedBank, i);
                indexResource = Cache_RequestResource(0, (u32)modelOffset, (u32)modelOffset, 24, 0, 0, 0, "anim object index", 1);
                if (indexResource != 0) {
                    s32 modelDataOffset = LocatePackSection(((void *)(*(void **)indexResource)), modelOffset, 0, &modelSize);
                    modelResource = Cache_RequestResource(0, (u32)modelDataOffset, (u32)modelDataOffset, modelSize, 0, 0, 0, "anim object info", 1);
                    if (modelResource != 0) {
                        definition = Scene_GetActorDefinition(world, ((FrontendModelHeader *)GetPackSection(((void *)(*(void **)modelResource)), 0))->definitionIndex);
                        if (definition->character == expected && definition->kind == preview->actorKind) {
                            previewState->modelIndex = i;
                            previewState->type = id;
                            Gobjinst_LoadModel(previewState, ((void *)(world->indexedDirectory)), world->indexedBank, extra);
                            found = 1;
                        }
                        Cache_UnlockResource(0, (struct CacheResourceNode *)modelResource);
                    }
                    Cache_UnlockResource(0, (struct CacheResourceNode *)indexResource);
                }
            }
        }
    }
}
#include "COMMON/GLOBALS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/TRIPLE.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "TYPES.H"
#include "renderer/r_model.h"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"

/** Modelview of a menu preview: the model matrices already carry the camera, so the view is the identity. */
static const float k_preview_modelview[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                              0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

/** The model state the select screens publish for the panel being drawn: viewport, scissor and the owner key. */
extern R_ModelState g_selectPreviewState;

/**
 * Sets the projection of the menu preview view. A panel drawn inside the select screens owns the player view its
 * g_selectPreviewState names, so four panels keep four views. Any other preview uses view zero.
 * @param projection Column-major 4x4 projection matrix of the preview camera.
 */
static void Preview_SetView(const void *projection) {
    const int player = g_selectPreviewState.preview ? (int)g_selectPreviewState.owner - 1 : 0;
    const int status = R_ViewSet(player, (const float *)projection, k_preview_modelview);
    if (status != MOTECH_OK) {
        G_Fatal("Preview_SetView: R_ViewSet refused player %d with status %d", player, status);
    }
}
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "ui/preview_idle.h"
s32 Gobjinst_UpdateActorRootDisplacement(void *);
s32 Gobjinst_DrawVisibleCachedActor(void *, void *);
s32 Gobjinst_RotatePoseMatrixBuffers(void *);
s32 PitchMatrixLocal(void *, f32);
/* Optional dedicated guest projection matrix so an in-match preview (Pause Bay) never collides with the match
 * camera's projection buffer at g_fallbackScreenMessageEmitter->matrices[g_lightingBufferIndex]. */
static void *s_preview_proj_override;
extern float g_frameElapsedTime;
extern s32 g_gameLoopFrameCount;
static PreviewIdle s_preview_idle;
void Preview_SetProjectionOverride(void *mtx) {
    s_preview_proj_override = mtx;
}
void Preview_DrawModelPreview(ModelPreview *self) {
    CVector3 local10;
    CVector3 local20;
    GameplayCamera *view;
    LevelActor *draw;
    s32 saved;
    view = &g_gameSession.players->rendering;
    draw = &self->sub190;
    if (self->modelLoaded != 0) {
        saved = g_geometryFogEffectEnabled;
        g_geometryFogEffectEnabled = 0;
        const void *projection = s_preview_proj_override;
        if (!projection)
            projection = (const char *)view + offsetof(GameplayCamera, projection) + 64 * g_lightingBufferIndex;
        Preview_SetView(projection);
        local10 = self->facing;
        Graphu64_TransformPoint(view->viewOrient, &local10, &local20);
        if (Cache_GetResourceActivityState() == 0) {
            Cache_SetResourceActivityState(1);
        }
        Combine_ConfigurePrimitiveRenderFlags(0x33335);
        Geometry_InitializeModelRenderState();
        draw->position0 = local20;
        draw->behavior.previousPosition = local20;
        Gobjinst_RotatePoseMatrixBuffers(draw);
        draw->position0 = local20;
        draw->behavior.previousPosition = local20;
        if (self->updatePose != 0 || draw->currentTrack.blending == 0) {
            /* The menu runs with no elapsed time and the actor unflagged for menu mode, so the idle pose never moved:
             * give the preview its own step (ui/preview_idle.h) for this one update and put the game's back. */
            const float savedStep = g_frameElapsedTime;
            g_frameElapsedTime = preview_idle_step(&s_preview_idle, (uintptr_t)self, g_gameLoopFrameCount, savedStep);
            draw->flags = preview_idle_flags(draw->flags);
            Gobjinst_UpdateActorRootDisplacement(draw);
            g_frameElapsedTime = savedStep;
            if (self->pitchDegrees != 0) {
                PitchMatrixLocal(&draw->transform, (f32)self->pitchDegrees * 0.017453294f);
            }
        }
        draw->yaw = self->angleDegrees * 0.017453294f;
        draw->position0 = local20;
        draw->behavior.previousPosition = local20;
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(draw, view);
        __builtin_memcpy(&draw->lighting[0], &g_menuModelPreviewLighting, sizeof(draw->lighting[0]));
        __builtin_memcpy(&draw->lighting[1], &g_menuModelPreviewLighting, sizeof(draw->lighting[1]));
        Geometry_FlushModelBatch();
        g_geometryFogEffectEnabled = saved;
    }
}

#include "COMMON/WORLD.H"
#include <string.h>
extern void *Scene_FindActorDefinition(void *, s32, s32);
extern void Gobjinst_InitializeActor(void *, s32, s32, s32, void *, s32, void *, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(char *actor);
/* Starts a menu model preview: loads the projection, spawns the model through Scene_FindActorDefinition, keeps a copy
 * of its record, places it scaled to the screen and runs its first update. Returns the copy, or 0 when no model. */
void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 extra, CVector3 position, CVector3 facing,
                       f32 scale, s32 pitchDegrees) {
    CVector3 scales;
    CVector3 local60;
    CVector3 local70;
    CVector3 local80;
    GameplayCamera *view;
    LevelActor *draw;
    f32 ratio;
    PreviewActorDefinition *source;
    memset(&local60, 0, sizeof(local60));
    view = &g_gameSession.players->rendering;
    Preview_SetView(&view->projection[g_lightingBufferIndex]);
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
    ratio = view->viewWidth / (f32)g_hudReferenceViewportWidth;
    scales.x = self->position.x * ratio;
    scales.z = self->position.z * ratio;
    scales.y = self->position.y * (view->viewHeight / (f32)g_hudReferenceViewportHeight);
    draw->scale = scales;
    local70 = self->facing;
    Graphu64_TransformPoint(view->viewOrient, &local70, &local80);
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
