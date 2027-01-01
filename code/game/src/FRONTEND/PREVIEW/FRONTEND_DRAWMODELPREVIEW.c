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
#include "COMMON/RUNTIME_GLOBALS.H"
extern void Gobjinst_LoadModel(void *, void *, s32, s32);
#include "SCENE/CACHE_REQUESTRESOURCE.H"
extern s32 GetDirectoryEntry(void *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void *GetPackSection(void *, s32);
extern void *Scene_GetActorDefinition(void *, int);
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

/** The actor flag of a menu preview, which has its own lights. The flag that draws an actor in every view (0x200000) is not for a bust:
 * its pose would keep the way the clip moves its root, and the bust would stand beside its panel. */
static constexpr u32 PREVIEW_OWN_LIGHTS = 0x8u;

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
        /* The menu runs with no elapsed time and the actor unflagged for menu mode, so the idle pose never moved:
         * give the preview its own step (ui/preview_idle.h). */
        const float idleStep = preview_idle_step(&s_preview_idle, (uintptr_t)self, (int32_t)g_gameFrameCounter,
                                                  g_frameElapsedTime);
        draw->flags = (s32)preview_idle_flags((uint32_t)draw->flags);
        Gobjinst_UpdateActorRootDisplacement(draw, idleStep);
        if (self->pitchDegrees != 0) {
            PitchMatrixLocal(&draw->transform, (f32)self->pitchDegrees * 0.017453294f);
        }
        draw->yaw = self->angleDegrees * 0.017453294f;
        draw->position0 = local20;
        draw->behavior.previousPosition = local20;
        /* The draw reads the lights at once, where the cartridge read them when its graphics chip ran. So the lights of the
         * menu stand before the draw, and the pose takes none from the level, which would light it as the spot it is in. */
        draw->lighting[0] = draw->lighting[1] = *Preview_BayLight();
        draw->flags = (s32)((u32)draw->flags | PREVIEW_OWN_LIGHTS);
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
/** What an object of the model bank starts with: the number of the definition of its actor stands behind 28 bytes. */
typedef struct PreviewObjectHeader {
    u8 prefix[28];
    u16 definition;
} PreviewObjectHeader;
_Static_assert(sizeof(PreviewObjectHeader) == 30, "the header of an object is 28 bytes and a halfword");
/** The bytes of the index of an object, and the answer for an object that does not load. */
enum { PREVIEW_INDEX_BYTES = 24, PREVIEW_NO_DEFINITION = -1 };

/**
 * Reads which definition an object of the model bank is of.
 * @param object The object by its place in the bank.
 * @return The number of the definition, or PREVIEW_NO_DEFINITION.
 */
static s32 definition_of(s32 object) {
    s32 found = PREVIEW_NO_DEFINITION, bytes = 0;
    const s32 key = GetDirectoryEntry(g_world.indexedDirectory, g_world.indexedBank, object);
    void **index = (void **)Cache_RequestResource(0, (u32)key, (u32)key, PREVIEW_INDEX_BYTES, 0, 0, 0, "anim object index", 1);
    if (index == NULL) {
        return found;
    }
    const s32 at = LocatePackSection(*index, key, 0, &bytes);
    void **info = (void **)Cache_RequestResource(0, (u32)at, (u32)at, (u32)bytes, 0, 0, 0, "anim object info", 1);
    if (info != NULL) {
        found = ((const PreviewObjectHeader *)GetPackSection(*info, 0))->definition;
        Cache_UnlockResource(0, (void *)info);
    }
    Cache_UnlockResource(0, (void *)index);
    return found;
}

/**
 * Binds the bust of a character to a preview. Every bust has one model id, so the definition of each object of that id is read.
 * @param preview The preview, whose actor stands in the first bust of the world.
 * @param id The model id of the busts.
 * @param character The number of the character among the definitions.
 * @param animation The kind of the animation it starts.
 * @return False when the world has no bust of the character.
 */
static bool bind_bust(ModelPreview *preview, s32 id, s32 character, s32 animation) {
    const struct SceneModelIdTable *ids = (const struct SceneModelIdTable *)g_world.modelIds;
    LevelActor *actor = &preview->sub190;
    for (s32 i = 0; i < ids->count; i++) {
        const s32 place = ids->entries[i] == id ? definition_of(i) : PREVIEW_NO_DEFINITION;
        const ActorDefinitionHeader *definition =
            place != PREVIEW_NO_DEFINITION ? (const ActorDefinitionHeader *)Scene_GetActorDefinition(&g_world, place) : NULL;
        if (definition != NULL && definition->character == character && definition->kind == preview->actorKind) {
            actor->modelIndex = (s16)i;
            actor->type = (u16)id;
            Gobjinst_LoadModel(actor, g_world.indexedDirectory, g_world.indexedBank, animation);
            return true;
        }
    }
    return false;
}

/* Starts a menu model preview: spawns the model through Scene_FindActorDefinition, keeps a copy of its record, places it scaled to the
 * screen, runs its first update and binds the bust of the character. Returns the copy, or 0 when the world has no such bust. */
void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 animation, CVector3 position, CVector3 facing,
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
    self->measured = false;
    self->swarm = false;
    self->pitchDegrees = pitchDegrees;
    draw = &self->sub190;
    source = Scene_FindActorDefinition(&g_world, id, modelKind);
    /* The scale divides by both reference sizes, so a view with none places no model. */
    const bool sized = g_hudReferenceViewportWidth > 0 && g_hudReferenceViewportHeight > 0;
    if (source == 0 || !sized) {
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
    if (!bind_bust(self, previewModelId, modelKind, animation)) {
        self->modelLoaded = 0;
        return 0;
    }
    return &self->copy4;
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
