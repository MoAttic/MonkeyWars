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
 * the preview (Gobjinst_LoadModel with extra) and stops. False when no model matches. */
bool Preview_SelectMatchingPreviewModel(ModelPreview *preview, s32 id, s32 extra, s32 expected) {
    LevelActor *previewState = &preview->sub190;
    Shared_World *scene = &g_world;
    struct SceneModelIdTable *list = ((struct SceneModelIdTable *)(scene->modelIds));
#line 28
    s32 count = list->count;
    u16 *entries = list->entries;
    s32 i;
    s32 found = 0;
    void **indexResource;
    void **modelResource;
    ActorDefinitionHeader *definition;
    s32 modelSize;

    for (i = 0; i < count && !found; i++) {
        Shared_World *world = &g_world;

        if (entries[i] == id) {
            {
                s32 modelOffset = GetDirectoryEntry(((void *)(world->indexedDirectory)), world->indexedBank, i);
                indexResource = (void **)Cache_RequestResource(0,(u32)modelOffset, (u32)modelOffset, 24, 0, 0, 0, "anim object index", 1);
                if (indexResource != 0) {
                    s32 modelDataOffset = LocatePackSection(((void *)(*(void **)indexResource)), modelOffset, 0, &modelSize);
                    modelResource = (void **)Cache_RequestResource(0,(u32)modelDataOffset, (u32)modelDataOffset, (u32)modelSize, 0, 0, 0, "anim object info", 1);
                    if (modelResource != 0) {
                        definition = Scene_GetActorDefinition(world, ((FrontendModelHeader *)GetPackSection(((void *)(*(void **)modelResource)), 0))->definitionIndex);
                        if (definition->character == expected && definition->kind == preview->actorKind) {
                            previewState->modelIndex = (s16)i;
                            previewState->type = (u16)id;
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
    return found != 0;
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
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "motech/status.h"
#include "motech/viewport.h"
#include "ui/preview_bay.h"

/** Modelview of a menu preview: the model matrices already carry the camera, so the view is the identity. */
static const float k_preview_modelview[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                              0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

/** The model state the select screens publish for the panel being drawn: the scissor and the owner key. */
extern R_ModelState g_selectPreviewState;
/** How the menu camera is laid over the target for that panel. */
extern PreviewBay g_selectPreviewBay;

/**
 * Sets the projection of the menu preview view. A panel drawn inside the select screens owns the player view its
 * g_selectPreviewState names, so four panels keep four views, each fitted to its bay. Any other preview uses view zero.
 * @param projection Column-major 4x4 float projection of the menu camera.
 */
static void Preview_SetView(const float projection[16]) {
    const int player = g_selectPreviewState.preview ? (int)g_selectPreviewState.owner - 1 : 0;
    float fitted[16];
    if (g_selectPreviewState.preview) {
        const int folded = motech_viewport_embed_project(&g_selectPreviewBay.fit, projection, fitted);
        if (folded != MOTECH_OK) {
            G_Fatal("Preview_SetView: the fit of player %d is refused with status %d", player, folded);
        }
        projection = fitted;
    }
    const int status = R_ViewSet(player, projection, k_preview_modelview);
    if (status != MOTECH_OK) {
        G_Fatal("Preview_SetView: R_ViewSet refused player %d with status %d", player, status);
    }
}
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "ui/preview_idle.h"
s32 Gobjinst_UpdateActorRootDisplacement(void *, f32);
s32 Gobjinst_DrawVisibleCachedActor(void *, void *);
s32 Gobjinst_RotatePoseMatrixBuffers(void *);
s32 PitchMatrixLocal(void *, f32);
extern float g_frameElapsedTime;
extern u32 g_gameFrameCounter;
static PreviewIdle s_preview_idle;

/** The actor flag of a model that keeps the lights it was given: its pose samples none from the level around it. */
static constexpr s32 PREVIEW_OWN_LIGHTS = 0x8;

/**
 * Stands in for the transform builder of a preview while it is drawn.
 * @param actor The actor of the preview.
 * @param behavior Its behavior.
 */
static void keep_transform(struct LevelActor *actor, struct Dest *behavior) {
    (void)actor;
    (void)behavior;
}

/**
 * Poses a preview and draws it.
 * @param self The preview.
 * @param drawer The drawer that takes the place of its own, or nullptr to draw it into the view of its bay.
 */
static void draw_preview(ModelPreview *self, ActorDrawCallback *drawer) {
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
        if (drawer == NULL) {
            Preview_SetView(view->viewProjection);
        }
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
             * give the preview its own step (ui/preview_idle.h). */
            const float idleStep = preview_idle_step(&s_preview_idle, (uintptr_t)self, (int32_t)g_gameFrameCounter,
                                                      g_frameElapsedTime);
            draw->flags = (s32)preview_idle_flags((uint32_t)draw->flags);
            Gobjinst_UpdateActorRootDisplacement(draw, idleStep);
            if (self->pitchDegrees != 0) {
                PitchMatrixLocal(&draw->transform, (f32)self->pitchDegrees * 0.017453294f);
            }
        }
        draw->yaw = self->angleDegrees * 0.017453294f;
        draw->position0 = local20;
        draw->behavior.previousPosition = local20;
        /* The draw reads the lights at once, where the cartridge read them when its display list ran. So the lights of the
         * menu stand before the draw, and the pose takes none from the level, which would light it as the spot it is in. */
        draw->lighting[0] = draw->lighting[1] = *Preview_BayLight();
        draw->flags |= PREVIEW_OWN_LIGHTS;
        /* Over a paused match the drawer builds the transform of an actor again, which drops the tilt put on it above. */
        ActorStateCallback *const build = draw->behavior.callback11C;
        draw->behavior.callback11C = keep_transform;
        ActorDrawCallback *const own = draw->behavior.draw;
        if (drawer != NULL) {
            draw->behavior.draw = drawer;
        }
        Geometry_PreviewOwner(self);
        Geometry_BeginModelBatch();
        Gobjinst_DrawVisibleCachedActor(draw, view);
        Geometry_FlushModelBatch();
        Geometry_PreviewOwner(NULL);
        draw->behavior.draw = own;
        draw->behavior.callback11C = build;
        g_geometryFogEffectEnabled = saved;
    }
}

void Preview_DrawModelPreview(ModelPreview *self) {
    draw_preview(self, NULL);
}

void Preview_DrawThrough(ModelPreview *self, ActorDrawCallback *drawer) {
    draw_preview(self, drawer);
}

#include "COMMON/WORLD.H"
#include <string.h>
extern void *Scene_FindActorDefinition(void *, s32, s32);
extern void Gobjinst_InitializeActor(void *, s32, s32, s32, void *, s32, void *, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(char *actor);
/* Starts a menu model preview: spawns the model through Scene_FindActorDefinition, keeps a copy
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
    self->updatePose = 1;
    self->measured = false;
    self->pitchDegrees = pitchDegrees;
    draw = &self->sub190;
    source = Scene_FindActorDefinition(&g_world, id, modelKind);
    /* The scale divides by both reference sizes, so a view with none places no model. */
    if (source == 0 || g_hudReferenceViewportWidth <= 0 || g_hudReferenceViewportHeight <= 0) {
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
    Gobjinst_DispatchActorTypeUpdate((char *)draw);
    /* The actor starts with the first bust of the world. Without the one of the character it would show somebody else. */
    if (self->actorKind == 9 && !Preview_SelectPreviewModel(self, previewModelId, extra, modelKind)) {
        self->modelLoaded = 0;
        return 0;
    }
    return &self->copy4;
}

/* Stores a value into the word at offset 0x49C of an object; Menu_ConfirmPlayerCharacter calls
   it with zero, Menu_ReopenPlayerCharacter with one, Preview_InitModelPreview writes the same word directly and Preview_DrawModelPreview reads it. */


void Preview_SetPreviewTransformUpdate(ModelPreview *preview, s32 value) {
    preview->updatePose = value;
}

/* Clears the preview model type (sub190.type = 0xFFFF), then selects the matching preview model. */
bool Preview_SelectPreviewModel(ModelPreview *preview, s32 id, s32 extra, s32 expected) {
    preview->sub190.type = 0xFFFF;
    return Preview_SelectMatchingPreviewModel(preview, id, extra, expected);
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
