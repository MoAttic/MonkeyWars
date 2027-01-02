#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include <stddef.h>
#include "PORT/GAME_OPTIONS.H"
#include <stdio.h>
#include <stdlib.h>
#include "PORT/MENU_SEAM.H"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "COMMON/SCREEN_SUBSTITUTION.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/LIGHTDATA.H"
#include "TYPES.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "renderer/r_interp.h"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/APPROACHLOCATION.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/WORLD.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/OBJ.H"
#include "COMMON/TRIPLE.H"
#include "CAMERA/GSKY_GETFLOORSURFACESHAKE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RESULTS.H"
#include "CAMERA/CAMERA.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include <math.h>
#include "PORT/PACK_ARMS.H"
/* The view the native part draws use: the projection goes to R_ViewSet and the viewport state to Camera_ViewState. */
#include "renderer/r_model.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_present.h"
#include "sys/sys_public.h"
#include "input/in_look.h"
#include "CAMERA/CAMERA_VIEW.H"
#include "CAMERA/CAMERA_LENS.H"
#include "PORT/GAME_FAIL.H"
#include "../CAMERA_MESSAGE_LINES.H"
#include "qcommon/com_seat.h"
#include "qcommon/com_surface.h"
#include "qcommon/com_split.h"
#include "audio/s_events.h"
#include "qcommon/com_surface.h"
#include <stdbool.h>
#include <string.h>
#include "PORT/FRAME_RATE_HUD.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "PORT/MOUSE_LOOK.H"
#line 48
#include "COMMON/OBJB.H"
#include "SYSTEM/LIST.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "abi.h"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/S1.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "CINEMA/CINEMA.H"
#include "GAMEFLOW/GAMEFLOW.H"
#include "ONSCRN/ONSCRN.H"
#include "PORT/SHOWCASE.H"
#include "WORLD/CONTACT_SHADOW.H"

/* 80233920.CPP */
extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);


void Camera_AccumulateDistanceScaledShake(CShake *shake, CVector3 position, CVector3 *out) {
    f32 distance;
    f32 value;
    AxisWave *wave;

    Graphu64_SubtractVectors(&position, &position, &shake->m_vPos);
    distance = sqrtf((position.x * position.x) +
                             (position.y * position.y) +
                             (position.z * position.z));
    if (distance < shake->m_Radius) {
        distance = Defs_CosineEase(g_cameraShakeDistanceComplement - (distance / shake->m_Radius));

        wave = &shake->x;
        if (wave->mode == 0) goto x_sine;
        if (wave->mode != 1) goto x_zero;
        value = sinf(wave->m_Angle * g_cameraShakeXAngleScale) * wave->m_Amp;
        goto x_done;
x_sine:
        value = Graphu64_ShakeBetween(-wave->m_Amp, wave->m_Amp);
        goto x_done;
x_zero:
        value = 0.0f;
x_done:
        out->x += value * distance;

        wave = &shake->y;
        if (wave->mode == 0) goto y_sine;
        if (wave->mode != 1) goto y_zero;
        value = sinf(wave->m_Angle * g_cameraShakeYAngleScale) * wave->m_Amp;
        goto y_done;
y_sine:
        value = Graphu64_ShakeBetween(-wave->m_Amp, wave->m_Amp);
        goto y_done;
y_zero:
        value = 0.0f;
y_done:
        out->y += value * distance;

        wave = &shake->z;
        if (wave->mode == 0) goto z_sine;
        if (wave->mode != 1) goto z_zero;
        value = sinf(wave->m_Angle * g_cameraShakeZAngleScale) * wave->m_Amp;
        goto z_done;
z_sine:
        value = Graphu64_ShakeBetween(-wave->m_Amp, wave->m_Amp);
        goto z_done;
z_zero:
        value = 0.0f;
z_done:
        out->z += value * distance;
    }
}

extern float g_frameElapsedTime;

/* Finishes an entity for the frame: when a player in the g_transientPlayerList list owns it, draws its rectangle
 * through DrawColorRectangle if that player shows outlines (flag 0x1000), using the entity's colour (or the
 * override colour g_playerSequenceSavedViewBytes when g_playerSequenceCompletionPending is set, darkened when option 0x4000 is set); it then
 * notifies the player list through Playerai_UpdateViewPlayerProjection when Cinema_IsSequenceInWindow is clear and IsModeThirteen is set,
 * and finishes the entity through Cinema_DrawSequenceOverlay. */


extern u8 g_playerSequenceSavedViewBytes[4];
extern void DrawColorRectangle(void *, u8 *, s32, s32, s32, s32);
extern s32 Cinema_IsSequenceInWindow(void);
extern s32 IsModeThirteen(void);
extern void Playerai_UpdateViewPlayerProjection(void *, GameplayCamera *);
extern void Cinema_DrawSequenceOverlay(GameplayCamera *view);

static inline SharedPlayer *find_owner(const GameplayCamera *entity) {
    SharedPlayer *player;

    for (player = ((SharedPlayer *)g_gameSession.menu->m_ActiveList.head); player != 0; player = ((SharedPlayer *)(((SharedPlayer *)player)->next))) {
#line 182
        if (((GameplayCamera *)(((SharedPlayer *)player)->view))== entity) {
#line 183
            return player;
        }
    }
    return 0;
}

/* Gives a table of the views room for need entries, the new ones zeroed. The views have no most. */
static void *camera_grow(void *held, int *room, int need, size_t size) {
    if (need <= *room) {
        return held;
    }
    unsigned char *grown = realloc(held, (size_t)need * size);
    if (grown == 0) {
        /* invariant: the host holds a few bytes for each view it lists */
        G_Fatal("no memory for the tables of %d views", need);
    }
    memset(grown + (size_t)*room * size, 0, (size_t)(need - *room) * size);
    *room = need;
    return grown;
}

static int camera_owner_port(const void *owner) {
    static int *devices;
    static int room;
    SharedPlayer *p;
    int count = 0;
    int self = -1;
    if (!owner) return 0;
    for (p = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; p != 0; p = (SharedPlayer *)p->next) {
        devices = camera_grow(devices, &room, count + 1, sizeof *devices);
        if (p == owner) self = count;
        devices[count++] = Port_LocalControllerPort((const struct ControllerProfile *)p->controller);
    }
    if (self < 0) return 0;
    return Com_SplitPortOf(devices, count, self, COM_SEAT_MAX);
}

/* A HUD projection lasts while its camera draws. There are two slots for every camera that can live at once, so only a
 * slot left by a camera that is gone, after a level reload moved the pool, is ever taken over. */
enum { CAMERA_HUD_BUFFERS = 3 };

typedef struct CameraHudSlot {
    const void *camera;
    uint64_t stored;
    float matrix[CAMERA_HUD_BUFFERS][16];
    bool built[CAMERA_HUD_BUFFERS];
} CameraHudSlot;

static CameraViewState s_viewStates[COM_SEAT_MAX];
/* The surface each seat renders into: window 0 shares the reference surface, any other id is a dedicated surface. */
static Com_SplitSeatSurface s_seatSurfaces[COM_SEAT_MAX];
static int s_activePlayer = -1;

/* The scissor of a view is 16 bit, so a surface side beyond that range has no rectangle. */
static bool camera_surface_side_fits(float side) {
    return side > 0.0f && side <= (float)INT16_MAX;
}

/**
 * Gives a seat a surface of its own, or hands it back to the shared reference surface.
 * @param seat Zero based seat below COM_SEAT_MAX.
 * @param window OS window id of the dedicated surface, 0 for the shared reference surface.
 * @param width Width of the dedicated surface in pixels, ignored for window 0.
 * @param height Height of the dedicated surface in pixels, ignored for window 0.
 */
void Camera_SeatSurfaceSet(int seat, int window, float width, float height) {
    const bool noSeat = seat < 0 || seat >= COM_SEAT_MAX;
    const bool noArea = window != 0 && !(camera_surface_side_fits(width) && camera_surface_side_fits(height));
    if (noSeat || window < 0 || noArea) {
        G_Fatal("seat %d refuses the surface of window %d size %gx%g", seat, window, (double)width, (double)height);
    }
    const f32 surfaceWidth = window ? width : 0.0f;
    s_seatSurfaces[seat] = (Com_SplitSeatSurface){window, surfaceWidth, window ? height : 0.0f};
}
/* Each slot stands alone, so a matrix handed out stays where it is while the table grows. */
static CameraHudSlot **s_hudSlots;
static int s_hudSlotCount;
static int s_hudSlotRoom;
static const float k_identityModelview[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

/**
 * Gives the view state the camera solved for a player this frame.
 * @param player Zero based player index.
 * @return The state, or null when the index is out of range or the player has no solved view.
 */
const CameraViewState *Camera_ViewState(int player) {
    if (player < 0 || player >= COM_SEAT_MAX || !s_viewStates[player].valid) {
        return NULL;
    }
    return &s_viewStates[player];
}

const CameraViewState *Camera_ActiveViewState(void) {
    return Camera_ViewState(s_activePlayer);
}

/**
 * Gives the player index that owns a camera.
 * @param camera The gameplay camera.
 * @return Zero based player index.
 */
int Camera_PlayerOf(const void *camera) {
    return camera_owner_port(find_owner(camera));
}

/**
 * Gives the float HUD projection built for a camera and lighting buffer.
 * @param camera The gameplay camera.
 * @param index Lighting buffer index.
 * @return Sixteen floats, or null when none was built for that camera and index.
 */
const float *Camera_HudProjection(const void *camera, int index) {
    if (index < 0 || index >= CAMERA_HUD_BUFFERS) {
        return NULL;
    }
    for (int slot = 0; slot < s_hudSlotCount; slot++) {
        if (s_hudSlots[slot]->camera == camera && s_hudSlots[slot]->built[index]) {
            return s_hudSlots[slot]->matrix[index];
        }
    }
    return NULL;
}

/**
 * Keeps the float HUD projection of a camera for Camera_HudProjection. A new camera takes a new slot until every
 * camera has two, then the slot stored longest ago.
 * @param camera The gameplay camera.
 * @param index Lighting buffer index.
 * @param matrix Sixteen floats to keep.
 */
static void camera_store_hud_projection(const void *camera, int index, const float *matrix) {
    static uint64_t stores;
    CameraHudSlot *claimed = 0;
    CameraHudSlot *oldest = 0;
    if (index < 0 || index >= CAMERA_HUD_BUFFERS) {
        G_Fatal("camera HUD projection buffer %d does not exist", index);
    }
    for (int slot = 0; slot < s_hudSlotCount && claimed == 0; slot++) {
        if (s_hudSlots[slot]->camera == camera) {
            claimed = s_hudSlots[slot];
        } else if (oldest == 0 || s_hudSlots[slot]->stored < oldest->stored) {
            oldest = s_hudSlots[slot];
        }
    }
    if (claimed == 0) {
        /* The views of the players and the rendering camera. */
        const int wanted = 2 * ((int)g_gameSession.players->active.count + 1);
        if (s_hudSlotCount < wanted) {
            s_hudSlots = camera_grow(s_hudSlots, &s_hudSlotRoom, s_hudSlotCount + 1, sizeof *s_hudSlots);
            claimed = calloc(1, sizeof *claimed);
            if (claimed == 0) {
                /* invariant: the host holds a few bytes for each view it lists */
                G_Fatal("no memory for the HUD projection of a view");
            }
            s_hudSlots[s_hudSlotCount++] = claimed;
        } else {
            claimed = oldest;
        }
    }
    if (claimed->camera != camera) {
        *claimed = (CameraHudSlot){.camera = camera};
    }
    claimed->stored = ++stores;
    memcpy(claimed->matrix[index], matrix, sizeof claimed->matrix[index]);
    claimed->built[index] = true;
}

void Camera_DrawViewportOverlays(GameplayCamera *entity) {
    SharedPlayer *owner;
    u8 color[4];
    s32 i;

    owner = find_owner(entity);
    if (owner == 0) {
        return;
    }
    if ((u32)owner->actor.motionState & 0x1000U) {
        color[0] = ((GameplayCamera *)entity)->color[0];
        color[1] = ((GameplayCamera *)entity)->color[1];
        color[2] = ((GameplayCamera *)entity)->color[2];
        color[3] = ((GameplayCamera *)entity)->color[3];
        if (g_playerSequenceCompletionPending != 0) {
            for (i = 0; i < 4; i++) {
                color[i] = g_playerSequenceSavedViewBytes[i];
            }
        }
        if ((u32)g_gameSettings.flags & 0x4000U) {
            for (i = 0; i < 3; i++) {
                color[i] = (u8)((u32)color[i] >> 3U);
            }
        }
        DrawColorRectangle(&g_gameSession, color, (s32)entity->viewLeft, (s32)entity->viewTop,
                           (s32)(entity->viewLeft + entity->viewWidth), (s32)(entity->viewTop + entity->viewHeight));
    }
    if (Cinema_IsSequenceInWindow() == 0 && IsModeThirteen() != 0) {
        Playerai_UpdateViewPlayerProjection((void *)g_gameSession.menu, entity);
    }
    Cinema_DrawSequenceOverlay(entity);
}

/* 80233920_2.CPP */
extern u32 g_gameLoopFrameCount;

/* Animate the shared light colors and direction, and both actor tint colors. */
#if defined(VERSION_US_REV1)
const unsigned int k_CameraZeroWords[1] = {
    0x00000000,
};
#endif
void Camera_AnimateViewColorsAndLight(GameplayCamera *actor) {
    CVector3 direction;
    f32 phaseScale;
    f32 ambientScale;
    f32 ambient;
    f32 diffuse;
    f32 red;
    f32 green;
    f32 blue;
    s32 channel;
    s8 redByte;
    s8 greenByte;
    s8 blueByte;

    phaseScale = 1.0f;
    channel = 0;
    ambientScale = phaseScale;
    do {
        ambient = (ambientScale * (sinf(
            phaseScale * (f32) g_gameLoopFrameCount * ((f32) (channel + 2) * 4.0f) *
            0.01745329424738884f) * 16.0f)) + 16.0f + 48.0f;
        g_playerModelLighting[0].ambientCopy[channel] = g_playerModelLighting[0].ambient[channel] = (u8)(u32)ambient;
        diffuse = (((sinf(
            phaseScale * (f32) g_gameLoopFrameCount * ((f32) (channel + 2) * 4.0f) *
            0.01745329424738884f) * 64.0f) + 255.0f) - 64.0f) - 1.0f;
        g_playerModelLighting[0].diffuseCopy[channel] = g_playerModelLighting[0].diffuse[channel] = (u8)(u32)diffuse;
        channel += 1;
    } while (channel < 3);
    direction.x = sinf((f32) (g_gameLoopFrameCount * 6) * 0.01745329424738884f);
    direction.y = sinf((f32) (g_gameLoopFrameCount * 8) * 0.01745329424738884f);
    direction.z = cosf((f32) (g_gameLoopFrameCount * 10) * 0.01745329424738884f);
    Graphu64_NormalizeVec3(&direction.x);
    direction.x *= 120.0f;
    direction.y *= 120.0f;
    direction.z *= 120.0f;
    {
        g_playerModelLighting[0].direction[0] = (s8)Game_F32ToU32(direction.x);
        g_playerModelLighting[0].direction[1] = (s8)Game_F32ToU32(direction.y);
        g_playerModelLighting[0].direction[2] = (s8)Game_F32ToU32(direction.z);
    }
    red = (sinf(2.0f * (phaseScale * (f32) g_gameLoopFrameCount) * 0.06981317698955536f) * 64.0f) + 128.0f;
    redByte = (s8)((u32)red & 0xF8U);
    actor->color[0] = (u8)redByte;
    actor->secondaryColor[0] = (u8)redByte;
    green = (sinf(phaseScale * (f32) g_gameLoopFrameCount * 0.20943953096866608f) * 64.0f) + 128.0f;
    greenByte = (s8)((u32)green & 0xF8U);
    actor->color[1] = (u8)greenByte;
    actor->secondaryColor[1] = (u8)greenByte;
    blue = (sinf(phaseScale * (f32) g_gameLoopFrameCount * 0.27925270795822144f) * 64.0f) + 128.0f;
    blueByte = (s8)((u32)blue & 0xF8U);
    actor->color[2] = (u8)blueByte;
    actor->secondaryColor[2] = (u8)blueByte;
}

/* 80233920_3.CPP */

/* The light and fog values a camera blends toward. */
typedef struct CameraEnvironment {
    u8 color[4];
    u32 fogNear;
    f32 farPlane;
    f32 fieldOfView;
} CameraEnvironment;

/* The record of the ground the camera stands over, or the level's default off the ground; null when it has none. */
static const ColorBlendRecord *camera_environment_record(u16 *key) {
    if (key != 0) {
        return (const ColorBlendRecord *)Scene_GetModelRecordByIndexPointer(&g_world, key);
    }
    if (g_world.mode == 0) {
        return 0;
    }
    return (const void *)((u8 *)GetPackSection(((void *)(g_world.modelSections)), 0) + 8);
}

/* True while the state of the player who owns the camera holds the tint of the ground. */
static bool camera_tint_held(const GameplayCamera *camera) {
    const SharedPlayer *owner = find_owner(camera);
    if (owner == 0) {
        return false;
    }
    return ((u32)owner->stateTimer & 0x40U) || ((u32)owner->actor.motionState & (0x1000U | 0x20000U));
}

/* Remembers what the camera shows now as the start of the blend toward the ground it moved onto. */
static void camera_begin_blend(GameplayCamera *camera, u16 key, bool held) {
    camera->blendTime = (camera->lastKey == -1 || held) ? 1.0f : 0.0f;
    camera->lastKey = key;
    for (s32 i = 0; i < 4; i++) {
        camera->secondaryColor[i] = camera->color[i];
    }
    camera->previousFarPlane = camera->farPlane;
    camera->previousFogNear = camera->fogNear;
    camera->previousFieldOfView = camera->verticalFieldOfView;
}

static CameraEnvironment camera_environment_target(const ColorBlendRecord *rec, bool held) {
    if (held) {
        return (CameraEnvironment){
            .color = {rec->heldColor[0], rec->heldColor[1], rec->heldColor[2], rec->heldColor[3]},
            .fogNear = rec->heldN,
            .farPlane = rec->heldA,
            .fieldOfView = rec->heldB};
    }
    return (CameraEnvironment){.color = {rec->color[0], rec->color[1], rec->color[2], 0},
                               .fogNear = rec->n,
                               .farPlane = rec->a,
                               .fieldOfView = rec->b};
}

static void camera_advance_blend(GameplayCamera *camera, f32 period) {
    if (g_gameLoopFrameCount == 0 || !(period > 0.0f)) {
        camera->blendTime = 1.0f;
        return;
    }
    f32 progress = camera->blendTime + g_frameElapsedTime / (period * 15.0f);
    if (1.0f < progress) {
        progress = 1.0f;
    }
    camera->blendTime = progress;
}

/* Eases the camera toward the target, the channels clamped to [0, 255] and the fog to [0, 995]. */
static void camera_apply_blend(GameplayCamera *camera, const CameraEnvironment *target) {
    const f32 t = camera->blendTime;
    const f32 k = t * (t * -2.0f) * t + t * (t * 3.0f);
    f32 farPlane = target->farPlane;

    for (s32 i = 0; i < 4; i++) {
        const f32 channel =
            (f32)camera->secondaryColor[i] + k * ((f32)target->color[i] - (f32)camera->secondaryColor[i]);
        const f32 bounded = 255.0f < channel ? 255.0f : channel;
        camera->color[i] = (u8)(u32)(bounded < 0.0f ? 0.0f : bounded);
    }
    const f32 fogNear = (f32)camera->previousFogNear + k * ((f32)target->fogNear - (f32)camera->previousFogNear);
    const f32 boundedNear = 995.0f < fogNear ? 995.0f : fogNear;
    camera->fogNear = (s32)(u32)(boundedNear < 0.0f ? 0.0f : boundedNear);

    if (camera->zoomBlend > 0.0f) {
        farPlane += camera->zoomBlend * 1024.0f;
    }
    camera->farPlane = camera->previousFarPlane + k * (farPlane - camera->previousFarPlane);
    camera->verticalFieldOfView =
        camera->previousFieldOfView + k * (target->fieldOfView - camera->previousFieldOfView);
}

void Camera_BlendEnvironmentColors(GameplayCamera *self) {
    u16 *key = ((u16 *)(self->floorPoly));
    const ColorBlendRecord *rec = camera_environment_record(key);

    if (rec == 0) {
        return;
    }
    const bool held = camera_tint_held(self);
    const bool newGround = key != 0 && *key != self->lastKey;
    const bool heldGround = key != 0 && held;
    if (newGround || heldGround) {
        camera_begin_blend(self, *key, held);
    }
    const CameraEnvironment target = camera_environment_target(rec, held);
    camera_advance_blend(self, rec->period);
    camera_apply_blend(self, &target);
}

/* 800C81A4.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800C81A4 */
#endif

/* 80233920_4.CPP */
extern void MultiplyQuaternions(void*,void*,void*);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis*);
extern void Graphu64_MultiplyAffineMatrices(f32*,f32*,f32*);
/* The camera position is passed as a three-word CVector3 value. */

void Camera_BuildShakenViewTransform(void *cameraTransform) {
    GameplayCamera *actor = cameraTransform;
    Rotation q18,q28,q38,q48,q58;
    f32 m68[16],mA8[16],mE8[16],m128[16],m168[16],m1A8[16];
    CVector3 viewMotionOffsets,result,transformed;
    CVector3 samplePos;
    f32 zero,cosineInput;
    CShake *effect;
    f32 *baseQuaternion;
    f32 *matrix;
    f32 rollHalfAngle;
    f32 pitchHalfAngle;
    f32 sequenceAngleScale;
    f32 gameplayAngleScale;
    f32 rollHalfSine;
    f32 pitchHalfSine;
    f32 yawHalfSine;
    f32 sequenceRollHalfSine;
    f32 sequencePitchHalfSine;
    f32 sequenceYawHalfSine;
    f32 adjustedPitch;
    f32 adjustedRoll;
    void *combinedQuaternion;

    if (actor->dirty != 0) {
        samplePos.x = actor->floorSampleX;
        samplePos.y = actor->floorSampleY;
        samplePos.z = actor->floorSampleZ;
        adjustedPitch = actor->lensFlareInputTwo;
        adjustedRoll = actor->lensFlareInputFour;
        if (Cinema_IsSequenceInWindow() == 0) {
            Gsky_GetFloorSurfaceShake(cameraTransform, &viewMotionOffsets);
            adjustedRoll += viewMotionOffsets.z;
            gameplayAngleScale = g_cameraGameplayAngleScale;
            rollHalfAngle = adjustedRoll * gameplayAngleScale;
            adjustedPitch += viewMotionOffsets.x;
            rollHalfSine = sinf(rollHalfAngle);
            pitchHalfAngle = adjustedPitch * gameplayAngleScale;
            g_turretAimSine = rollHalfSine;
            q38.word[0] = 0;
            q38.word[1] = 0;
            q38.f[2] = rollHalfSine;
            q38.f[3] = cosf(rollHalfAngle);
            pitchHalfSine = sinf(pitchHalfAngle);
            g_turretAimSine = pitchHalfSine;
            q18.f[0] = pitchHalfSine;
            q18.word[1] = 0;
            q18.word[2] = 0;
            q18.f[3] = cosf(pitchHalfAngle);
            combinedQuaternion = &actor->billboardQuaternion;
            yawHalfSine = sinf((actor->lensFlareInputOne + actor->lensFlareInputThree) * gameplayAngleScale);
            q28.word[0] = 0;
            q28.f[1] = yawHalfSine;
            q28.word[2] = 0;
            cosineInput = ((actor->lensFlareInputOne + actor->lensFlareInputThree) * gameplayAngleScale);
            g_turretAimSine = yawHalfSine;
            baseQuaternion = actor->floorSampleData.f;
            q28.f[3] = cosf(cosineInput);
            MultiplyQuaternions(q48.f, q18.f, q28.f);
            MultiplyQuaternions(combinedQuaternion, q48.f, baseQuaternion);
            MultiplyQuaternions(&actor->orientation, q38.f, combinedQuaternion);
            MultiplyQuaternions(q58.f, q38.f, q48.f);
            MatrixFromQuaternion(q58.f, m68);
            zero=0.0f;
            Graphu64_BuildTranslationMatrix(mA8, zero, actor->floorHeightOffset, zero);
            MatrixFromQuaternion(baseQuaternion, mE8);
            result.x = zero;
            result.y = zero;
            result.z = zero;
            Camera_AccumulateDistanceScaledShake(&actor->shake, actor->shake.m_vPos, &result);
            Weapon_UpdateShakeAxis(&actor->shake.x);
            Weapon_UpdateShakeAxis(&actor->shake.y);
            Weapon_UpdateShakeAxis(&actor->shake.z);
            if (cameraTransform != &g_gameSession.players->rendering) {
                effect = ((CShake *)g_gameSession.players->spareList.head);
                if (effect != 0) {
                    do {
                        Camera_AccumulateDistanceScaledShake(effect, samplePos, &result);
                        effect = ((CShake *)(effect->next));
                    } while (effect != 0);
                }
            }
            Graphu64_MultiplyAffineMatrices(m168, m68, mE8);
            Graphu64_TransformPoint(m168, &result, &transformed);
            Graphu64_MultiplyAffineMatrices(m168, m68, mA8);
            matrix = m1A8;
            Graphu64_MultiplyAffineMatrices(matrix, m168, mE8);
            Graphu64_BuildTranslationMatrix(m128,
                samplePos.x + transformed.x,
                samplePos.y + viewMotionOffsets.y + transformed.y,
                samplePos.z + transformed.z);
            Graphu64_MultiplyAffineMatrices(actor->viewOrient, matrix, m128);
        } else {
            cosineInput = actor->lensFlareInputFour;
            sequenceAngleScale = g_cameraSequenceAngleScale;
            sequenceRollHalfSine = sinf(cosineInput * sequenceAngleScale);
            q38.word[0] = 0;
            q38.word[1] = 0;
            q38.f[2] = sequenceRollHalfSine;
            cosineInput = (actor->lensFlareInputFour * sequenceAngleScale);
            g_turretAimSine = sequenceRollHalfSine;
            q38.f[3] = cosf(cosineInput);
            sequencePitchHalfSine = sinf(actor->lensFlareInputTwo * sequenceAngleScale);
            q18.f[0] = sequencePitchHalfSine;
            q18.word[1] = 0;
            q18.word[2] = 0;
            cosineInput = (actor->lensFlareInputTwo * sequenceAngleScale);
            g_turretAimSine = sequencePitchHalfSine;
            q18.f[3] = cosf(cosineInput);
            sequenceYawHalfSine = sinf((actor->lensFlareInputOne + actor->lensFlareInputThree) * sequenceAngleScale);
            q28.word[0] = 0;
            q28.f[1] = sequenceYawHalfSine;
            q28.word[2] = 0;
            cosineInput = ((actor->lensFlareInputOne + actor->lensFlareInputThree) * sequenceAngleScale);
            g_turretAimSine = sequenceYawHalfSine;
            q28.f[3] = cosf(cosineInput);
            MultiplyQuaternions(q48.f, q18.f, q28.f);
            memcpy(&actor->billboardQuaternion, q48.f, sizeof(actor->billboardQuaternion));
            MultiplyQuaternions(&actor->orientation, q38.f, &actor->billboardQuaternion);
            MatrixFromQuaternion(q48.f, m68);
            Graphu64_BuildTranslationMatrix(m128, samplePos.x, samplePos.y, samplePos.z);
            Graphu64_MultiplyAffineMatrices(actor->viewOrient, m68, m128);
        }

        actor->cached.x = adjustedPitch;
        actor->cached.z = adjustedRoll;
        actor->cached.y = actor->lensFlareInputOne;
    }
}

/* 800C82E8.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CameraEncodedWords[2] = {
    0.5f, 0.5f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_CameraEncodedWordsBlock7_Camera.c */
const float k_CameraEncodedWordsBlock7[2] = {
    0.5f, 0.5f,
};
#endif

/* 80233920_5.CPP */
/* Rebuilds a camera's view volume when it is active: the eye and the four far corners at depth 0x528 come
 * either from the field of view 0x530 and aspect 0x70 (a perspective camera, radius the slant distance to
 * the far plane) or, while the global orthographic flag is set, from half the view extents 0x74 and 0x78
 * (radius the corner distance); the corners are transformed by the view matrix at 0x160 into 0x260, the
 * clip planes at 0x2F0 and the bounds at 0x350 are rebuilt from them, and a box around the eye of that
 * radius (half again as tall) is stored at 0x368. */


extern void Graphu64_TransformPoints(void *, CVector3 *, CVector3 *, s32);
extern void Visdata_BuildFrustumPlanes(void *, CVector3 *, CVector3 *, CVector3 *, CVector3 *, CVector3 *);
extern void Region_ComputePointBounds(void *, s32, CVector3 *);

static void camera_update_frustum_bounds(GameplayCamera *camera, int custom_fov) {
    CVector3 pts[5];
    CVector3 *out;
    f32 radius;
    f32 height;

    if (camera->dirty == 0) {
        return;
    }
    if (g_gameSettings.local == 0 && !custom_fov) {
        const float half = Camera_CullHalfAngle(camera->verticalFieldOfView * camera->aspect *
                                                g_cameraFrustumAngleConstants[0]);
        radius = camera->farPlane / cosf(half);
        pts[0].x = 0.0f;
        pts[0].y = 0.0f;
        pts[0].z = 0.0f;
        pts[1].x = radius * sinf(half);
        pts[1].y = pts[1].x / camera->aspect;
        pts[1].z = -camera->farPlane;
        pts[2].x = -pts[1].x;
        pts[2].y = pts[1].y;
        pts[2].z = pts[1].z;
        pts[3].x = pts[1].x;
        pts[3].y = -pts[1].y;
        pts[3].z = pts[1].z;
        pts[4].x = -pts[1].x;
        pts[4].y = -pts[1].y;
        pts[4].z = pts[1].z;
    } else {
        pts[0].x = 0.0f;
        pts[0].y = 0.0f;
        pts[0].z = 0.0f;
        const f32 extent_scale = g_cameraFrustumAngleConstants[1];
        pts[1].x = camera->farHalfWidth * extent_scale;
        pts[1].y = camera->farHalfHeight * extent_scale;
        pts[1].z = -camera->farPlane;
        pts[2].x = -pts[1].x;
        pts[2].y = pts[1].y;
        pts[2].z = pts[1].z;
        pts[3].x = pts[1].x;
        pts[3].y = -pts[1].y;
        pts[3].z = pts[1].z;
        pts[4].x = -pts[1].x;
        pts[4].y = -pts[1].y;
        pts[4].z = pts[1].z;
        radius = sqrtf(pts[1].x * pts[1].x + pts[1].y * pts[1].y + pts[1].z * pts[1].z);
    }
    {
        /* A window wider than 4:3 shows more world at its sides (Hor+); a narrower window shows more above and below
           (Vert+). Cull for that full picture so no visible edge pops geometry early. */
        f32 x = pts[1].x;
        f32 y = pts[1].y;
        if (Camera_CullExtents(camera->farPlane, camera->fovY, camera->aspect, &x, &y)) {
            pts[1].x = pts[3].x = x;
            pts[2].x = pts[4].x = -x;
            pts[1].y = pts[2].y = y;
            pts[3].y = pts[4].y = -y;
            radius = sqrtf(pts[1].x * pts[1].x + pts[1].y * pts[1].y + pts[1].z * pts[1].z);
        }
    }
    out = &camera->corners[0];
    Graphu64_TransformPoints(camera->viewOrient, pts, out, 5);
    Visdata_BuildFrustumPlanes(camera->clipPlanes, out, out + 1, out + 2, out + 3, out + 4);
    Region_ComputePointBounds(camera->clipBounds, 5, out);
    height = radius * g_cameraFrustumHeightScale;
    camera->volumeBounds[0].x = camera->corners[0].x - radius;
    camera->volumeBounds[1].x = camera->corners[0].x + radius;
    camera->volumeBounds[0].y = camera->corners[0].y - height;
    camera->volumeBounds[1].y = camera->corners[0].y + height;
    camera->volumeBounds[0].z = camera->corners[0].z - radius;
    camera->volumeBounds[1].z = camera->corners[0].z + radius;
}

void Camera_UpdateFrustumBounds(GameplayCamera *camera)
{
    camera_update_frustum_bounds(camera, 0);
}

/* 800C82F0.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CameraEncodedWordsBlock1[3] = {
    0.008726647f, 0.5f, 1.5f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_CameraEncodedWordsBlock8_Camera.c */
const float k_CameraEncodedWordsBlock8[3] = {
    0.008726647f, 0.5f, 1.5f,
};
#endif

/* 80233920_6.CPP */
struct CShakeAxis_t;
extern u32 Weapon_UpdateShakeAxis(struct CShakeAxis_t *state);

int Cinema_IsSequenceInWindow(void);
f32 Cinema_GetSequenceResponse(void);
void Graphu64_InvertAffineMatrix(f32 *, f32 *);
void Graphu64_MultiplyAffineMatrices(f32 *, f32 *, f32 *);
void Graphu64_MultiplyMatrices(f32 *, f32 *, f32 *);
void GraphU64_PackFixedMatrix(f32 *, void *);
void Graphu64_IdentityMatrix(void *);
void Graphu64_ClampMatrixToFixedRange(f32 *);
void Graphu64_BuildScaleMatrix(void *, f32, f32, f32);
extern void CopyMatrix(void *, void *);
extern void Graphu64_GetMatrixTranslation(void *, void *);
void BuildYawMatrix(void *, f32);
void PitchMatrix(void *, f32);
void YawMatrix(void *, f32);
extern void MatrixFromQuaternion(f32 *, f32 *);

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
f32 Region_GetPolygonHeight(void *, f32, f32);

extern s32 g_lightingBufferIndex;

typedef struct CameraWeaponProjection {
    const GameplayCamera *camera;
    f32 fovy; /* sizes the particles of the weapon, before the fit to the surface */
    f32 matrix[16];
} CameraWeaponProjection;

/* The weapon projections of one camera, alive for the same two frame buffers as its world projection. */
typedef struct CameraWeaponSlot {
    CameraWeaponProjection buffers[2];
} CameraWeaponSlot;

/* One per camera index. Each stands alone, so a projection handed out stays where it is while the table grows. */
static CameraWeaponSlot **s_weaponSlots;
static int s_weaponSlotRoom;

/* The viewport division of the views that share the reference surface. Two views divide as the 2 PLAYER SCREEN option
 * says, any other count follows the surface shape. */
static Com_SurfaceDivision Camera_ViewSpec(int views) {
    Com_SurfaceDivision spec = {0};
    spec.width = (float)g_hudReferenceViewportWidth;
    spec.height = (float)g_hudReferenceViewportHeight;
    spec.safe = (Com_SurfaceEdges){g_cameraViewportLeftInset, g_cameraViewportTopInset, g_cameraViewportRightInset,
                                   g_cameraViewportBottomInset};
    spec.ideal_cell_aspect = CAMERA_BASE_ASPECT;
    if (Com_SplitApplyLayout(G_OptionInt("g_twoPlayerLayout"), views, &spec) != COM_SPLIT_OK) {
        G_Fatal("g_twoPlayerLayout holds %d, which names no two player layout", G_OptionInt("g_twoPlayerLayout"));
    }
    spec.count = views;
    return spec;
}

/* Plans the grid of a view count. A count that does not divide its grid is a fault of the caller. */
static void Camera_PlanViews(int views, MoTechViewportGridLayout *grid) {
    const Com_SurfaceDivision spec = Camera_ViewSpec(views);
    if (Com_SurfaceDivide(&spec, grid, NULL) != COM_SURFACE_OK) {
        G_Fatal("the viewport division of %d views is refused", views);
    }
}

/* The aspect the projection of each view is built for: the whole surface's for one view or none, and the grid's cell
 * shape for several. */
static float Camera_ViewAspect(int views) {
    MoTechViewportGridLayout grid;
    if (views < 2) {
        return CAMERA_BASE_ASPECT;
    }
    Camera_PlanViews(views, &grid);
    return Com_SurfaceGridAspect(&grid, CAMERA_BASE_ASPECT);
}

/* True while the views leave a cell of their grid empty, which the framing transition clears every frame. */
static bool Camera_ViewsLeaveGap(int views) {
    MoTechViewportGridLayout grid;
    if (views < 2) {
        return false;
    }
    Camera_PlanViews(views, &grid);
    return grid.last_columns < grid.columns;
}

/* The views of the owner that divide the reference surface: every active view whose seat holds no surface of its own. */
static int Camera_SharedViews(const struct ScreenMessageOwner *state) {
    int shared = 0;
    for (const GameplayCamera *view = (const GameplayCamera *)state->active.head; view != 0;
         view = (const GameplayCamera *)view->next) {
        shared += s_seatSurfaces[camera_owner_port(find_owner(view))].window == 0;
    }
    return shared;
}

/* The aspect the projection of a camera is built for: the base aspect of a seat with a surface of its own, the contract
 * of a dedicated target, and the grid cell shape of the shared views for every other seat. The ownerless rendering camera has
 * the whole picture, however many views divide a paused match. */
static float Camera_SeatAspect(const GameplayCamera *camera) {
    if (camera == &g_gameSession.players->rendering) {
        return CAMERA_BASE_ASPECT;
    }
    const int seat = camera_owner_port(find_owner(camera));
    if (s_seatSurfaces[seat].window != 0) {
        return CAMERA_BASE_ASPECT;
    }
    return Camera_ViewAspect(Camera_SharedViews(g_gameSession.players));
}

/* The aspect of the surface a camera's picture fills. A player camera takes the pixels of its seat's own window or of the
 * render target, which already has the shape r_aspectRatio names. The ownerless rendering camera draws the menu previews,
 * which are laid out on the authored 4:3 frame, so it keeps the base aspect. */
static float Camera_FilledAspect(const GameplayCamera *camera) {
    if (camera == &g_gameSession.players->rendering) {
        return CAMERA_BASE_ASPECT;
    }
    const int seat = camera_owner_port(find_owner(camera));
    float width = s_seatSurfaces[seat].width;
    float height = s_seatSurfaces[seat].height;
    if (s_seatSurfaces[seat].window == 0) {
        uint32_t targetW = 0, targetH = 0;
        if (!Sys_RenderTargetSize(&targetW, &targetH)) {
            G_Fatal("the camera has no render target to take its aspect from");
        }
        width = (float)targetW;
        height = (float)targetH;
    }
    if (!(width > 0.0f) || !(height > 0.0f)) {
        G_Fatal("a %g by %g surface has no aspect", (double)width, (double)height);
    }
    return width / height;
}

/* Solves the rectangle of every active view through the seat and surface contract: one shared surface of the
 * reference size, one seat per view in list order. A short last row, the third view of three, stands where the
 * 3 PLAYER LAYOUT option places it. */
static void Camera_SolveViewRects(struct ScreenMessageOwner *state) {
    const int views = (int)state->active.count;
    static Com_SplitRoute route;
    static int *ports;
    static int portRoom;
    int shared = 0;
    Com_SurfaceDivision spec;
    GameplayCamera *view = (GameplayCamera *)state->active.head;
    if (views < 1) {
        return;
    }
    ports = camera_grow(ports, &portRoom, views, sizeof *ports);
    for (int i = 0; i < views && view != 0; i++, view = (GameplayCamera *)view->next) {
        ports[i] = camera_owner_port(find_owner(view));
        shared += s_seatSurfaces[ports[i]].window == 0;
    }
    view = (GameplayCamera *)state->active.head;
    spec = Camera_ViewSpec(shared);
    if (shared >= 2 && Com_SplitApplyPlacement(G_OptionInt("g_threePlayerLayout"), &spec) != COM_SPLIT_OK) {
        G_Fatal("g_threePlayerLayout %d cannot place %d views", G_OptionInt("g_threePlayerLayout"), shared);
    }
    if (Com_SplitRouteViews(&route, spec, s_seatSurfaces, ports, views, (float)g_hudReferenceViewportWidth,
                            (float)g_hudReferenceViewportHeight, CAMERA_BASE_ASPECT) != COM_SPLIT_OK) {
        G_Fatal("the seat surface map of %d views is refused", views);
    }
    for (int i = 0; i < views && view != 0; i++) {
        Com_SurfaceTarget target;
        if (Com_SplitTarget(&route, i, &target) != COM_SPLIT_OK) {
            G_Fatal("view %d has no surface target", i);
        }
        view->viewWidth = target.rect.width;
        view->viewHeight = target.rect.height;
        view->viewLeft = target.rect.left;
        view->viewTop = target.rect.top;
        view = (GameplayCamera *)view->next;
    }
}

/* The weapon projection of the camera's view. A negative index is a fault in the camera pool and stops the run. */
static CameraWeaponProjection *Camera_GetWeaponProjection(const GameplayCamera *camera) {
    const int index = (int)camera->index;
    if (index < 0) {
        /* invariant: the camera pool numbers its cameras from zero */
        G_Fatal("camera index %d is no view", index);
    }
    s_weaponSlots = camera_grow(s_weaponSlots, &s_weaponSlotRoom, index + 1, sizeof *s_weaponSlots);
    if (s_weaponSlots[index] == 0) {
        s_weaponSlots[index] = calloc(1, sizeof **s_weaponSlots);
        if (s_weaponSlots[index] == 0) {
            /* invariant: the host holds a few bytes for each view it lists */
            G_Fatal("no memory for the weapon projection of view %d", index);
        }
    }
    return &s_weaponSlots[index]->buffers[g_lightingBufferIndex];
}

void Sky_UpdateSceneEffects(void *scene, void *host);                  /* extern */

extern s32 g_lightingBufferIndex;
extern float g_frameElapsedTime;
extern s32 g_hudReferenceViewportWidth;
typedef struct CameraRuntimeMode CameraRuntimeModeView;
typedef struct Lights CameraFrameLights;


extern CameraModeCallback *g_cameraModeCallbacks[];

/* unable to generate initializer: unknown type; const */

/* Warning: Gap in callee-saved word stack region.
 * Saved: [0x268, 0x26c, 0x270, 0x274, 0x278, 0x27c, 0x280, 0x284, 0x288, 0x298, 0x29c, 0x2a8, 0x2ac, 0x2b0, 0x2b4], gap at: 0x28c. */
/* The player of the transient list whose view the camera is, or null for a camera nobody owns. */
static SharedPlayer *camera_transient_owner(const GameplayCamera *camera) {
    for (SharedPlayer *player = g_transientPlayerList; player != 0; player = player->next) {
        if ((GameplayCamera *)(player->view) == camera) {
            return player;
        }
    }
    return 0;
}

/* Runs the callback of the camera's mode; a cinematic drives the camera itself. */
static void camera_run_mode(GameplayCamera *camera) {
    if (Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    CameraModeCallback *modeCallback = g_cameraModeCallbacks[camera->mode];
    if (modeCallback != 0) {
        modeCallback(camera);
    }
}

/* A cinematic moves every player's camera along its track. */
static void camera_follow_sequence(GameplayCamera *camera) {
    if ((Cinema_IsSequenceInWindow() != 0) && (camera != &g_gameSession.players->rendering)) {
        Cinema_UpdateSequenceTrack(camera);
    }
}

/* Moves the camera into its shaken place and solves the world to view matrix from there. */
static void camera_solve_world_to_view(GameplayCamera *camera, f32 *worldToViewMatrix) {
    f32 referenceViewMatrix[16];
    f32 composedViewMatrix[16];
    f32 halfTurnMatrix[16];
    f32 inverseRotatedView[16];

    Camera_LookAt(referenceViewMatrix, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
    Camera_BuildShakenViewTransform(camera);
    if (Cinema_IsSequenceInWindow() == 0) {
        Weapon_UpdateShakeAxis(&camera->shake.x);
        Weapon_UpdateShakeAxis(&camera->shake.y);
        Weapon_UpdateShakeAxis(&camera->shake.z);
    }
    f32 *viewOrientationMatrix = (f32 *)(void *)camera->viewOrient;
    Graphu64_GetMatrixTranslation(viewOrientationMatrix, &camera->position.x);
    Graphu64_InvertAffineMatrix(camera->inverseViewOrient, viewOrientationMatrix);
    BuildYawMatrix(halfTurnMatrix, 3.1415927f);
    Graphu64_MultiplyAffineMatrices(composedViewMatrix, halfTurnMatrix, viewOrientationMatrix);
    Graphu64_InvertAffineMatrix(inverseRotatedView, composedViewMatrix);
    Graphu64_MultiplyAffineMatrices(worldToViewMatrix, inverseRotatedView, referenceViewMatrix);
}

/* A marked owner's view sways, unless the camera holds it still or a cinematic runs. */
static bool camera_bobs(const SharedPlayer *owner, const GameplayCamera *camera) {
    if (owner == 0 || !((u32)owner->stateTimer & 0x40U)) {
        return false;
    }
    return camera->bobSuppressed == 0 && Cinema_IsSequenceInWindow() == 0;
}

/* One axis of the sway: a stretch that swings above its floor and never passes 1. */
static f32 camera_bob_stretch(f32 amplitude, f32 phase, f32 floor) {
    const f32 stretch = (amplitude * 0.5f * (sinf(phase) + 1.0f)) + floor;
    return stretch > 1.0f ? 1.0f : stretch;
}

static void camera_update_bob(GameplayCamera *camera, const SharedPlayer *owner) {
    if (!camera_bobs(owner, camera)) {
        camera->stretchY = 1.0f;
        camera->stretchX = 1.0f;
        return;
    }
    camera->stretchX = camera_bob_stretch(camera->bobAmplitudeX, camera->bobPhaseX, 0.8f);
    camera->stretchY = camera_bob_stretch(camera->bobAmplitudeY, camera->bobPhaseY, 0.9f);
    camera->bobPhaseX = (f32)(camera->bobPhaseX + (g_frameElapsedTime * camera->bobRateX));
    camera->bobPhaseY = (f32)(camera->bobPhaseY + (g_frameElapsedTime * camera->bobRateY));
    f32 blend = owner->verticalSpeed * 2.5f;
    if (blend < 0.0f) {
        blend = 0.0f;
    } else if (blend > 1.0f) {
        blend = 1.0f;
    }
    Graphu64_EaseValueToward(&camera->bobAmplitudeX, 0.1f, 0.5f, g_frameElapsedTime);
    Graphu64_EaseValueToward(&camera->bobAmplitudeY, 0.05f, 0.5f, g_frameElapsedTime);
    const f32 rest = 1.0f - blend;
    Graphu64_EaseValueToward(&camera->bobRateX, (blend * 0.104719765f) + (rest * 0.06981318f), 0.16666667f,
                             g_frameElapsedTime);
    Graphu64_EaseValueToward(&camera->bobRateY, (blend * 0.087266475f) + (rest * 0.03490659f), 0.16666667f,
                             g_frameElapsedTime);
}

/* A kick stretches the view upright and eases back as its step runs to 50. */
static void camera_update_kick(GameplayCamera *camera) {
    const f32 previousStep = camera->kickStep;
    if (previousStep == 50.0f) {
        return;
    }
    camera->stretchY = ((50.0f - previousStep) * 0.08f) + 1.0f;
    camera->kickStep = previousStep + g_frameElapsedTime * 10.0f;
    if (camera->kickStep > 50.0f) {
        camera->kickStep = 50.0f;
    }
}

/* The angle of the frame in degrees: the cinematic's own, the menu's, the zoom's or the authored one. */
static f32 camera_frame_fovy(const GameplayCamera *camera, f32 zoomBlend, f32 zoomFov) {
    if (Cinema_IsSequenceInWindow() != 0) {
        return Cinema_GetSequenceResponse();
    }
    if (Camera_TakesMenuLens(G_FrontendActive(), G_FrontendModeOne() == 1,
                             g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0,
                             camera == &g_gameSession.players->rendering)) {
        return CAMERA_MENU_FOVY;
    }
    if (zoomBlend != 0.0f) {
        return (zoomBlend * (zoomFov - CAMERA_GAME_FOVY)) + CAMERA_GAME_FOVY;
    }
    return CAMERA_GAME_FOVY;
}

/* A cinematic skips the rectangle solve, so a camera that never had a rectangle takes the aspect of its seat. */
static f32 camera_frame_aspect(const GameplayCamera *camera) {
    if ((Cinema_IsSequenceInWindow() != 0) && (camera != &g_gameSession.players->rendering)) {
        if (camera->viewWidth > 0.0f && camera->viewHeight > 0.0f) {
            return camera->viewWidth / camera->viewHeight;
        }
    }
    return Camera_SeatAspect(camera);
}

/* The shape of the window a tour shows in, in pixels of the picture, or 0 for a camera that flies none: a cinematic over the whole
 * picture is a film, and keeps its lens. The window is a box of the reference screen, which the target stretches. */
static f32 camera_tour_aspect(const GameplayCamera *camera) {
    uint32_t targetW = 0, targetH = 0;
    if (Cinema_IsSequenceInWindow() == 0 || camera == &g_gameSession.players->rendering) {
        return 0.0f;
    }
    const f32 screenW = (f32)g_hudReferenceViewportWidth, screenH = (f32)g_hudReferenceViewportHeight;
    const bool sized = camera->viewWidth > 0.0f && camera->viewHeight > 0.0f;
    const bool whole = camera->viewWidth >= screenW && camera->viewHeight >= screenH;
    if (!sized || whole) {
        return 0.0f;
    }
    Hud_TargetSize(&targetW, &targetH);
    if (targetW == 0 || targetH == 0) {
        return 0.0f; /* a minimized window shows nothing */
    }
    return camera->viewWidth / screenW * (f32)targetW / (camera->viewHeight / screenH * (f32)targetH);
}

/* Only actor-owned world cameras take the player's angle, in play and behind the pause menu (the pause frontend is
 * active while the paused world keeps drawing). Menus and the separate HUD projection use the original angle, a
 * cinematic owns its lens for the whole sequence, and so does a camera that was set up away from the eyes of the player with a
 * lens of its own. */
static bool camera_custom_fovy(const GameplayCamera *camera, const SharedPlayer *owner, f32 *fovy) {
    const bool own_lens = camera->bobSuppressed == 1 && camera->zoomBlend != 0.0f;
    if (owner == 0 || own_lens) {
        return false;
    }
    if (G_FrontendActive() && g_gameSession.simFrozen == 0 && g_gameSession.matchPaused == 0) {
        return false;
    }
    if (Cinema_IsSequenceInWindow() != 0 || Cinema_IsSequenceActive() != 0) {
        return false;
    }
    return Camera_GameplayFovy(camera_owner_port(owner), camera->zoomBlend, camera->zoomFov, fovy);
}

/* What a projection of the frame is built from. */
typedef struct CameraLens {
    f32 fovy;
    f32 aspect;
    f32 zoomBlend;
} CameraLens;

/* Builds the flipped view projection of a lens with the camera's near and far planes. */
static void camera_compose_projection(GameplayCamera *camera, const CameraLens *lens, u16 *perspNorm,
                                      f32 *worldToViewMatrix, f32 *out) {
    f32 perspective[16];
    f32 composedViewMatrix[16];
    f32 horizontalFlipMatrix[16];

    Camera_Perspective(perspective, perspNorm, lens->fovy, lens->aspect, CAMERA_NEAR_PLANE, camera->farPlane,
                       1.0f - (lens->zoomBlend * 0.95f));
    Graphu64_BuildScaleMatrix(horizontalFlipMatrix, -1.0f, 1.0f, 1.0f);
    Graphu64_MultiplyMatrices(composedViewMatrix, worldToViewMatrix, perspective);
    Graphu64_MultiplyMatrices(out, composedViewMatrix, horizontalFlipMatrix);
}

/* Keeps the cartridge's zoom, bob and kick on the held weapon, at its edge of the picture. Both lenses use the same
 * depth terms, so they share perspNorm. */
static void camera_update_weapon_projection(GameplayCamera *camera, const CameraLens *lens, bool fitted,
                                            f32 filledAspect, f32 *worldToViewMatrix) {
    CameraWeaponProjection *weaponProjection = Camera_GetWeaponProjection(camera);
    if (!fitted) {
        if (weaponProjection->camera == camera) {
            weaponProjection->camera = 0;
        }
        return;
    }
    CameraLens weapon = *lens;
    Camera_FitLens(filledAspect, &weapon.fovy, &weapon.aspect);
    camera_compose_projection(camera, &weapon, 0, worldToViewMatrix, weaponProjection->matrix);
    Camera_AnchorWeapon(weaponProjection->matrix, filledAspect);
    Graphu64_ClampMatrixToFixedRange(weaponProjection->matrix);
    weaponProjection->fovy = lens->fovy;
    weaponProjection->camera = camera;
}

static void camera_apply_sequence_far_plane(GameplayCamera *camera) {
    if (Cinema_IsSequenceInWindow() == 0) {
        return;
    }
    const s32 sequenceFarPlane = (s32)(Cinema_GetScaledSequenceValue());
    if (sequenceFarPlane > 0) {
        camera->farPlane = (f32)sequenceFarPlane;
    }
}

/* Builds the world projection of the camera and records it for interpolation. */
static void camera_build_world_projection(GameplayCamera *camera, const CameraLens *lens, f32 *worldToViewMatrix) {
    f32 *viewProjectionMatrix = (f32 *)(void *)camera->viewProjection;
    camera_compose_projection(camera, lens, &camera->perspNorm, worldToViewMatrix, viewProjectionMatrix);
    Graphu64_ClampMatrixToFixedRange(viewProjectionMatrix);
    GraphU64_PackFixedMatrix(viewProjectionMatrix, camera->projection[g_lightingBufferIndex]);
    /* Entering or leaving a cinematic window is a cut, and so is a view passed to another bot: the tag carries the window
     * bit and the pass count so the track snaps. */
    const uint64_t shot = (uint64_t)(uint32_t)camera->mode | ((uint64_t)(Cinema_IsSequenceInWindow() != 0) << 32U) |
                          ((uint64_t)G_ShowcaseViewCut() << 33U);
    R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_PROJ, 0, shot,
                         (uintptr_t)camera->projection[g_lightingBufferIndex], viewProjectionMatrix,
                         R_INTERP_FLAG_NONE);
    const float eye[3] = {camera->position.x, camera->position.y, camera->position.z};
    R_InterpGlobalRecordPlace((uint64_t)(uintptr_t)camera, shot, eye);
}

/* One component of a light direction in the signed byte the light holds. */
static s8 camera_light_component(f32 axis) {
    f32 scaled = axis * 128.0f;
    if (!(scaled <= 127.0f)) {
        scaled = 127.0f;
    }
    return (s8)(s32)scaled;
}

/* The two lights of the frame face along the view's own axes: no colour from the first, green from the second. */
static void camera_update_frame_lights(GameplayCamera *camera, f32 *worldToViewMatrix) {
    CameraFrameLights *lights = &camera->lights[g_lightingBufferIndex];
    f32 matrix[16];

    CopyMatrix(matrix, worldToViewMatrix);
    if (g_gameSession.mode == 4) {
        PitchMatrix(matrix, camera->elapsed * 0.010908309f);
        YawMatrix(matrix, camera->elapsed * 0.008726647f);
    }
    Graphu64_ClampMatrixToFixedRange(matrix);
    lights->light0DirX = camera_light_component(matrix[0]);
    lights->light0DirY = camera_light_component(matrix[4]);
    lights->light0DirZ = camera_light_component(matrix[8]);
    lights->light1DirX = camera_light_component(matrix[1]);
    lights->light1DirY = camera_light_component(matrix[5]);
    lights->light1DirZ = camera_light_component(matrix[9]);
    lights->light0R = lights->light0G = lights->light0B = lights->light0PadA = 0;
    lights->light0CopyR = lights->light0CopyG = lights->light0CopyB = lights->light0PadB = 0;
    lights->light1R = lights->light1B = lights->light1PadA = 0;
    lights->light1CopyR = lights->light1CopyB = lights->light1PadB = 0;
    lights->light1G = lights->light1CopyG = 128;
}

/* The pane's pixels against the shape its projection was built for decide how much wider the cull reaches. */
static void camera_update_cull_pane(const GameplayCamera *camera) {
    uint32_t targetW = 0, targetH = 0;
    Hud_TargetSize(&targetW, &targetH);
    Camera_SetCullPane((float)targetW * camera->viewWidth / (float)g_hudReferenceViewportWidth,
                       (float)targetH * camera->viewHeight / (float)g_hudReferenceViewportHeight, camera->aspect);
}

/* The projection of the HUD, which only the shape of the reference screen changes. */
typedef struct CameraHudLens {
    f32 aspect;
    u16 perspNorm;
    f32 matrix[16];
} CameraHudLens;

static void camera_solve_hud_lens(CameraHudLens *lens, f32 aspect) {
    f32 perspective[16];
    f32 identity[16];
    f32 composedViewMatrix[16];
    f32 horizontalFlipMatrix[16];

    Camera_Perspective(perspective, &lens->perspNorm, 47.5f, aspect, CAMERA_NEAR_PLANE, 7168.0f, 1.0f);
    Graphu64_IdentityMatrix(identity);
    Graphu64_MultiplyMatrices(composedViewMatrix, identity, perspective);
    Graphu64_BuildScaleMatrix(horizontalFlipMatrix, -1.0f, 1.0f, 1.0f);
    Graphu64_MultiplyMatrices(lens->matrix, composedViewMatrix, horizontalFlipMatrix);
    Graphu64_ClampMatrixToFixedRange(lens->matrix);
    lens->aspect = aspect;
}

static void camera_build_hud_projection(GameplayCamera *camera) {
    static CameraHudLens s_lens; /* no aspect is 0, so the first camera solves it */
    f32 *const hudProjectionMatrix = s_lens.matrix;
    const f32 aspect = Com_SplitAspect((f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight);
    if (s_lens.aspect != aspect) {
        camera_solve_hud_lens(&s_lens, aspect);
    }
    camera->hudPerspNorm = s_lens.perspNorm;
    GraphU64_PackFixedMatrix(hudProjectionMatrix, camera->hudProjection[g_lightingBufferIndex]);
    camera_store_hud_projection(camera, g_lightingBufferIndex, hudProjectionMatrix);
    R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_HUD_PROJ, 0, 0,
                         (uintptr_t)camera->hudProjection[g_lightingBufferIndex], hudProjectionMatrix,
                         R_INTERP_FLAG_NONE);
}

/* The surface under the camera: the ground's own when the eye stands just above it, else the default one. */
static void camera_update_floor_surface(GameplayCamera *camera) {
    if (Cinema_IsSequenceInWindow() != 0) {
        ((camera->floorPoly) =
             (((void *)(Scene_FindFloorPolygon(&g_world, (struct CVector3_t *)(void *)&camera->floorSampleX)))));
    }
    camera->floorSurface = g_defaultCameraSurfaceType;
    Node75 *floorPolygon = (Node75 *)(camera->floorPoly);
    if ((floorPolygon != 0) && (Cinema_IsSequenceInWindow() == 0)) {
        const f32 height = ((camera->floorSampleY + camera->floorHeightOffset) -
                            Region_GetPolygonHeight(floorPolygon, camera->floorSampleX, camera->floorSampleZ)) *
                           0.09765625f;
        if ((height < 11.0f) && (height > 5.0f)) {
            camera->floorSurface = floorPolygon->mask;
        }
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        camera->floorSurface = (s32)g_defaultCameraSurfaceType;
    }
    if (camera->zoomBlend > 0.0f) {
        camera->floorSurface = (s32)g_defaultCameraSurfaceType;
    }
}

/* Updates the actor view and projection matrices and applies camera effects. */
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) {
    f32 worldToViewMatrix[16];
    const SharedPlayer *cameraOwner = camera_transient_owner(camera);

    camera->elapsed = (f32)(camera->elapsed + g_frameElapsedTime);
    Camera_BlendEnvironmentColors(camera);
    camera->dirty = 1;
    camera_run_mode(camera);
    camera_follow_sequence(camera);
    const f32 zoomBlend = camera->zoomBlend;
    const f32 zoomFov = camera->zoomFov;
    camera_solve_world_to_view(camera, worldToViewMatrix);
    CopyMatrix(camera->worldToView, worldToViewMatrix);
    camera_update_bob(camera, cameraOwner);
    camera_update_kick(camera);
    f32 fovy = camera_frame_fovy(camera, zoomBlend, zoomFov);
    f32 aspect = camera_frame_aspect(camera);
    fovy = fovy * 0.017453294f;
    const f32 fovSine = sinf(fovy);
    f32 verticalSlope = fovSine / cosf(fovy);
    const f32 baseHorizontalSlope = verticalSlope * CAMERA_FOVY_SHAPE;
    verticalSlope = baseHorizontalSlope / aspect;
    f32 horizontalSlope = baseHorizontalSlope;
    const f32 tourAspect = camera_tour_aspect(camera);
    if (tourAspect > 0.0f) {
        Camera_FitTour(baseHorizontalSlope, tourAspect, &verticalSlope, &horizontalSlope);
    }
    verticalSlope = verticalSlope / camera->stretchY;
    horizontalSlope = horizontalSlope / camera->stretchX;
    fovy = Graphu64_ArcCos(sqrtf(1.0f / ((verticalSlope * verticalSlope) + 1.0f)));
    fovy = fovy * 57.295776f;
    const f32 farPlaneDistance = camera->farPlane;
    aspect = horizontalSlope / verticalSlope;
    f32 custom_fovy;
    const bool custom_fov = camera_custom_fovy(camera, cameraOwner, &custom_fovy);
    /* A tour is fitted to its window in the target already. */
    const float filledAspect = tourAspect > 0.0f ? CAMERA_BASE_ASPECT : Camera_FilledAspect(camera);
    const CameraLens frameLens = {.fovy = fovy, .aspect = aspect, .zoomBlend = zoomBlend};
    camera_update_weapon_projection(camera, &frameLens, custom_fov || filledAspect != CAMERA_BASE_ASPECT, filledAspect,
                                    worldToViewMatrix);
    if (custom_fov) {
        /* The angle is given for the whole 4:3 picture, so a split view keeps the share of it that its shape has. */
        const float wholeSlope = baseHorizontalSlope / CAMERA_BASE_ASPECT;
        fovy = Camera_ApplyFov(custom_fovy, wholeSlope, &verticalSlope, &horizontalSlope);
    }
    /* The fit adds picture and keeps its scale, so the particles keep the size of the lens before it. */
    camera->spriteFovY = fovy;
    Camera_FitLens(filledAspect, &fovy, &aspect);
    Camera_FitSlopes(filledAspect, &verticalSlope, &horizontalSlope);
    camera->aspect = aspect;
    camera->fovY = fovy;
    camera->farHalfWidth = (f32)(farPlaneDistance * horizontalSlope);
    camera->farHalfHeight = (f32)(farPlaneDistance * verticalSlope);
    camera_apply_sequence_far_plane(camera);
    const CameraLens lens = {.fovy = fovy, .aspect = aspect, .zoomBlend = zoomBlend};
    camera_build_world_projection(camera, &lens, worldToViewMatrix);
    camera_update_frame_lights(camera, worldToViewMatrix);
    camera_update_cull_pane(camera);
    camera_update_frustum_bounds(camera, custom_fov);
    MatrixFromQuaternion(&camera->billboardQuaternion.x, camera->faceScreen);
    BuildYawMatrix(camera->faceScreenUpright, camera->cached.y);
    camera_build_hud_projection(camera);
    Sky_UpdateSceneEffects(&camera->sceneEffects, camera);
    PlayerOverlay_Update(camera);
    camera_update_floor_surface(camera);
}

extern s32 g_lightingBufferIndex;
extern s32 g_hudReferenceViewportWidth;
extern void Geometry_SetViewEffect(s32);
extern void Textload_SetTextureEffect(unsigned int);
extern void TextLoad_ResetTextureCache(void);
extern void ClearDepthRect(void *, s32, s32, s32, s32, s32);
extern s32 Cinema_IsSequenceInWindow(void);
extern u32 Cinema_GetSequenceProperty(void);
#include "renderer/r_lights.h"
#line 1204
extern void Defs_SetupPointLights(void *);
/* Splits a 0x00BBGGRR fade color into its three fog/fill channels. */
static inline void Camera_UnpackColor(u32 color, u8 *red, u8 *green, u8 *blue) {
    *blue = (u8)(color >> 16U);
    *green = (u8)(color >> 8U);
    *red = (u8)color;
}

/* The five bits a channel keeps on the cartridge. */
static inline u8 Camera_TopFiveBits(u32 channel) {
    return (u8)(channel & 0xF8U);
}

/* A five bit channel widened to the full byte range. */
static inline u8 Camera_WidenFiveBits(u8 channel) {
    return (u8)((u32)channel | ((u32)channel >> 5U));
}

void Camera_WorldViewSet(int player, const void *camera) {
    float step[3];
    (void)R_InterpGlobalStep((uint64_t)(uintptr_t)camera, step);
    const NativeMouseLook look = IN_LookViewStep(player);
    const float turn[2] = {(float)look.x, (float)look.y};
    const int set = R_ViewSet(player, ((const GameplayCamera *)camera)->viewProjection, k_identityModelview);
    const int status = set == MOTECH_OK ? R_ViewStepSet(player, step, turn) : set;
    if (status != MOTECH_OK) {
        G_Fatal("the world view of player %d was refused with status %d", player, status);
    }
}

/* A seat clamps into its own surface: the dedicated one when it holds one, the reference surface otherwise. */
static Com_SplitSeatSurface camera_seat_extent(int seat) {
    if (s_seatSurfaces[seat].window) {
        return s_seatSurfaces[seat];
    }
    return (Com_SplitSeatSurface){0, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight};
}

/* A rectangle in whole pixels, held inside its surface. */
typedef struct CameraPixelRect {
    s16 ulx, uly, lrx, lry;
} CameraPixelRect;

static CameraPixelRect camera_pixel_rect(const GameplayCamera *view, const Com_SplitSeatSurface *surface) {
    const f32 x = view->viewLeft;
    const f32 y = view->viewTop;
    CameraPixelRect rect = {(s16)x, (s16)y, (s16)(x + view->viewWidth), (s16)(y + view->viewHeight)};
    if ((f32)rect.lrx > surface->width - 1.0f) {
        rect.lrx = (s16)((s32)surface->width - 1);
    }
    if (rect.ulx < 0) {
        rect.ulx = 0;
    }
    if (rect.uly < 0) {
        rect.uly = 0;
    }
    if ((f32)rect.lry > surface->height - 1.0f) {
        rect.lry = (s16)((s32)surface->height - 1);
    }
    return rect;
}

/* The listener of every local seat follows the camera of that seat. */
static void camera_follow_listener(const GameplayCamera *view, const SharedPlayer *owner, int player) {
    if (owner == 0) {
        return;
    }
    float listener[3] = {view->position.x, view->position.y, view->position.z};
    float forward[3];
    if (Com_SplitForward(view->worldToView, forward)) {
        S_ListenerSet(player, listener, forward);
        S_ListenerBody(player, (intptr_t)owner);
    }
}

void Camera_ListenFromViews(void) {
    S_ListenersClear();
    for (const GameplayCamera *view = g_gameSession.players->active.head; view != 0; view = (const GameplayCamera *)view->next) {
        const SharedPlayer *owner = find_owner(view);
        camera_follow_listener(view, owner, camera_owner_port(owner));
    }
}

/* The scissor is the cover the HUD pass of the same view uses, so both draw the same pixels. The open HUD frame maps
 * the view: the full target, or the contain frame of a boot screen. */
static void camera_set_pane(const GameplayCamera *view, const Com_SplitSeatSurface *surface, CameraViewState *state) {
    Com_SurfaceEdges clamped;
    (void)Com_SplitClamp(view->viewLeft, view->viewTop, view->viewWidth, view->viewHeight, surface->width,
                         surface->height, &clamped);
    const f32 vx0 = Hud_TargetX(clamped.left);
    const f32 vy0 = Hud_TargetY(clamped.top);
    const f32 vx1 = Hud_TargetX(clamped.right);
    const f32 vy1 = Hud_TargetY(clamped.bottom);
    state->valid = false;
    if (vx1 > vx0 && vy1 > vy0) {
        const R_Viewport pane = {.x = vx0,
                                 .y = vy0,
                                 .width = vx1 - vx0,
                                 .height = vy1 - vy0,
                                 .min_depth = 0.0f,
                                 .max_depth = 1.0f,
                                 .enabled = true};
        R_Scissor cover;
        if (R_ViewportCover(&pane, &cover)) {
            state->viewport = pane;
            state->scissor = cover;
            state->valid = true;
        }
    }
}

/* The cartridge's fog position runs 0 to 1000 along the encoded depth, and the camera blends its near edge. */
static R_FogState camera_fog(const GameplayCamera *view) {
    u8 fogRed = Camera_TopFiveBits((u32)view->color[0]);
    u8 fogGreen = Camera_TopFiveBits((u32)view->color[1]);
    u8 fogBlue = Camera_TopFiveBits((u32)view->color[2]);
    if ((u32)g_gameSettings.flags & 0x4000U) {
        fogRed = fogGreen = fogBlue = 0;
    }
    return (R_FogState){.enabled = true,
                        .mode = R_FOG_LINEAR_DEPTH,
                        .color = {(f32)(Camera_WidenFiveBits(fogRed)) / 255.0f,
                                  (f32)(Camera_WidenFiveBits(fogGreen)) / 255.0f,
                                  (f32)(Camera_WidenFiveBits(fogBlue)) / 255.0f, 1.0f},
                        .near_plane = (f32)view->fogNear / CAMERA_FOG_DEPTH_UNITS,
                        .far_plane = 1.0f,
                        .mix = R_FOG_MIX_COLOR};
}

/* Keeps what the camera solved as the view of its seat and makes it the active one. */
static void camera_write_seat(const GameplayCamera *view, const SharedPlayer *owner, int player) {
    CameraViewState *state = &s_viewStates[player];
    const Com_SplitSeatSurface surface = camera_seat_extent(player);
    uint32_t targetW = 0, targetH = 0;
    Camera_WorldViewSet(player, view);
    Hud_TargetSize(&targetW, &targetH);
    if (targetW == 0 || targetH == 0) {
        G_Fatal("Camera_SetupViewportAndFog ran with no open native render target");
    }
    camera_follow_listener(view, owner, player);
    camera_set_pane(view, &surface, state);
    state->fog = camera_fog(view);
    s_activePlayer = player;
}

/* The ownerless rendering camera leaves the picture alone while players' views stand, outside the front end. */
static bool camera_clears_view(const GameplayCamera *view) {
    bool behindMenu = false;
    if (G_FrontendActive()) {
        behindMenu = UI_ScreenTop(UI_LAYER_MENU) != 2;
    }
    return view != &g_gameSession.players->rendering || g_gameSession.players->active.count == 0 || behindMenu;
}

typedef struct CameraRgb {
    u8 red, green, blue;
} CameraRgb;

/* The colour a view clears to: its fog colour, black under the dark option, or the one a cinematic names. */
static CameraRgb camera_clear_colour(const GameplayCamera *view) {
    CameraRgb colour = {0, 0, 0};
    if (!((u32)g_gameSettings.flags & 0x4000U)) {
        colour.red = Camera_TopFiveBits((u32)view->color[0]);
        colour.green = Camera_TopFiveBits((u32)view->color[1]);
        colour.blue = Camera_TopFiveBits((u32)view->color[2]);
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        const u32 named = Cinema_GetSequenceProperty();
        if (named != 0xFF00) {
            Camera_UnpackColor(named, &colour.red, &colour.green, &colour.blue);
        }
    }
    return colour;
}

static void camera_fill_view(const GameplayCamera *view, const Com_SplitSeatSurface *surface, const CameraRgb *colour) {
    Com_SurfaceEdges fill;
    (void)Com_SplitClamp(view->viewLeft, view->viewTop, view->viewWidth, view->viewHeight, surface->width,
                         surface->height, &fill);
    if (view->monochrome != 0) {
        Hud_Fill(fill.left, fill.top, fill.right, fill.bottom, 0, 0, 0, 255);
    } else {
        Hud_Fill(fill.left, fill.top, fill.right, fill.bottom, Camera_WidenFiveBits(colour->red),
                 Camera_WidenFiveBits(colour->green), Camera_WidenFiveBits(colour->blue), 255);
    }
    Hud_Flush();
}

/* Capture the projection and viewport before clearing the view. */
void Camera_SetupViewportAndFog(GameplayCamera *view) {
    SharedPlayer *const owner = find_owner(view);
    const int seat = camera_owner_port(owner);
    const Com_SplitSeatSurface surface = camera_seat_extent(seat);
    const bool rendering = view == &g_gameSession.players->rendering;

    view->pixelXScale = view->fadeScalarOne;
    view->pixelYScale = view->fadeScalarTwo;
    /* The ownerless rendering camera resolves to seat 0. While a player camera is active it must not overwrite the view
     * state and the projection that player's camera solved for the seat. */
    if (Com_SplitViewMayWriteSeat(owner != 0, g_gameSession.players->active.count)) {
        camera_write_seat(view, owner, seat);
    }
    Geometry_SetViewEffect(view->monochrome);
    if (!rendering) {
        Textload_SetTextureEffect((unsigned int)view->monochrome);
    }
    TextLoad_ResetTextureCache();
    if (camera_clears_view(view)) {
        const CameraPixelRect rect = camera_pixel_rect(view, &surface);
        ClearDepthRect(&g_gameSession, rect.ulx, rect.lrx, rect.uly, rect.lry, view->monochrome);
        const CameraRgb colour = camera_clear_colour(view);
        if (!rendering || g_gameSession.mode == 3) {
            camera_fill_view(view, &surface, &colour);
        }
    }
    if (!rendering) {
        Defs_SetupPointLights(view);
    }
}

/* 80233920_7.CPP */
/* Draws one view of the game world: it runs the world, player,
 * effect, particle, object and translucent passes for the view in order, skipping the player and effect
 * passes in the alternate HUD mode (Cinema_IsSequenceInWindow) and running the extra passes only when IsModeThirteen
 * allows; when debug flag 0x200 is set it then clears the view's rectangle at 0x29C..0x2A8 to the far
 * depth with a fill-rectangle command. */


extern s32 Cinema_IsSequenceInWindow(void);
extern void Playerai_UpdateViewModelBounds(void *, char *);
extern s32 IsModeThirteen(void);
extern void Playerai_DrawPlayersForView(void *, char *);
extern void Scene_DrawOpaqueActors(char *, char *);
extern void Fx_DrawBoundedParticleQuads(void *);
extern void Scene_DrawTransparentObjects(char *, char *);
extern void Playerai_DrawPlayerModelsForView(CPlayerPool *, char *);
extern void Sky_DrawDepthSortedSceneEffects(char *, char *);
extern void Scene_DrawWorldParticles(char *, char *);
#include "PORT/PARTICLE_PASS.H"
extern void Scene_DrawWorldParticlesPass(char *, char *, ParticlePass);
extern void Fx_DrawLinkedGeometry(void *, char *);
extern void Gsky_DrawObjectFlares(GameplayCamera *view);
extern void Playerai_DrawViewPlayer(void *, char *);


/* Draws the weapon the view's player holds, and its particles, through the weapon lens when the view has one. */
static void camera_draw_held_weapon(char *view, char *world) {
    const GameplayCamera *camera = (const GameplayCamera *)(void *)view;
    CameraWeaponProjection *weaponProjection = Camera_GetWeaponProjection(camera);
    static _Alignas(u32) char weaponRecord[64]; /* a fixed matrix, written as words */
    const int player = camera_owner_port(find_owner(camera));
    const bool weaponActive = weaponProjection->camera == camera;
    if (weaponActive) {
        GraphU64_PackFixedMatrix(weaponProjection->matrix, weaponRecord);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_WEAPON_PROJ, 0,
                             (uint64_t)(uint32_t)camera->mode |
                                 ((uint64_t)(Cinema_IsSequenceInWindow() != 0) << 32U),
                             (uintptr_t)weaponRecord, weaponProjection->matrix, R_INTERP_FLAG_NONE);
        if (R_ViewSet(player, weaponProjection->matrix, k_identityModelview) != MOTECH_OK) {
            G_Fatal("R_ViewSet for the weapon view of player %d failed", player);
        }
    }
    Playerai_DrawViewPlayer(g_gameSession.menu, view);
    if (weaponActive) {
        const ParticlePass weaponPass = {PARTICLE_PASS_WEAPON, weaponProjection->fovy};
        Scene_DrawWorldParticlesPass(world, view, weaponPass);
        Camera_WorldViewSet(player, camera);
    }
}

void Camera_DrawWorldViewLayers(char *view, char *world) {

    Scene_DrawVisibleInstances(world, view);
    if (Cinema_IsSequenceInWindow() == 0) {
        Playerai_UpdateViewModelBounds((void *)g_gameSession.menu, view);
    }
    if (IsModeThirteen() != 0) {
        Playerai_DrawPlayersForView((void *)g_gameSession.menu, view);
    }
    Scene_DrawOpaqueActors(world, view);
    Fx_DrawBoundedParticleQuads(&g_actorParticleScene);
    PackArms_DrawLines();
    if (Cinema_IsSequenceInWindow() == 0) {
        DrawVisibleEffects((char *)&((Shared_World *)(void *)world)->system11778, view);
    }
    Scene_DrawTransparentObjects(world, view);
    ContactShadow_Flush();
    Playerai_DrawPlayerModelsForView((void *)g_gameSession.menu, view);
    Sky_DrawDepthSortedSceneEffects((char *)&((GameplayCamera *)(void *)view)->sceneEffects, view);
    const GameplayCamera *particleCamera = (const GameplayCamera *)(void *)view;
    CameraWeaponProjection *particleWeaponProj =
        (Cinema_IsSequenceInWindow() == 0 && IsModeThirteen() != 0)
            ? Camera_GetWeaponProjection(particleCamera) : 0;
    const s32 splitWeaponParticles =
        particleWeaponProj != 0 && particleWeaponProj->camera == particleCamera;
    ParticlePass worldPass = ParticlePass_All();
    if (splitWeaponParticles) {
        worldPass.kind = PARTICLE_PASS_WORLD;
    }
    Scene_DrawWorldParticlesPass(world, view, worldPass);
    Fx_DrawLinkedGeometry(&g_actorParticleScene, view);
    Gsky_DrawObjectFlares((GameplayCamera *)(void *)view);
    if (Cinema_IsSequenceInWindow() == 0 && IsModeThirteen() != 0) {
        camera_draw_held_weapon(view, world);
    }
    if ((u32)g_gameSettings.flags & 0x200U) {
        if (R_HudDepthClear() != MOTECH_OK) {
            G_Fatal("R_HudDepthClear failed for the debug depth clear");
        }
    }
    R_LightsCommitFrame();
}

/* 800C83C4.CPP */
/* ROM-grounded data: rodata/shared/800C83C4 */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const char g_camerasText[8] = "Cameras";
#endif

/* 800C83CC.CPP */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const unsigned char k_CameraEncodedBytes[13] = "Camera Texts";
#endif

/* 800C83DC.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CameraEncodedWordsBlock4[1] = {
    1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_CameraOneWords_Camera.c */
const float k_CameraOneWords[1] = {
    1.0f,
};
#endif

/* 8023660C.CPP */
/* Eases a camera's four framing values at 0x29C, 0x2A0, 0x2A4 and 0x2A8 toward their targets by 16 each
 * frame, snapping to the targets when Control_IsSnapshotActive_Camera reports a cut and recording the easing rate 30 in
 * g_cameraFramingTransitionTimer whenever a value moves.
 */

extern s32 Control_IsSnapshotActive(void);

static inline f32 Camera_ApproachValue(f32 value, f32 target, f32 step) {
    if (Control_IsSnapshotActive() != 0) {
        value = target;
    }
    if (value < target) {
        value += step;
        g_cameraFramingTransitionTimer = 30.0f;
        if (target < value) {
            value = target;
        }
    } else if (target < value) {
        value -= step;
        g_cameraFramingTransitionTimer = 30.0f;
        if (value < target) {
            value = target;
        }
    }
    return value;
}


void Camera_EaseViewportRectangle(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 d) {
    GameplayCamera *record = camera;
    record->viewWidth = Camera_ApproachValue(record->viewWidth, a, 16.0f);
    record->viewHeight = Camera_ApproachValue(record->viewHeight, b, 16.0f);
    record->viewLeft = Camera_ApproachValue(record->viewLeft, c, 16.0f);
    record->viewTop = Camera_ApproachValue(record->viewTop, d, 16.0f);
}

/* 80233920_8.CPP */
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *);
extern void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera);
/* Advances the shakes of the world and returns the finished ones to the free list. */
static void camera_retire_shakes(struct ScreenMessageOwner *state) {
    CShake *effect = (CShake *)(g_gameSession.players->spareList.head);
    while (effect != 0) {
        CShake *nextEffect = (CShake *)(effect->next);
        const u32 xDone = Weapon_UpdateShakeAxis(&effect->x);
        const u32 yDone = Weapon_UpdateShakeAxis(&effect->y);
        const u32 zDone = Weapon_UpdateShakeAxis(&effect->z);
        if ((xDone != 0) && (yDone != 0) && (zDone > 0U)) {
            List_RemoveIntrusive(&state->spareList, effect);
            List_PrependIntrusive(&state->entryList, effect);
        }
        effect = nextEffect;
    }
}

/* The lower of a view's edge and the merged one, and the higher; an unordered pair takes the merged one. */
static f32 camera_lower_edge(f32 edge, f32 merged) {
    return edge <= merged ? edge : merged;
}

static f32 camera_higher_edge(f32 edge, f32 merged) {
    return merged <= edge ? edge : merged;
}

static void camera_merge_box(Box *box, const CVector3 bounds[2]) {
    box->min.x = camera_lower_edge(bounds[0].x, box->min.x);
    box->min.y = camera_lower_edge(bounds[0].y, box->min.y);
    box->min.z = camera_lower_edge(bounds[0].z, box->min.z);
    box->max.x = camera_higher_edge(bounds[1].x, box->max.x);
    box->max.y = camera_higher_edge(bounds[1].y, box->max.y);
    box->max.z = camera_higher_edge(bounds[1].z, box->max.z);
}

static bool camera_world_holds(void) {
    return (g_gameSession.simFrozen != 0) || (Cinema_GetPlaybackPauseState() != 0);
}

/* Takes the first view's bounds and surface as the frame's, then widens them by every further view. */
static void camera_merge_views(GameplayCamera *view) {
    if (view == 0) {
        return;
    }
    if (camera_world_holds()) {
        Camera_UpdateViewProjectionAndEffects(view);
    }
    if ((Cinema_IsSequenceInWindow() != 0) || (Cinema_IsSequenceActive() != 0)) {
        Camera_UpdateViewProjectionAndEffects(view);
    }
    memcpy(&g_cameraClipBounds, view->clipBounds, sizeof(g_cameraClipBounds));
    memcpy(&g_cameraVolumeBounds, view->volumeBounds, sizeof(g_cameraVolumeBounds));
    ViewFlags initialFlags;
    initialFlags.flags = view->floorSurface;
    g_cameraRenderFlagState = initialFlags;
    for (view = (GameplayCamera *)(view->next); view != 0; view = (GameplayCamera *)(view->next)) {
        if (camera_world_holds()) {
            Camera_UpdateViewProjectionAndEffects(view);
        }
        camera_merge_box(&g_cameraClipBounds, view->clipBounds);
        camera_merge_box(&g_cameraVolumeBounds, view->volumeBounds);
        g_cameraRenderFlagState.flags = (s32)((u32)g_cameraRenderFlagState.flags | (u32)view->floorSurface);
    }
}

/* A changed view count starts a two frame hold, which counts down while the count stands. */
static void camera_advance_layout_hold(struct ScreenMessageOwner *state) {
    if (state->word34 != state->active.count) {
        state->word38 = 2;
        state->word34 = state->active.count;
        return;
    }
    const s32 timer = state->word38;
    if (timer != 0) {
        state->word38 = (s32)(timer - 1);
    }
}

/* Counts the framing transition, which a held match and a grid with an empty cell start again. */
static void camera_step_framing_transition(const struct ScreenMessageOwner *cameras) {
    if (g_gameSession.simFrozen != 0 || Camera_ViewsLeaveGap(Camera_SharedViews(cameras))) {
        g_cameraFramingTransitionTimer = 30.0f;
    }
    if (g_cameraFramingTransitionTimer != 0.0f) {
        g_cameraFramingTransitionTimer -= g_frameElapsedTime;
    }
    if (g_cameraFramingTransitionTimer < 0.0f) {
        g_cameraFramingTransitionTimer = 0.0f;
    }
}

void Camera_StepActiveViews(void *owner) {
    static float fadeSeconds;
    struct ScreenMessageOwner *cameras = owner;
    const bool fadeDue = Game_TimerStep(&fadeSeconds, Game_StepSeconds(g_frameElapsedTime), (float)GAME_AUTHORED_SECONDS);
    if (cameras->allocation != 0) {
        Cache_MarkResourceInUse(0, ((void *)(cameras->allocation)));
    }
    camera_step_framing_transition(cameras);
    for (GameplayCamera *view = (GameplayCamera *)(cameras->active.head); view != 0;
         view = (GameplayCamera *)(view->next)) {
        Camera_StepMessages(owner, view, fadeDue);
        if (Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0) {
            break;
        }
    }
    Camera_StepMessages(owner, &cameras->rendering, fadeDue);
}

/* Update split-screen rectangles, advance transient effects, and merge visible bounds. */
void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state) {
    camera_retire_shakes(state);
    GameplayCamera *view = &state->rendering;
    view->viewWidth = (f32)g_hudReferenceViewportWidth;
    view->viewHeight = (f32)g_hudReferenceViewportHeight;
    view->viewLeft = 0;
    view->viewTop = 0;
    if ((Cinema_IsSequenceInWindow() == 0) && (Cinema_IsSequenceActive() == 0)) {
        Camera_SolveViewRects(state);
    }
    memcpy(&g_cameraClipBounds, state->rendering.clipBounds, sizeof(g_cameraClipBounds));
    memcpy(&g_cameraVolumeBounds, state->rendering.volumeBounds, sizeof(g_cameraVolumeBounds));
    g_cameraRenderFlagState.flags = g_defaultCameraSurfaceType;
    Camera_UpdateViewProjectionAndEffects(&state->rendering);
    camera_merge_views((GameplayCamera *)(state->active.head));
    camera_advance_layout_hold(state);
    Camera_StepActiveViews(state);
}

/* 800C8410.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CameraEncodedWordsBlock2[1] = {
    0.5f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_CameraHalfWords_Camera.c */
const float k_CameraHalfWords[1] = {
    0.5f,
};
#endif

/* 80233920_9.CPP */
extern s32 g_hudReferenceViewportWidth;
extern s32 g_lightingBufferIndex;
extern float g_frameElapsedTime;
extern s32 Cinema_IsSequenceInWindow(void);
/* While the views are being framed anew the whole screen is cleared before they draw. */
static void camera_draw_framing_clear(const struct ScreenMessageOwner *cameras) {
    if (g_cameraFramingTransitionTimer != 0.0f && cameras->active.head != 0) {
        Hud_Fill(0, 0, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight, 0, 0, 0, 255);
        Hud_Flush();
        Geometry_InvalidateMaterialKeys();
    }
}

/* A sequence shows the first view alone. */
static bool camera_sequence_shows(void) {
    return Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0;
}

/* The frame rate stands over a match being played, never over a menu state. */
static bool camera_shows_frame_rate(const struct ScreenMessageOwner *cameras) {
    const bool menuState = g_gameSettings.state == 11 || g_gameSettings.state == 8;
    return cameras->active.count != 0 && !menuState && g_gameSettings.counters.state == 0;
}

/* Per-frame race update: clears three per-frame flags of the race's own racer, passes the race's first word to Cache_MarkResourceInUse, runs the 30-frame flash timer (restarted while g_gameSession.simFrozen is set or in mode 3) and while it runs clears the screen with a full-screen viewport, scissor and fill before Geometry_InvalidateMaterialKeys, then updates every racer in the list until it ends or Cinema_IsSequenceActive or Cinema_IsSequenceInWindow reports, updates the race's own racer and hands the list to Playerai_DrawViewMatchCountdown when the replay flag of g_playerViewRenderContext is set. The overlay of each view goes to the menus, which draw it over the view. */
void Camera_DrawActiveViews(void *owner, void *world)
{
    struct ScreenMessageOwner *cameras = owner;
    GameplayCamera *self = (GameplayCamera *)&cameras->rendering;
    GameplayCamera *racer;
    self->color[0] = 0;
    self->color[1] = 0;
    self->color[2] = 0;
    camera_draw_framing_clear(cameras);
    for (racer = ((GameplayCamera *)(cameras->active.head)); racer != 0;) {
#line 1686
        const int player = camera_owner_port(find_owner((GameplayCamera *)racer));
        HUD_PANEL_BEGIN_PLAYER(cameras->active.count, player, racer->viewLeft, racer->viewTop, racer->viewWidth, racer->viewHeight); Camera_SetupViewportAndFog(racer);
        Camera_DrawWorldViewLayers((char *) racer, ((char *)(uintptr_t)(world)));
#line 1829
        Camera_DrawViewportOverlays((GameplayCamera *) racer);
        Camera_DrawMessages(racer);
        HUD_PANEL_END(cameras->active.count);
        PlayerOverlay_Show(racer);
        const bool sequence = camera_sequence_shows();
        if (Com_SplitDivides(cameras->active.count, sequence)) {
            HUD_PANEL_BEGIN_PLAYER(cameras->active.count, player, racer->viewLeft, racer->viewTop, racer->viewWidth, racer->viewHeight); Camera_DrawViewportBorder(racer); HUD_PANEL_END(cameras->active.count);
        }
        if (sequence) {
            racer = 0;
        } else {
            racer = ((GameplayCamera *)(racer->next));
#line 1709
        }
    }
    Camera_SetupViewportAndFog(self);
    if (cameras->active.count == 0) {
        Camera_DrawViewportOverlays((GameplayCamera *) self);
    }
    Camera_DrawMessages(self);
    if (g_gameSettings.local != 0) {
        racer = ((GameplayCamera *)(cameras->active.head));
#line 1718
        if (racer != 0) {
            Playerai_DrawViewMatchCountdown((void *)g_gameSession.menu, racer);
        }
    }
    HUD_DRAW_FRAME_RATE(camera_shows_frame_rate(cameras));
    s_activePlayer = -1;
}


void Camera_DrawViewportBorder(GameplayCamera *racer) {
    GameplayCamera *entity = (GameplayCamera *)racer;
    f32 x;
    f32 y;
    f32 width;
    f32 height;

    Geometry_InvalidateMaterialKeys();
    x = ((GameplayCamera *)entity)->viewLeft;
    y = ((GameplayCamera *)entity)->viewTop;
    width = ((GameplayCamera *)entity)->viewWidth;
    height = ((GameplayCamera *)entity)->viewHeight;
    /* The border is the divider between neighbouring views. The views divide the surface inside its insets, so an edge
     * on an inset has no neighbour, and a black line there is a strip along the picture. Only an edge at least half a
     * reference pixel inside is drawn, since the cells of an uneven grid are rounded. */
    const f32 inner = 0.5f;
    if (y > g_cameraViewportTopInset + inner) {
        Hud_Fill(x, y, x + width, y + 1, 0, 0, 0, 255);
    }
    if (y + height < (f32)g_hudReferenceViewportHeight - g_cameraViewportBottomInset - inner) {
        Hud_Fill(x, y + height - 1, x + width, y + height, 0, 0, 0, 255);
    }
    if (x > g_cameraViewportLeftInset + inner) {
        Hud_Fill(x, y, x + 1, y + height, 0, 0, 0, 255);
    }
    if (x + width < (f32)g_hudReferenceViewportWidth - g_cameraViewportRightInset - inner) {
        Hud_Fill(x + width - 1, y, x + width + 1, y + height, 0, 0, 0, 255);
    }
}

/* Posts a text as on-screen messages, one per line: when Cinema_IsSequenceActive reports it, the messages already in
 * the pool's list at 0xE40 are flagged kind 4 and the new ones get kind 1, otherwise kind 2; the text (or
 * g_screenMessageSubstitutionReplacement when given g_screenMessageSubstitutionSource) is split at newlines and for each non-empty line the oldest message node
 * of the owner's list at 0xF24 is recycled and set up centred horizontally 80 pixels above the bottom of the
 * screen at unit size. Returns the last message node. */


CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text) {
    CCameraText *pending;
    s32 kind;

    kind = 2;
    if (pool == 0) {
        return 0;
    }
    if (Cinema_IsSequenceActive() != 0) {
        pending = ((CCameraText *)(pool->objects.head));
#line 1854
        if (pending != 0) {
            kind = 1;
            do {
                pending->kind = 4;
                pending = ((CCameraText *)(pending->next));
#line 1859
            } while (pending != 0);
        }
    }
    const CameraMessageStyle style = {.kind = kind, .size = 1.0f, .target = -1};
    return camera_post_lines(owner, pool, text, &style);
}

extern void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
#line 2092
/* Stands the messages of a cinematic in a column, each a line below the one before. */
static void camera_stack_messages(GameplayCamera *pool, f32 spacing) {
    CCameraText *node = (CCameraText *)(pool->objects.head);
    if (node == 0) {
        return;
    }
    node->y = (f32)g_hudReferenceViewportHeight * 0.81f;
    for (CCameraText *msg = (CCameraText *)(node->next); msg != 0; msg = (CCameraText *)(msg->next)) {
        msg->y = node->y + spacing;
        node = msg;
    }
}

void Camera_UpdateScreenMessages(struct ScreenMessageOwner *owner, GameplayCamera *pool) {
    f32 spacing;
    f32 fade;
    CCameraText *node;
    CCameraText *msg;
    CCameraText *waiting;

    spacing = 9.0f;
    if (pool != 0) {
        camera_stack_messages(pool, spacing);
        for (msg = ((CCameraText *)(pool->objects.tail)); msg != 0; msg = ((CCameraText *)(msg->prev))) {
#line 2115
            fade = g_frameElapsedTime * 0.06666667f;
            node = msg;
            switch (msg->kind) {
            case 2:
                msg->m_nAlpha = (s32)(sinf(msg->m_ModeTime * 1.5707964f) * 255.0f);
                msg->m_ModeTime += fade;
                if (msg->m_ModeTime > 1.0f) {
                    msg->kind = 3;
                    msg->m_ModeTime = 0.0f;
                }
                break;
            case 1:
                msg->m_nAlpha = 0;
                break;
            case 3:
                msg->m_nAlpha = 255;
                break;
            case 4:
                msg->m_nAlpha = (s32)(cosf(msg->m_ModeTime * 1.5707964f) * 255.0f);
                msg->m_ModeTime += fade;
                if (msg->m_ModeTime > 1.0f) {
                    for (waiting = ((CCameraText *)(pool->objects.head)); waiting != 0; waiting = ((CCameraText *)(waiting->next))) {
#line 2137
                        if (waiting->kind == 1) {
                            waiting->kind = 2;
                            waiting->m_ModeTime = 0.0f;
                        }
                    }
                    node->kind = 0;
                    node->m_ModeTime = 0.0f;
                }
                break;
            default:
                node->m_nAlpha = 0;
                node->kind = 0;
                break;
            }
        }
        for (msg = ((CCameraText *)(pool->objects.tail)); msg != 0; msg = node) {
#line 2153
            node = ((CCameraText *)(msg->prev));
#line 2154
            if (msg->kind == 0) {
                List_RemoveIntrusive(&pool->objects, msg);
                List_PrependIntrusive(&owner->activeMessages, msg);
            }
        }
    }
}

extern float g_cameraMessageResolutionScale;
extern float g_cameraMessageHorizontalOffsetScale;
extern float g_cameraMessageDropScale;
extern float g_cameraMessageVerticalOffsetScale;
extern float g_cameraMessageLargeTextScale;
extern float g_cameraMessageSmallTextScale;
extern float g_cameraMessageDefaultScale;
extern float g_cameraMessageFadeInAngleScale;
extern float g_cameraMessageFullAlpha;
extern float g_cameraMessageFadeOutAngleScale;
extern float g_cameraMessageFadeOutPhase;
extern float g_cameraMessageFadeOutAmplitude;
extern float g_cameraMessageLineOffsetScale;
extern s32 g_frontendCurrentVideoModeIndex;
extern void Onscrn_DrawText(void *, s32, s32, s32, s32, s32, f32, f32);
extern s32 g_creditsTextDrawingEnabled;

/* The rows of the tallest glyph of a line of game text in the font of the open text pass. */
static f32 message_glyph_rows(const u8 *text) {
    f32 rows = 0.0f;
    for (; *text != '\0' && *text != '\n'; text++) {
        R_FontGlyph glyph = {0};
        if (R_FontLookup(g_creditsTextDrawingEnabled, *text == ' ' ? '0' : *text, &glyph)) {
            rows = fmaxf(rows, (f32)glyph.height);
        }
    }
    return rows;
}

/* Fades a drawn message in, holds it and fades it out. The fades count authored frames. The hold runs on frame time,
 * so it steps on every frame. */
static void camera_step_message(CCameraText *message, bool fadeDue) {
    switch (message->kind == 3 || fadeDue ? message->kind : 0) {
    case 2:
        message->m_nAlpha += 31;
        if (message->m_nAlpha >= 255) {
            message->m_nAlpha = 255;
            message->kind = 3;
            message->m_Time = message->m_DisplayTime;
        }
        message->alpha = sinf((f32)message->m_nAlpha * g_cameraMessageFadeInAngleScale);
        break;
    case 3:
        message->m_Time -= g_frameElapsedTime;
        message->m_nAlpha = 255;
        message->alpha = g_cameraMessageFullAlpha;
        if (message->m_Time < 0.0f) {
            message->kind = 4;
            message->m_nAlpha = 128;
        }
        break;
    case 4:
        message->alpha -=
            sinf(g_cameraMessageFadeOutPhase - (f32)message->m_nAlpha * g_cameraMessageFadeOutAngleScale) *
            g_cameraMessageFadeOutAmplitude;
        if (message->alpha < 0.0f) {
            message->alpha = 0.0f;
        }
        message->m_nAlpha -= 12;
        if (message->m_nAlpha < 0) {
            message->m_nAlpha = 0;
            message->kind = 0;
        }
        break;
    default:
        break;
    }
}

void Camera_StepMessages(void *owner, GameplayCamera *racer, bool fadeDue) {
    struct ScreenMessageOwner *race = owner;
    if (Cinema_IsSequenceInWindow() != 0) {
        Camera_UpdateScreenMessages(race, racer);
        return;
    }
    CCameraText *prev;
    for (CCameraText *message = (CCameraText *)(racer->objects.tail); message != 0; message = prev) {
        prev = (CCameraText *)(message->prev);
        if (message->kind != 0) {
            camera_step_message(message, fadeDue);
        }
        if (message->kind == 0) {
            List_RemoveIntrusive(&racer->objects, message);
            List_PrependIntrusive(&race->activeMessages, message);
        }
    }
}

/* The stacked messages a sequence shows. */
static void camera_draw_sequence_messages(const GameplayCamera *pool) {
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeTwo();
    for (CCameraText *msg = (CCameraText *)(pool->objects.tail); msg != 0; msg = (CCameraText *)(msg->prev)) {
        Onscrn_DrawTextF(((void *)(msg->text)), msg->x, msg->y, msg->m_nAlpha, 1, 1, 1.0f, 1.0f);
    }
}

void Camera_DrawMessages(const GameplayCamera *racer) {
    f32 scale;
    f32 width, height, x, y;
    f32 scaleY;
    f32 scaleX;
    f32 offsetY;
    s32 small;
    CCameraText *message;
    f32 drop;
    f32 offsetXf;
    f32 left;
    s32 centered;

    if (Cinema_IsSequenceInWindow() != 0) {
        camera_draw_sequence_messages(racer);
        return;
    }
    scale = g_cameraMessageResolutionScale;
    height = racer->viewHeight;
    width = racer->viewWidth;
    x = racer->viewLeft;
    y = racer->viewTop;
    scaleY = height / (f32)g_hudReferenceViewportHeight;
    scaleX = width / (f32)g_hudReferenceViewportWidth;
    scaleX = scaleY = SplitText_Uniform(scaleX, scaleY);
    small = 1;
    if (!(scaleX < scale) && !(scaleY < scale)) {
        small = 0;
    }
    offsetXf = width * g_cameraMessageHorizontalOffsetScale + x;
    drop = scaleY * g_cameraMessageDropScale;
    left = height * g_cameraMessageVerticalOffsetScale + y;
    offsetY = left - drop;
    f32 below = INFINITY; /* the top of the line drawn last, which no later line reaches into */
    message = (CCameraText *)(racer->objects.tail);
    for (; message != 0; message = (CCameraText *)(message->prev)) {
        if (message->kind != 0) {
            OnScreen_SetupTextRendering();
            if (small || message->pad20 != 0) {
                scale = g_cameraMessageLargeTextScale;
                if (g_frontendCurrentVideoModeIndex == 0) {
                    scale = g_cameraMessageSmallTextScale;
                }
                centered = 1;
            } else {
                scale = g_cameraMessageDefaultScale;
                centered = 1;
            }
            const f32 tall = message_glyph_rows((const u8 *)(message->text)) * message->alpha * scaleY * scale;
            offsetY = fminf(offsetY, below - tall);
            below = offsetY;
            HUD_ANCHOR_BEGIN(HUD_ANCHOR_CENTRE, HUD_ANCHOR_BOTTOM);
            Onscrn_DrawTextF(((void *)(message->text)), offsetXf, offsetY, message->m_nAlpha, centered, centered,
                             message->alpha * scaleX * scale, message->alpha * scaleY * scale);
            HUD_ANCHOR_END();
        }
        offsetY -= scaleY * g_cameraMessageLineOffsetScale / scale;
    }
}

/* 800C8504.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CameraEncodedWordsBlock3[14] = {
    1.0f, 0.5f, 18.0f, 0.8f,
    0.6f, 0.5f, 0.8f, 0.4f,
    0.006159986f, 1.0f, 0.012319972f, 255.0f,
    0.33333334f, 9.0f,
};
#endif

#if defined(VERSION_US_REV1)
const float k_CameraEncodedWordsBlock6[14] = {
    1.0f, 0.5f, 18.0f, 0.8f,
    0.6f, 0.5f, 0.8f, 0.4f,
    0.006159986f, 1.0f, 0.012319972f, 255.0f,
    0.33333334f, 9.0f,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
