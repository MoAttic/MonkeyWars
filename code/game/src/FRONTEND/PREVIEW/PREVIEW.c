#include <math.h>
#include <stddef.h>
#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/WORLD.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/OBJECTRECAT28.H"
#include "abi.h"
#include "TYPES.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "motech/viewport.h"
#include "assets/pack_model.h"
#include "ENGINE/GEOMETRY/GEOMETRY_DRAWMATERIALGROUPS.H"
#include "ui/model_sweep.h"
#include "ui/preview_bay.h"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "FRONTEND/PREVIEW/PREVIEW.H"

/** The model state and the fit a Create Match page publishes for the model it draws. */
extern R_ModelState g_selectPreviewState;
extern PreviewBay g_selectPreviewBay;

/** Modelview of a menu model item: its matrices already carry the camera, so the view is the identity. */
static const float k_item_modelview[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                           0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"

/* 8043962C_13.CPP */
extern s32 g_lightingBufferIndex, g_hudReferenceViewportWidth;
#if defined(VERSION_DE)
extern float g_menuModelPreviewPitchSpeedScale;
extern float g_menuModelPreviewRollAndRotationScales[4];
#elif defined(VERSION_EU)
extern float g_menuModelPreviewPitchSpeedScale;
extern float g_menuModelPreviewRollAndRotationScales[4];
#elif defined(VERSION_EU_X)
extern float g_menuModelPreviewPitchSpeedScale;
extern float g_menuModelPreviewRollAndRotationScales[4];
#elif defined(VERSION_US)
extern float g_menuModelPreviewPitchSpeedScale;
extern float g_menuModelPreviewRollAndRotationScales[4];
#elif defined(VERSION_US_REV1)
extern float g_menuModelPreviewPitchSpeedScale;
extern float g_menuModelPreviewRollAndRotationScales[4];
#endif
extern void PitchMatrixLocal(Matrix *,f32); extern void YawMatrixLocal(Matrix *,f32); extern void RollMatrixLocal(Matrix *,f32);
extern void ScaleMatrixLocal(Matrix *,f32,f32,f32); extern void SwapMatrixUpForward(Matrix *);
extern s32 g_gameLoopFrameCount; extern void Graphu64_ConvertMatrixToFixed(Matrix *,void *);
extern s32 Scene_GetIndexedModelResource(void *,s32);
extern void Geometry_QueueDirectModel(s32,void *,void *,s32,s32);
#if !(defined(VERSION_US_REV1))
const unsigned int g_menuModelPreviewAngleScale[1] = {
    0x3C8EFA36,
};
#endif
/**
 * Gives how far an axis of a turning model has turned.
 * @param speed Radians in one built frame.
 * @return The angle in radians.
 */
static f32 turned(f32 speed) {
 return Preview_StageSpin((PreviewSpinRate){.turn=(double)speed},(u32)g_gameLoopFrameCount).turn;
}
/* A model to draw, and a viewport to scale it into: the scale divides by both its sides. */
static bool item_drawable(const MenuModelItem *item, uint32_t packKey) {
 const bool modelled = packKey != 0 || item->model != -1;
 return modelled && g_hudReferenceViewportWidth > 0 && g_hudReferenceViewportHeight > 0;
}
/**
 * Lays the camera of the menus over the page of the model that is drawn.
 * @param fitted Receives the projection.
 */
static void project_page(float fitted[16]) {
 /* The camera has the lens of the menus only while a sequence runs or a select page is up. A page keeps that lens for its
  * models, so they stay where they are when the page lets a sequence go. */
 const GameplayCamera *camera = &g_gameSession.players->rendering;
 const float *projection = camera->viewProjection;
 const float gain = Camera_MenuLensGain(camera->fovY, camera->aspect);
 float lens[16];
 for (int column = 0; column < 4; ++column) {
  lens[column * 4 + 0] = projection[column * 4 + 0] * gain;
  lens[column * 4 + 1] = projection[column * 4 + 1] * gain;
  lens[column * 4 + 2] = projection[column * 4 + 2];
  lens[column * 4 + 3] = projection[column * 4 + 3];
 }
 const int folded = motech_viewport_embed_project(&g_selectPreviewBay.fit, lens, fitted);
 if (folded != MOTECH_OK) G_Fatal("Preview_DrawMenuModelItem: the fit is refused with status %d", folded);
}
/**
 * Stands a menu model before the camera.
 * @param item The model item.
 * @param spins Whether it has turned by its own speed, or stands as it was placed.
 * @param matrix Receives the way from the points of the model to the space of the camera.
 */
static void stand_item(const MenuModelItem *item, bool spins, Matrix *matrix) {
 CVector3 position = item->position, transformed, scale;
 Graphu64_TransformPoint(g_gameSession.players->rendering.viewOrient,&position,&transformed);
 Graphu64_BuildTranslationMatrix(matrix, transformed.x, transformed.y, transformed.z);
 if(spins&&item->speed.x!=0.0f)PitchMatrixLocal(matrix,turned(item->speed.x*g_menuModelPreviewPitchSpeedScale));
 if(spins&&item->speed.y!=0.0f)YawMatrixLocal(matrix,turned(item->speed.y*g_menuModelPreviewYawSpeedScale));
 if(spins&&item->speed.z!=0.0f)RollMatrixLocal(matrix,turned(item->speed.z*g_menuModelPreviewRollAndRotationScales[0]));
 if(item->rotation.x!=0.0f)PitchMatrixLocal(matrix,item->rotation.x*(g_menuModelPreviewRollAndRotationScales[1]));
 if(item->rotation.y!=0.0f)YawMatrixLocal(matrix,item->rotation.y*(g_menuModelPreviewRollAndRotationScales[2]));
 if(item->rotation.z!=0.0f)RollMatrixLocal(matrix,item->rotation.z*(g_menuModelPreviewRollAndRotationScales[3]));
 const f32 ratio=g_gameSession.players->rendering.viewWidth/(f32)g_hudReferenceViewportWidth;
 scale.x=item->scale.x*ratio;
 scale.z=item->scale.z*ratio;
 scale.y=item->scale.y*(g_gameSession.players->rendering.viewHeight/(f32)g_hudReferenceViewportHeight);
 ScaleMatrixLocal(matrix,scale.x,scale.y,scale.z);SwapMatrixUpForward(matrix);
}
/**
 * Draws a menu model item: the model of the world it names, or the pack model of a key.
 * @param item The model item, which places and turns it.
 * @param packKey The key of an adopted pack model, 0 for the model the item names.
 * @param face Which image of its materials a pack model shows, from 0.
 * @param light The light of the preview that falls on it.
 */
static void DrawMenuItem(MenuModelItem *item, uint32_t packKey, int32_t face, Shared_ParticleLighting *light) {
 Matrix matrix;
 s32 model;
 s32 saved;
 saved=g_geometryFogEffectEnabled; g_geometryFogEffectEnabled=0;
 if (item_drawable(item, packKey)) {
  Combine_ConfigurePrimitiveRenderFlags(0x33335);
  Geometry_InitializeModelRenderState();
  const float *projection = g_gameSession.players->rendering.viewProjection;
  float fitted[16];
  if (g_selectPreviewState.preview) { /* a model of a page stands on the grid of the page */
   project_page(fitted);
   projection = fitted;
  }
  const int status = R_ViewSet(0, projection, k_item_modelview);
  if (status != MOTECH_OK) G_Fatal("Preview_DrawMenuModelItem: R_ViewSet refused the view with status %d", status);
  stand_item(item, true, &matrix);
  const size_t buffer=(size_t)g_lightingBufferIndex*64u;
  Graphu64_ConvertMatrixToFixed(&matrix,item->matrices+buffer);
  Geometry_PreviewOwner(item);
  if (packKey != 0) {
   Geometry_BeginModelBatch();
   Geometry_QueueKey(packKey,item->matrices+buffer,0,light,NULL,face,false,0,0);
  } else {
   model=Scene_GetIndexedModelResource(&g_world,item->model);Geometry_BeginModelBatch();
   Geometry_QueueDirectModel(model,item->matrices+buffer,light,0,item->flags);
  }
  Geometry_FlushModelBatch();Geometry_PreviewOwner(NULL);
 }
 g_geometryFogEffectEnabled=saved;
}

void Preview_DrawMenuModelItem(MenuModelItem *item) {
 DrawMenuItem(item, 0, 0, Preview_StageLight());
}

void Preview_DrawMenuAttackItem(MenuModelItem *item) {
 DrawMenuItem(item, 0, 0, Preview_AttackLight());
}

void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t packKey, int32_t face) {
 DrawMenuItem(item, packKey, face, Preview_StageLight());
}

/**
 * Finds the cylinder a menu model sweeps before the camera as it turns.
 * @param item The model item.
 * @param sweep Receives the cylinder.
 * @param stood Receives the matrix of the item as it was placed, whose last column is where its origin stands.
 * @return False for an item with no model, for one whose model is not there and for one that tips over as it turns.
 */
static bool sweep_item(const MenuModelItem *item, ModelSweep *sweep, Matrix *stood) {
 /* only a turn about the upright axis keeps a model in its cylinder */
 const bool upright = item->speed.x == 0.0f && item->speed.z == 0.0f;
 if (!upright || !item_drawable(item, 0)) {
  return false;
 }
 const Pack_Model *model = Geometry_DirectModel(Scene_GetIndexedModelResource(&g_world, item->model));
 if (model == NULL) {
  return false;
 }
 stand_item(item, false, stood);
 *sweep = ModelSweep_Open(stood->m[12], stood->m[14]);
 for (uint32_t i = 0; i < model->vertex_count; i++) {
  const float *at = model->vertices[i].position;
  float point[3];
  for (int axis = 0; axis < 3; axis++) {
   point[axis] = stood->m[axis] * at[0] + stood->m[4 + axis] * at[1] + stood->m[8 + axis] * at[2] + stood->m[12 + axis];
  }
  ModelSweep_Take(sweep, point);
 }
 return true;
}

bool Preview_MenuModelSize(const MenuModelItem *item, f32 *width, f32 *height, f32 *middle) {
 Matrix stood;
 ModelSweep sweep;
 if (!sweep_item(item, &sweep, &stood) || !(sweep.high >= sweep.low)) {
  return false;
 }
 *width = 2.0f * sweep.radius;
 *height = sweep.high - sweep.low;
 *middle = 0.5f * (sweep.low + sweep.high) - stood.m[13];
 return true;
}

bool Preview_MenuModelBound(const MenuModelItem *item, MwuiRect *out) {
 Matrix stood;
 ModelSweep sweep;
 if (!sweep_item(item, &sweep, &stood)) {
  return false;
 }
 float projection[16];
 project_page(projection);
 return ModelSweep_Project(&sweep, projection, out);
}

#if !(defined(VERSION_US_REV1))
const unsigned int k_PreviewEncodedWords[4] = {
    0x3C8EFA36, 0x3C8EFA36, 0x3C8EFA36, 0x3C8EFA36,
};
#endif

#if defined(VERSION_US)
char k_PreviewEncodedBytes[8] =
    "equR\000\000I\001";
#endif

#if defined(VERSION_EU_X)
unsigned int k_PreviewEncodedWordsBlock2[2] = {
    0xFFFFFFF8, 0x00000017,
};
#endif

#if defined(VERSION_EU)
unsigned int k_PreviewEncodedWordsBlock3[2] = {
    0x02098024, 0x2251FFFA,
};
#endif

#if defined(VERSION_DE)
unsigned int k_PreviewEncodedWordsBlock1[2] = {
    0x00439D80, 0x00439D88,
};
#endif

/* 8043962C_14.CPP */
/* Initializes the six object parameters and clears its transient state. */
s32 Model_SetPreviewModel(void *, s32);

 /* extern */

 /* extern */
/* Callers pass the two vectors as CVector3: the f32 members arrive in XMM registers, where a Triple would be read from
 * general registers. The preview stores them as three f32 bit words. */
s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview, s32 modelId, CVector3 first, CVector3 second) {
    __builtin_memcpy(&preview->second, &second, sizeof(preview->second));
    __builtin_memcpy(&preview->first, &first, sizeof(preview->first));
#line 136
    preview->rotationXBits = 0;
    preview->rotationYBits = 0;
    preview->rotationZBits = 0;
    preview->rotationSpeedXBits = 0;
    preview->rotationSpeedYBits = 0;
    preview->rotationSpeedZBits = 0;
    Model_SetPreviewModel(preview, modelId);
    Model_SetPreviewRenderFlags((struct MenuModelItem *)preview, 0);
    return preview->modelId;
}

/* Stores a three-word vector passed by value into offset 0x1C of an object. */

void Frontend_SetPreviewRotation(struct MenuModelItem *object, CVector3 vector) {
    object->rotation = vector;
}
#line 153

/* Returns by value the rotation vector of a model item. */

CVector3 Frontend_GetPreviewRotation(struct MenuModelItem *object) {
    return object->rotation;
}

/* Stores a three-word vector passed by value into the speed of a model item. */

void Frontend_SetPreviewRotationSpeed(struct MenuModelItem *object, CVector3 vector) {
    object->speed = vector;
}
#line 165

/* Returns by value the speed vector of a model item. */

CVector3 Frontend_GetPreviewRotationSpeed(struct MenuModelItem *object) {
    return object->speed;
}

/* 800E1F80.CPP */

#if defined(VERSION_US_REV1)
const float g_menuModelPreviewAngleScalesUsRev1[6] = {
    0.017453294f, 0.017453294f, 0.017453294f, 0.017453294f, 0.017453294f, 0.017453294f,
};
#endif
