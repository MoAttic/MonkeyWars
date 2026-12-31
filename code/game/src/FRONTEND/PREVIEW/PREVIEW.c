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
 * Draws a menu model item: the model of the world it names, or the pack model of a key.
 * @param item The model item, which places and turns it.
 * @param packKey The key of an adopted pack model, 0 for the model the item names.
 * @param face Which image of its materials a pack model shows, from 0.
 */
static void DrawMenuItem(MenuModelItem *item, uint32_t packKey, int32_t face) {
 Matrix matrix;
 CVector3 position, transformed, scale;
 s32 model;
 s32 saved;
 f32 ratio;
 saved=g_geometryFogEffectEnabled; g_geometryFogEffectEnabled=0;
 if (item_drawable(item, packKey)) {
  Combine_ConfigurePrimitiveRenderFlags(0x33335);
  Geometry_InitializeModelRenderState();
  const GameplayCamera *camera = &g_gameSession.players->rendering;
  const float *projection = camera->viewProjection;
  float fitted[16];
  if (g_selectPreviewState.preview) { /* a model of a page stands on the grid of the page */
   /* The camera has the lens of the menus only while a sequence runs or a select page is up. A page keeps that lens for its
    * models, so they stay where they are when the page lets a sequence go. */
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
   projection = fitted;
  }
  const int status = R_ViewSet(0, projection, k_item_modelview);
  if (status != MOTECH_OK) G_Fatal("Preview_DrawMenuModelItem: R_ViewSet refused the view with status %d", status);
#line 65
  position=item->position;
  Graphu64_TransformPoint(g_gameSession.players->rendering.viewOrient,&position,&transformed);
  Graphu64_BuildTranslationMatrix(&matrix, transformed.x, transformed.y, transformed.z);
  if(item->speed.x!=0.0f)PitchMatrixLocal(&matrix,turned(item->speed.x*g_menuModelPreviewPitchSpeedScale));
  if(item->speed.y!=0.0f)YawMatrixLocal(&matrix,turned(item->speed.y*g_menuModelPreviewYawSpeedScale));
  if(item->speed.z!=0.0f)RollMatrixLocal(&matrix,turned(item->speed.z*g_menuModelPreviewRollAndRotationScales[0]));
  if(item->rotation.x!=0.0f)PitchMatrixLocal(&matrix,item->rotation.x*(g_menuModelPreviewRollAndRotationScales[1]));
  if(item->rotation.y!=0.0f)YawMatrixLocal(&matrix,item->rotation.y*(g_menuModelPreviewRollAndRotationScales[2]));
  if(item->rotation.z!=0.0f)RollMatrixLocal(&matrix,item->rotation.z*(g_menuModelPreviewRollAndRotationScales[3]));
  ratio=g_gameSession.players->rendering.viewWidth/(f32)g_hudReferenceViewportWidth;
  scale.x=item->scale.x*ratio;
  scale.z=item->scale.z*ratio;
  scale.y=item->scale.y*(g_gameSession.players->rendering.viewHeight/(f32)g_hudReferenceViewportHeight);
  ScaleMatrixLocal(&matrix,scale.x,scale.y,scale.z);SwapMatrixUpForward(&matrix);
  const size_t buffer=(size_t)g_lightingBufferIndex*64u;
  Graphu64_ConvertMatrixToFixed(&matrix,item->matrices+buffer);
  Geometry_PreviewOwner(item);
  if (packKey != 0) {
   Geometry_BeginModelBatch();
   Geometry_QueueKey(packKey,item->matrices+buffer,0,Preview_StageLight(),NULL,face,false,0,0);
  } else {
   model=Scene_GetIndexedModelResource(&g_world,item->model);Geometry_BeginModelBatch();
   Geometry_QueueDirectModel(model,item->matrices+buffer,Preview_StageLight(),0,item->flags);
  }
  Geometry_FlushModelBatch();Geometry_PreviewOwner(NULL);
 }
 g_geometryFogEffectEnabled=saved;
}

void Preview_DrawMenuModelItem(MenuModelItem *item) {
 DrawMenuItem(item, 0, 0);
}

void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t packKey, int32_t face) {
 DrawMenuItem(item, packKey, face);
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
