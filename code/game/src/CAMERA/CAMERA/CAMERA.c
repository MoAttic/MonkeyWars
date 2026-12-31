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

static int camera_owner_port(const void *owner) {
    enum { CAMERA_OWNER_MAX = 64 };
    SharedPlayer *p;
    int devices[CAMERA_OWNER_MAX];
    int count = 0;
    int self = -1;
    if (!owner) return 0;
    for (p = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; p != 0; p = (SharedPlayer *)p->next) {
        if (count >= CAMERA_OWNER_MAX) G_Fatal("the active player list exceeds %d owners", CAMERA_OWNER_MAX);
        if (p == owner) self = count;
        devices[count++] = Port_LocalControllerPort((const struct ControllerProfile *)p->controller);
    }
    if (self < 0) return 0;
    return Com_SplitPortOf(devices, count, self, COM_SEAT_MAX);
}

/* More slots than cameras can live at once (every seat and the rendering camera), so only a slot left by a camera that
 * is gone, after a level reload moved the pool, is ever taken over. */
enum { CAMERA_HUD_SLOTS = 32, CAMERA_HUD_BUFFERS = 3 };
static_assert(CAMERA_HUD_SLOTS > COM_SEAT_MAX + 1, "a live camera never loses its HUD projection");

typedef struct CameraHudSlot {
    const void *camera;
    uint64_t stored;
    float matrix[CAMERA_HUD_BUFFERS][16];
    bool built[CAMERA_HUD_BUFFERS];
} CameraHudSlot;

static_assert(COM_SEAT_MAX <= S_EVENT_PLAYERS, "every seat of the contract has an audio listener");
static CameraViewState s_viewStates[COM_SEAT_MAX];
/* The surface each seat renders into: window 0 shares the reference surface, any other id is a dedicated surface. */
static Com_SplitSeatSurface s_seatSurfaces[COM_SEAT_MAX];
static int s_activePlayer = -1;

/**
 * Gives a seat a surface of its own, or hands it back to the shared reference surface.
 * @param seat Zero based seat below COM_SEAT_MAX.
 * @param window OS window id of the dedicated surface, 0 for the shared reference surface.
 * @param width Width of the dedicated surface in pixels, ignored for window 0.
 * @param height Height of the dedicated surface in pixels, ignored for window 0.
 */
void Camera_SeatSurfaceSet(int seat, int window, float width, float height) {
    /* The scissor of a view is 16 bit, so a surface beyond that range has no rectangle. */
    if (seat < 0 || seat >= COM_SEAT_MAX || window < 0 ||
        (window != 0 && !(width > 0.0f && height > 0.0f && width <= (float)INT16_MAX && height <= (float)INT16_MAX))) {
        G_Fatal("seat %d refuses the surface of window %d size %gx%g", seat, window, (double)width, (double)height);
    }
    const f32 surfaceWidth = window ? width : 0.0f;
    s_seatSurfaces[seat] = (Com_SplitSeatSurface){window, surfaceWidth, window ? height : 0.0f};
}
static CameraHudSlot s_hudSlots[CAMERA_HUD_SLOTS];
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
    for (int slot = 0; slot < CAMERA_HUD_SLOTS; slot++) {
        if (s_hudSlots[slot].camera == camera && s_hudSlots[slot].built[index]) {
            return s_hudSlots[slot].matrix[index];
        }
    }
    return NULL;
}

/**
 * Keeps the float HUD projection of a camera for Camera_HudProjection. A new camera takes the slot stored longest ago,
 * free slots first.
 * @param camera The gameplay camera.
 * @param index Lighting buffer index.
 * @param matrix Sixteen floats to keep.
 */
static void camera_store_hud_projection(const void *camera, int index, const float *matrix) {
    static uint64_t stores;
    CameraHudSlot *claimed = &s_hudSlots[0];
    if (index < 0 || index >= CAMERA_HUD_BUFFERS) {
        G_Fatal("camera HUD projection buffer %d does not exist", index);
    }
    for (int slot = 0; slot < CAMERA_HUD_SLOTS; slot++) {
        if (s_hudSlots[slot].camera == camera) {
            claimed = &s_hudSlots[slot];
            break;
        }
        if (s_hudSlots[slot].stored < claimed->stored) {
            claimed = &s_hudSlots[slot];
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

void Camera_BlendEnvironmentColors(GameplayCamera *self) {
    u8 target[4];
    const ColorBlendRecord *rec;
    SharedPlayer *node;
    SharedPlayer *ownerNode;
    u32 hold;
    u32 freeze;
    u32 fadeA;
    u32 fadeB;
    u32 endN;
    f32 endA;
    f32 endB;
    f32 t;
    f32 k;
    s32 i;
    u16 *key = ((u16 *)(self->floorPoly));
#line 326

    if (key == 0) {
        if (g_world.mode == 0) {
            return;
        }
        rec = (void *)((u8 *)GetPackSection(((void *)(g_world.modelSections)), 0) + 8);
#line 332
    } else {
        rec = (const ColorBlendRecord *)Scene_GetModelRecordByIndexPointer(&g_world, key);
        if (rec == 0) {
            return;
        }
    }

    hold = 0;
    fadeA = hold;
    fadeB = hold;
    freeze = hold;
    for (node = ((SharedPlayer *)(g_gameSession.menu->m_ActiveList.head)); node != 0; node = ((SharedPlayer *)(((SharedPlayer *)node)->next))) {
#line 344
        if (node->view == self) {
#line 345
            ownerNode = node;
            goto found;
        }
    }
    node = 0;
    ownerNode = 0;
found:
    if (node != 0) {
        hold = 0;
        if (((u32)ownerNode->stateTimer & 0x40U) ||
            ((u32)ownerNode->actor.motionState & 0x1000U)) {
            hold = 1;
        }
        freeze = (u32)node->actor.motionState & 0x20000U;
        fadeA = 0;
        if ((u32)node->actor.motionState & 0x8000U) {
            fadeA = fadeA < hold;
        }
        fadeB = 0;
        if ((u32)node->actor.motionState & 0x10000U) {
            fadeB = fadeB < hold;
        }
    }

    if (key != 0 && (*key != self->lastKey || hold != 0 || freeze != 0)) {
        if (self->lastKey == -1 || hold != 0 || freeze != 0) {
            self->blendTime = 1.0f;
        } else {
            self->blendTime = 0.0f;
        }
        self->lastKey = *key;
        for (i = 0; i < 4; i++) {
            self->secondaryColor[i] = self->color[i];
        }
        self->previousFarPlane = self->farPlane;
        self->previousFogNear = self->fogNear;
        self->previousFieldOfView = self->verticalFieldOfView;
    }

    if (hold != 0 || freeze != 0 || fadeA != 0 || fadeB != 0) {
        for (i = 0; i < 4; i++) {
            target[i] = rec->heldColor[i];
        }
        endN = rec->heldN;
        endA = rec->heldA;
        endB = rec->heldB;
    } else {
        for (i = 0; i < 3; i++) {
            target[i] = rec->color[i];
        }
        target[3] = 0;
        endN = rec->n;
        endA = rec->a;
        endB = rec->b;
    }

    if (g_gameLoopFrameCount == 0 || !(rec->period > 0.0f)) {
        self->blendTime = 1.0f;
    } else {
        f32 progress;
        progress = self->blendTime + g_frameElapsedTime / (rec->period * 15.0f);
        if (1.0f < progress) {
            progress = 1.0f;
        }
        self->blendTime = progress;
    }

    t = self->blendTime;
    k = t * (t * -2.0f) * t + t * (t * 3.0f);

    /* Clamp the interpolated channels to [0, 255] and the scalar to [0, 995]. */
    for (i = 0; i < 4; i++) {
        const f32 channel = (f32)self->secondaryColor[i] + k * ((f32)target[i] - (f32)self->secondaryColor[i]);
        const f32 bounded = 255.0f < channel ? 255.0f : channel;
        self->color[i] = (u8)(u32)(bounded < 0.0f ? 0.0f : bounded);
    }
    const f32 fogNear = (f32)self->previousFogNear + k * ((f32)endN - (f32)self->previousFogNear);
    const f32 boundedNear = 995.0f < fogNear ? 995.0f : fogNear;
    self->fogNear = (s32)(u32)(boundedNear < 0.0f ? 0.0f : boundedNear);

    if (self->zoomBlend > 0.0f) {
        endA += self->zoomBlend * 1024.0f;
    }
    self->farPlane = self->previousFarPlane + k * (endA - self->previousFarPlane);
    self->verticalFieldOfView = self->previousFieldOfView + k * (endB - self->previousFieldOfView);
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

/* Keep the weapon projections alive for the same two frame buffers as the world projection, scaling cleanly
 * across up to 32 simultaneous viewport cameras without hardcoded 1P or 4P limits. */
#define CAMERA_MAX_VIEWS 32
static CameraWeaponProjection weaponProjections[2][CAMERA_MAX_VIEWS];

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
    Com_SplitRoute route;
    int ports[COM_SEAT_MAX];
    int shared = 0;
    Com_SurfaceDivision spec;
    GameplayCamera *view = (GameplayCamera *)state->active.head;
    if (views < 1) {
        return;
    }
    if (views > COM_SEAT_MAX) {
        G_Fatal("%d views exceed the %d seats of the viewport contract", views, COM_SEAT_MAX);
    }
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

/* The weapon projection of the camera's view. An index outside the viewport pool is a fault in the camera pool and
 * stops the run. */
static CameraWeaponProjection *Camera_GetWeaponProjection(const GameplayCamera *camera) {
    if ((u32)camera->index >= CAMERA_MAX_VIEWS) {
        (void)fputs("camera index outside the viewport pool\n", stderr);
        abort();
    }
    return &weaponProjections[g_lightingBufferIndex][camera->index];
}

void Menu_UpdateDialogList(void *);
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
/* Updates the actor view and projection matrices and applies camera effects. */
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) {
    f32 ground_x;
    Node75 *floorPolygon;
    f32 referenceViewMatrix[16];
    f32 composedViewMatrix[16];
    f32 halfTurnMatrix[16];
    f32 inverseRotatedView[16];
    f32 worldToViewMatrix[16];
    f32 right[16];
    f32 horizontalFlipMatrix[16];
    f32 matrix[16];
    f32 hudProjectionMatrix[16];
    CameraModeCallback *modeCallback;
    f32 farPlaneDistance;
    f32 projectionOrFloorScale;
    f32 baseHorizontalSlope;
    f32 horizontalSlope;
    f32 floorSampleZ;
    f32 fovSine;
    f32 verticalSlope;
    f32 fovy;
    f32 floorHeightOffset;
    f32 aspect;
    f32 initial_zoom;
    f32 floorSampleY;
    f32 zoomBlend;
    f32 lightZeroDirectionX;
    f32 lightZeroDirectionY;
    f32 lightZeroDirectionZ;
    f32 lightOneDirectionX;
    f32 lightOneDirectionY;
    f32 lightOneDirectionZ;
    f32 horizontalStretch;
    f32 bobRateBlend;
    f32 verticalStretch;
    s32 sequenceFarPlane;
    s32 captured_state;
    s8 *viewProjectionMatrix;
    s8 *viewOrientationMatrix;
    f32 previousKickStep;

    CameraFrameLights *frameLights;
    SharedPlayer *cameraOwner;
    SharedPlayer *actorCursor;

    actorCursor = g_transientPlayerList;
#line 826
    while (actorCursor != 0) {
        if (((GameplayCamera *)(actorCursor->view)) == camera) {
            cameraOwner = actorCursor;
            goto actor_found;
        }
        actorCursor = actorCursor->next;
#line 832
    }
    cameraOwner = 0;
actor_found:
    camera->elapsed = (f32) (camera->elapsed + g_frameElapsedTime);
    Camera_BlendEnvironmentColors(camera);
    camera->dirty = 1;
    if (Cinema_IsSequenceInWindow() == 0) {
        modeCallback = g_cameraModeCallbacks[camera->mode];
#line 840
        if (modeCallback != 0) {
            modeCallback(camera);
        }
    }
    frameLights = &camera->lights[g_lightingBufferIndex];
    Camera_LookAt(referenceViewMatrix, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
    if ((Cinema_IsSequenceInWindow() != 0) && (camera != &g_gameSession.players->rendering)) {
        Cinema_UpdateSequenceTrack(camera);
    }
    zoomBlend = camera->zoomBlend;
    initial_zoom = camera->zoomFov;
    Camera_BuildShakenViewTransform(camera);
    if (Cinema_IsSequenceInWindow() == 0) {
        Weapon_UpdateShakeAxis(&camera->shake.x);
        Weapon_UpdateShakeAxis(&camera->shake.y);
        Weapon_UpdateShakeAxis(&camera->shake.z);
    }
    viewOrientationMatrix = (s8 *)camera->viewOrient;
    Graphu64_GetMatrixTranslation(viewOrientationMatrix, &camera->position.x);
    Graphu64_InvertAffineMatrix(camera->inverseViewOrient, (f32 *) (void *)viewOrientationMatrix);
    BuildYawMatrix(halfTurnMatrix, 3.1415927f);
    Graphu64_MultiplyAffineMatrices(composedViewMatrix, halfTurnMatrix, (f32 *) (void *)viewOrientationMatrix);
    Graphu64_InvertAffineMatrix(inverseRotatedView, composedViewMatrix);
    Graphu64_MultiplyAffineMatrices(worldToViewMatrix, inverseRotatedView, referenceViewMatrix);
    CopyMatrix(camera->worldToView, worldToViewMatrix);
    if ((cameraOwner != 0) && ((u32)cameraOwner->stateTimer & 0x40U) &&(camera->bobSuppressed == 0) && (Cinema_IsSequenceInWindow() == 0)) {
        f32 inverseBobRateBlend;
        horizontalStretch = (((camera->bobAmplitudeX * 0.5f * (sinf(camera->bobPhaseX) + 1.0f)) + 0.8f) > 1.0f) ? 1.0f : ((camera->bobAmplitudeX * 0.5f * (sinf(camera->bobPhaseX) + 1.0f)) + 0.8f);
        camera->stretchX = horizontalStretch;
        verticalStretch = (((camera->bobAmplitudeY * 0.5f * (sinf(camera->bobPhaseY) + 1.0f)) + 0.9f) > 1.0f) ? 1.0f : ((camera->bobAmplitudeY * 0.5f * (sinf(camera->bobPhaseY) + 1.0f)) + 0.9f);
        camera->stretchY = verticalStretch;
        camera->bobPhaseX = (f32) (camera->bobPhaseX + (g_frameElapsedTime * camera->bobRateX));
        camera->bobPhaseY = (f32) (camera->bobPhaseY + (g_frameElapsedTime * camera->bobRateY));
        bobRateBlend = cameraOwner->verticalSpeed * 2.5f;
        if (bobRateBlend < 0.0f) {
            bobRateBlend = 0.0f;
        } else if (bobRateBlend > 1.0f) {
            bobRateBlend = 1.0f;
        }
        Graphu64_EaseValueToward(&camera->bobAmplitudeX, 0.1f, 0.5f, g_frameElapsedTime);
        Graphu64_EaseValueToward(&camera->bobAmplitudeY, 0.05f, 0.5f, g_frameElapsedTime);
        inverseBobRateBlend = 1.0f - bobRateBlend;
        Graphu64_EaseValueToward(&camera->bobRateX, (bobRateBlend * 0.104719765f) + (inverseBobRateBlend * 0.06981318f), 0.16666667f, g_frameElapsedTime);
        Graphu64_EaseValueToward(&camera->bobRateY, (bobRateBlend * 0.087266475f) + (inverseBobRateBlend * 0.03490659f), 0.16666667f, g_frameElapsedTime);
    } else {
        camera->stretchY = 1.0f;
        camera->stretchX = 1.0f;
    }
    previousKickStep = camera->kickStep;
    if (previousKickStep != 50.0f) {
        camera->stretchY = ((50.0f - previousKickStep) * 0.08f) + 1.0f;
        camera->kickStep = previousKickStep + g_frameElapsedTime * 10.0f;
        if (camera->kickStep > 50.0f) {
            camera->kickStep = 50.0f;
        }
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        fovy = Cinema_GetSequenceResponse();
    } else {
        if (Camera_TakesMenuLens(G_FrontendActive(), G_FrontendModeOne() == 1, g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0,
                                 camera == &g_gameSession.players->rendering)) {
            fovy = CAMERA_MENU_FOVY;
        } else if (zoomBlend != 0.0f) {
            fovy = (zoomBlend * (initial_zoom - 75.0f)) + 75.0f;
        } else {
            fovy = 75.0f;
        }
    }
    /* A cinematic skips the rectangle solve, so a camera that never had a rectangle takes the aspect of its seat. */
    if ((Cinema_IsSequenceInWindow() != 0) && (camera != &g_gameSession.players->rendering) &&
        camera->viewWidth > 0.0f && camera->viewHeight > 0.0f) {
        aspect = camera->viewWidth / camera->viewHeight;
    } else {
        aspect = Camera_SeatAspect(camera);
    }
    fovy = fovy * 0.017453294f;
    fovSine = sinf(fovy);
    verticalSlope = fovSine / cosf(fovy);
    baseHorizontalSlope = verticalSlope * CAMERA_FOVY_SHAPE;
    verticalSlope = baseHorizontalSlope / aspect;
    verticalSlope = verticalSlope / camera->stretchY;
    horizontalSlope = baseHorizontalSlope / camera->stretchX;
    projectionOrFloorScale = 1.0f;
    fovy = Graphu64_ArcCos(sqrtf(projectionOrFloorScale / ((verticalSlope * verticalSlope) + 1.0f)));
    fovy = fovy * 57.295776f;
    farPlaneDistance = camera->farPlane;
    aspect = horizontalSlope / verticalSlope;
    /* Only actor-owned world cameras, in play and behind the pause menu (the pause frontend
       is active while the paused world keeps drawing). Menus and the separate HUD projection
       use the original angle, and a cinematic owns its lens for the whole sequence. */
    f32 custom_fovy;
    const int custom_fov = cameraOwner != 0 &&
                           (!G_FrontendActive() || g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0) &&
                           Cinema_IsSequenceInWindow() == 0 && Cinema_IsSequenceActive() == 0 &&
                           Camera_GameplayFovy(camera_owner_port(cameraOwner), zoomBlend, initial_zoom, &custom_fovy);
    const float filledAspect = Camera_FilledAspect(camera);
    CameraWeaponProjection *weaponProjection = Camera_GetWeaponProjection(camera);
    if (weaponProjection != 0) {
        if (custom_fov || filledAspect != CAMERA_BASE_ASPECT) {
            /* Keep the cartridge's zoom, bob and kick on the held weapon, at its edge of the picture. Both
             * lenses use the same depth terms, so they share perspNorm. */
            float weaponFovy = fovy, weaponAspect = aspect;
            Camera_FitLens(filledAspect, &weaponFovy, &weaponAspect);
            Camera_Perspective(right, 0, weaponFovy, weaponAspect, CAMERA_NEAR_PLANE, camera->farPlane, 1.0f - (zoomBlend * 0.95f));
            Graphu64_BuildScaleMatrix(horizontalFlipMatrix, -1.0f, 1.0f, 1.0f);
            Graphu64_MultiplyMatrices(composedViewMatrix, worldToViewMatrix, right);
            Graphu64_MultiplyMatrices(weaponProjection->matrix, composedViewMatrix, horizontalFlipMatrix);
            Camera_AnchorWeapon(weaponProjection->matrix, filledAspect);
            Graphu64_ClampMatrixToFixedRange(weaponProjection->matrix);
            weaponProjection->fovy = fovy;
            weaponProjection->camera = camera;
        } else if (weaponProjection->camera == camera) {
            weaponProjection->camera = 0;
        }
    }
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
    camera->farHalfWidth = (f32) (farPlaneDistance * horizontalSlope);
    camera->farHalfHeight = (f32) (farPlaneDistance * verticalSlope);
    if (Cinema_IsSequenceInWindow() != 0) {
        sequenceFarPlane = (s32) (Cinema_GetScaledSequenceValue());
        if (sequenceFarPlane > 0) {
            camera->farPlane = (f32) sequenceFarPlane;
        }
    }
    Camera_Perspective(right, &camera->perspNorm, fovy, aspect, CAMERA_NEAR_PLANE, camera->farPlane, 1.0f - (zoomBlend * 0.95f));
    Graphu64_BuildScaleMatrix(horizontalFlipMatrix, -1.0f, 1.0f, 1.0f);
    Graphu64_MultiplyMatrices(composedViewMatrix, worldToViewMatrix, (f32 *) right);
    viewProjectionMatrix = (s8 *)camera->viewProjection;
    Graphu64_MultiplyMatrices((f32 *) (void *)viewProjectionMatrix, composedViewMatrix, horizontalFlipMatrix);
    Graphu64_ClampMatrixToFixedRange((f32 *) (void *)viewProjectionMatrix);
    GraphU64_PackFixedMatrix((f32 *) (void *)viewProjectionMatrix, camera->projection[g_lightingBufferIndex]);
    /* Entering or leaving a cinematic window is a cut, and so is a view passed to another bot: the tag carries the window
     * bit and the pass count so the track snaps. */
    const uint64_t shot = (uint64_t)(uint32_t)camera->mode | ((uint64_t)(Cinema_IsSequenceInWindow() != 0) << 32U) |
                          ((uint64_t)G_ShowcaseViewCut() << 33U);
    R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_PROJ, 0, shot,
                         (uintptr_t)camera->projection[g_lightingBufferIndex], (const float *)(void *)viewProjectionMatrix,
                         R_INTERP_FLAG_NONE);
    const float eye[3] = {camera->position.x, camera->position.y, camera->position.z};
    R_InterpGlobalRecordPlace((uint64_t)(uintptr_t)camera, shot, eye);
    CopyMatrix(matrix, worldToViewMatrix);
    if (g_gameSession.mode == 4) {
        PitchMatrix(matrix, camera->elapsed * 0.010908309f);
        YawMatrix(matrix, camera->elapsed * 0.008726647f);
    }
    Graphu64_ClampMatrixToFixedRange(matrix);
    lightZeroDirectionX = matrix[0] * 128.0f;
    if (!(lightZeroDirectionX <= 127.0f)) {
        lightZeroDirectionX = 127.0f;
    }
    frameLights->light0DirX = (s8) (s32) lightZeroDirectionX;
    lightZeroDirectionY = matrix[4] * 128.0f;
    if (!(lightZeroDirectionY <= 127.0f)) {
        lightZeroDirectionY = 127.0f;
    }
    frameLights->light0DirY = (s8) (s32) lightZeroDirectionY;
    lightZeroDirectionZ = matrix[8] * 128.0f;
    if (!(lightZeroDirectionZ <= 127.0f)) {
        lightZeroDirectionZ = 127.0f;
    }
    frameLights->light0DirZ = (s8) (s32) lightZeroDirectionZ;
    lightOneDirectionX = matrix[1] * 128.0f;
    if (!(lightOneDirectionX <= 127.0f)) {
        lightOneDirectionX = 127.0f;
    }
    frameLights->light1DirX = (s8) (s32) lightOneDirectionX;
    lightOneDirectionY = matrix[5] * 128.0f;
    if (!(lightOneDirectionY <= 127.0f)) {
        lightOneDirectionY = 127.0f;
    }
    frameLights->light1DirY = (s8) (s32) lightOneDirectionY;
    lightOneDirectionZ = matrix[9] * 128.0f;
    if (!(lightOneDirectionZ <= 127.0f)) {
        lightOneDirectionZ = 127.0f;
    }
    frameLights->light1DirZ = (s8) (s32) lightOneDirectionZ;
    frameLights->light0R = 0;
    frameLights->light0G = 0;
    frameLights->light0B = 0;
    frameLights->light0PadA = 0;
    frameLights->light0CopyR = 0;
    frameLights->light0CopyG = 0;
    frameLights->light0CopyB = 0;
    frameLights->light0PadB = 0;
    frameLights->light1R = 0;
    frameLights->light1G = 128;
    frameLights->light1B = 0;
    frameLights->light1PadA = 0;
    frameLights->light1CopyR = 0;
    frameLights->light1CopyG = 128;
    frameLights->light1CopyB = 0;
    frameLights->light1PadB = 0;
    {
        /* The pane's pixels against the shape its projection was built for decide how much wider the cull reaches. */
        uint32_t targetW = 0, targetH = 0;
        Hud_TargetSize(&targetW, &targetH);
        Camera_SetCullPane((float)targetW * camera->viewWidth / (float)g_hudReferenceViewportWidth,
                           (float)targetH * camera->viewHeight / (float)g_hudReferenceViewportHeight, camera->aspect);
    }
    camera_update_frustum_bounds(camera, custom_fov);
    MatrixFromQuaternion(&camera->billboardQuaternion.x, camera->faceScreen);
    BuildYawMatrix(camera->faceScreenUpright, camera->cached.y);
    {
        Camera_Perspective(right, &camera->hudPerspNorm, 47.5f, Com_SplitAspect((f32) g_hudReferenceViewportWidth, (f32) g_hudReferenceViewportHeight), CAMERA_NEAR_PLANE, 7168.0f, 1.0f);
        Graphu64_IdentityMatrix(worldToViewMatrix);
        Graphu64_MultiplyMatrices(composedViewMatrix, worldToViewMatrix, (f32 *) right);
        Graphu64_BuildScaleMatrix(horizontalFlipMatrix, -1.0f, 1.0f, 1.0f);
        Graphu64_MultiplyMatrices(hudProjectionMatrix, composedViewMatrix, horizontalFlipMatrix);
        Graphu64_ClampMatrixToFixedRange(hudProjectionMatrix);
        GraphU64_PackFixedMatrix(hudProjectionMatrix, camera->hudProjection[g_lightingBufferIndex]);
        camera_store_hud_projection(camera, g_lightingBufferIndex, hudProjectionMatrix);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_HUD_PROJ, 0, 0,
                             (uintptr_t)camera->hudProjection[g_lightingBufferIndex], hudProjectionMatrix,
                             R_INTERP_FLAG_NONE);
    }
    Sky_UpdateSceneEffects(&camera->sceneEffects, camera);
    Menu_UpdateDialogList(&camera->messageList);
    if (Cinema_IsSequenceInWindow() != 0) {
        ((camera->floorPoly) = (((void *)(Scene_FindFloorPolygon(&g_world, (struct CVector3_t *)(void *)&camera->floorSampleX)))));
#line 1022
    }
    captured_state = g_defaultCameraSurfaceType;
    camera->floorSurface = captured_state;
    floorPolygon = (Node75 *)(camera->floorPoly);
#line 1026
    ground_x = camera->floorSampleX;
    floorSampleY = camera->floorSampleY;
    floorSampleZ = camera->floorSampleZ;
    floorHeightOffset = camera->floorHeightOffset;
    if ((floorPolygon != 0) && (Cinema_IsSequenceInWindow() == 0)) {
        projectionOrFloorScale = ((floorSampleY + floorHeightOffset) - Region_GetPolygonHeight(floorPolygon, ground_x, floorSampleZ)) * 0.09765625f;
        if ((projectionOrFloorScale < 11.0f) && (projectionOrFloorScale > 5.0f)) {
            camera->floorSurface = floorPolygon->mask;
        }
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        camera->floorSurface = (s32) g_defaultCameraSurfaceType;
    }
    if (camera->zoomBlend > 0.0f) {
        camera->floorSurface = (s32) g_defaultCameraSurfaceType;
    }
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

/* Capture the projection and viewport before clearing the view. */
void Camera_SetupViewportAndFog(GameplayCamera *view) {
    u8 red, green, blue;
    s16 uly, ulx, lrx, lry;
    s32 flag;
    u32 color;
    s16 maxx, maxy;
    f32 width, height, x, y;
    SharedPlayer *const owner = find_owner(view);
    const int seat = camera_owner_port(owner);
    /* The seat clamps into its own surface: the dedicated one when it holds one, the reference surface otherwise. */
    const f32 surfaceW = s_seatSurfaces[seat].window ? s_seatSurfaces[seat].width : (f32)g_hudReferenceViewportWidth;
    const f32 surfaceH = s_seatSurfaces[seat].window ? s_seatSurfaces[seat].height : (f32)g_hudReferenceViewportHeight;
    view->pixelXScale = view->fadeScalarOne;
    view->pixelYScale = view->fadeScalarTwo;
    x = view->viewLeft;
    y = view->viewTop;
    width = view->viewWidth;
    maxx = (s16)((s32)surfaceW - 1);
    height = view->viewHeight;
    ulx = (s16)x;
    maxy = (s16)((s32)surfaceH - 1);
    uly = (s16)y;
    lrx = (s16)(x + width);
    lry = (s16)(y + height);
    if ((f32)lrx > surfaceW - 1.0f) {
        lrx = maxx;
    }
    if (ulx < 0) {
        ulx = 0;
    }
    if (uly < 0) {
        uly = 0;
    }
    if ((f32)lry > surfaceH - 1.0f) {
        lry = maxy;
    }
    /* The ownerless rendering camera resolves to seat 0. While a player camera is active it must not overwrite the view
     * state and the projection that player's camera solved for the seat. */
    if (Com_SplitViewMayWriteSeat(owner != 0, g_gameSession.players->active.count)) {
        const int player = seat;
        CameraViewState *state = &s_viewStates[player];
        uint32_t targetW = 0, targetH = 0;
        Camera_WorldViewSet(player, view);
        Hud_TargetSize(&targetW, &targetH);
        if (targetW == 0 || targetH == 0) {
            G_Fatal("Camera_SetupViewportAndFog ran with no open native render target");
        }
        Com_SurfaceEdges clamped;
        (void)Com_SplitClamp(x, y, width, height, surfaceW, surfaceH, &clamped);
        /* The open HUD frame maps the view: the full target, or the contain frame of a boot screen. */
        const f32 vx0 = Hud_TargetX(clamped.left);
        const f32 vy0 = Hud_TargetY(clamped.top);
        const f32 vx1 = Hud_TargetX(clamped.right);
        const f32 vy1 = Hud_TargetY(clamped.bottom);
        if (owner != 0) {
            /* The listener of every local seat follows the camera of that seat. */
            float listener[3] = {view->position.x, view->position.y, view->position.z};
            float forward[3];
            if (Com_SplitForward(view->worldToView, forward)) {
                S_ListenerSet(player, listener, forward);
                S_ListenerBody(player, (intptr_t)owner);
            }
        }
        /* The scissor is the cover the HUD pass of the same view uses, so both draw the same pixels. */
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
        {
            /* The cartridge's fog position runs 0 to 1000 along the encoded depth, and the camera blends its near edge. */
            u8 fogRed = Camera_TopFiveBits((u32)view->color[0]);
            u8 fogGreen = Camera_TopFiveBits((u32)view->color[1]);
            u8 fogBlue = Camera_TopFiveBits((u32)view->color[2]);
            if ((u32)g_gameSettings.flags & 0x4000U) {
                fogRed = fogGreen = fogBlue = 0;
            }
            state->fog = (R_FogState){.enabled = true,
                                      .mode = R_FOG_LINEAR_DEPTH,
                                      .color = {(f32)(Camera_WidenFiveBits(fogRed)) / 255.0f,
                                                (f32)(Camera_WidenFiveBits(fogGreen)) / 255.0f,
                                                (f32)(Camera_WidenFiveBits(fogBlue)) / 255.0f, 1.0f},
                                      .near_plane = (f32)view->fogNear / CAMERA_FOG_DEPTH_UNITS,
                                      .far_plane = 1.0f,
                                      .mix = R_FOG_MIX_COLOR};
        }
        s_activePlayer = player;
    }
    Geometry_SetViewEffect(view->monochrome);
    if (view != (GameplayCamera *)&g_gameSession.players->rendering) {
        Textload_SetTextureEffect((unsigned int)view->monochrome);
    }
    TextLoad_ResetTextureCache();
    flag = 0;
    if (G_FrontendActive()) {
        flag = UI_ScreenTop(UI_LAYER_MENU) != 2;
    }
    if (view != (GameplayCamera *)&g_gameSession.players->rendering || g_gameSession.players->active.count == 0 || flag != 0) {
        ClearDepthRect(&g_gameSession, ulx, lrx, uly, lry, view->monochrome);
        if ((u32)g_gameSettings.flags & 0x4000U) {
            red = 0;
            green = 0;
            blue = 0;
        } else {
            red = Camera_TopFiveBits((u32)view->color[0]);
            green = Camera_TopFiveBits((u32)view->color[1]);
            blue = Camera_TopFiveBits((u32)view->color[2]);
        }
        if (Cinema_IsSequenceInWindow() != 0) {
            color = Cinema_GetSequenceProperty();
            if (color != 0xFF00) {
                Camera_UnpackColor(color, &red, &green, &blue);
            }
        }
        if (view != (GameplayCamera *)&g_gameSession.players->rendering || g_gameSession.mode == 3) {
            Com_SurfaceEdges fill;
            (void)Com_SplitClamp(x, y, width, height, surfaceW, surfaceH, &fill);
            const f32 fx0 = fill.left;
            const f32 fy0 = fill.top;
            const f32 fx1 = fill.right;
            const f32 fy1 = fill.bottom;
            if (view->monochrome != 0) {
                Hud_Fill(fx0, fy0, fx1, fy1, 0, 0, 0, 255);
            } else {
                Hud_Fill(fx0, fy0, fx1, fy1, Camera_WidenFiveBits(red), Camera_WidenFiveBits(green),
                         Camera_WidenFiveBits(blue), 255);
            }
            Hud_Flush();
        }
    }
    if (view != (GameplayCamera *)&g_gameSession.players->rendering) {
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
        const GameplayCamera *camera = (const GameplayCamera *)(void *)view;
        CameraWeaponProjection *weaponProjection = Camera_GetWeaponProjection(camera);
        static _Alignas(u32) char weaponRecord[64]; /* a fixed matrix, written as words */
        const int player = camera_owner_port(find_owner((GameplayCamera *)(void *)view));
        bool weaponActive = false;
        if (weaponProjection != 0 && weaponProjection->camera == camera) {
            GraphU64_PackFixedMatrix(weaponProjection->matrix, weaponRecord);
            R_InterpGlobalRecord((uint64_t)(uintptr_t)camera, R_INTERP_CAMERA_WEAPON_PROJ, 0,
                                 (uint64_t)(uint32_t)camera->mode |
                                     ((uint64_t)(Cinema_IsSequenceInWindow() != 0) << 32U),
                                 (uintptr_t)weaponRecord, weaponProjection->matrix, R_INTERP_FLAG_NONE);
            if (R_ViewSet(player, weaponProjection->matrix, k_identityModelview) != MOTECH_OK) {
                G_Fatal("R_ViewSet for the weapon view of player %d failed", player);
            }
            weaponActive = true;
        }
        Playerai_DrawViewPlayer(g_gameSession.menu, view);
        if (weaponActive) {
            const ParticlePass weaponPass = {PARTICLE_PASS_WEAPON, weaponProjection->fovy};
            Scene_DrawWorldParticlesPass(world, view, weaponPass);
            Camera_WorldViewSet(player, camera);
        }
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
/* Update split-screen rectangles, advance transient effects, and merge visible bounds. */
void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state) {
    f32 volumeMinZ;
    f32 volumeMaxX;
    f32 volumeMaxY;
    f32 volumeMaxZ;
    f32 clipMinX;
    f32 clipMinY;
    f32 clipMinZ;
    f32 clipMaxX;
    f32 clipMaxY;
    f32 clipMaxZ;
    f32 volumeMinX;
    f32 volumeMinY;
    CShake *nextEffect;
    s32 timer;
    CShake *effect;
    s32 finished;
    u32 xDone;
    u32 yDone;
    u32 zDone;
    ViewFlags *flags;
    GameplayCamera *view;
    Box *clip, *bounds;
    ViewFlags initialFlags;

    effect = ((CShake *)g_gameSession.players->spareList.head);
#line 1518
    view = &state->rendering;
    if (effect != 0) {
        do {
            nextEffect = ((CShake *)(effect->next));
#line 1384
            xDone = Weapon_UpdateShakeAxis(&effect->x);
            yDone = Weapon_UpdateShakeAxis(&effect->y);
            zDone = Weapon_UpdateShakeAxis(&effect->z);
            finished = 0;
            if ((xDone != 0) && (yDone != 0)) {
                finished = zDone > 0U;
            }
            if (finished != 0) {
                List_RemoveIntrusive(&state->spareList, effect);
                List_PrependIntrusive(&state->entryList, effect);
            }
            effect = nextEffect;
            view = &state->rendering;
        } while (effect != 0);
    }
    view->viewWidth = (f32) g_hudReferenceViewportWidth;
    view->viewHeight = (f32) g_hudReferenceViewportHeight;
    view->viewLeft = 0;
    view->viewTop = 0;
    if ((Cinema_IsSequenceInWindow() == 0) && (Cinema_IsSequenceActive() == 0)) {
        Camera_SolveViewRects(state);
    }
    memcpy(&g_cameraClipBounds, state->rendering.clipBounds, sizeof(g_cameraClipBounds));
    memcpy(&g_cameraVolumeBounds, state->rendering.volumeBounds, sizeof(g_cameraVolumeBounds));
    g_cameraRenderFlagState.flags = g_defaultCameraSurfaceType;
    Camera_UpdateViewProjectionAndEffects(&state->rendering);
    view = ((GameplayCamera *)(state->active.head));
#line 1522
    if (view != 0) {
        if ((g_gameSession.simFrozen != 0) || (Cinema_GetPlaybackPauseState() != 0)) {
            Camera_UpdateViewProjectionAndEffects(view);
        }
        if ((Cinema_IsSequenceInWindow() != 0) || (Cinema_IsSequenceActive() != 0)) {
            Camera_UpdateViewProjectionAndEffects(view);
        }
        memcpy(&g_cameraClipBounds, view->clipBounds, sizeof(g_cameraClipBounds));
        memcpy(&g_cameraVolumeBounds, view->volumeBounds, sizeof(g_cameraVolumeBounds));
        initialFlags.flags = view->floorSurface;
        g_cameraRenderFlagState = initialFlags;
        view = ((GameplayCamera *)(view->next));
#line 1534
        if (view != 0) {
            clip = &g_cameraClipBounds;
            bounds = &g_cameraVolumeBounds;
            flags = &g_cameraRenderFlagState;
            do {
                if ((g_gameSession.simFrozen != 0) || (Cinema_GetPlaybackPauseState() != 0)) {
                    Camera_UpdateViewProjectionAndEffects(view);
                }
                clipMinX = view->clipBounds[0].x;
                if (!(clipMinX <= clip->min.x)) {
                    clipMinX = clip->min.x;
                }
                clip->min.x = clipMinX;
                clipMinY = view->clipBounds[0].y;
                if (!(clipMinY <= clip->min.y)) {
                    clipMinY = clip->min.y;
                }
                clip->min.y = clipMinY;
                clipMinZ = view->clipBounds[0].z;
                if (!(clipMinZ <= clip->min.z)) {
                    clipMinZ = clip->min.z;
                }
                clip->min.z = clipMinZ;
                clipMaxX = view->clipBounds[1].x;
                if (!(clip->max.x <= clipMaxX)) {
                    clipMaxX = clip->max.x;
                }
                clip->max.x = clipMaxX;
                clipMaxY = view->clipBounds[1].y;
                if (!(clip->max.y <= clipMaxY)) {
                    clipMaxY = clip->max.y;
                }
                clip->max.y = clipMaxY;
                clipMaxZ = view->clipBounds[1].z;
                if (!(clip->max.z <= clipMaxZ)) {
                    clipMaxZ = clip->max.z;
                }
                clip->max.z = clipMaxZ;
                volumeMinX = view->volumeBounds[0].x;
                if (!(volumeMinX <= bounds->min.x)) {
                    volumeMinX = bounds->min.x;
                }
                bounds->min.x = volumeMinX;
                volumeMinY = view->volumeBounds[0].y;
                if (!(volumeMinY <= bounds->min.y)) {
                    volumeMinY = bounds->min.y;
                }
                bounds->min.y = volumeMinY;
                volumeMinZ = view->volumeBounds[0].z;
                if (!(volumeMinZ <= bounds->min.z)) {
                    volumeMinZ = bounds->min.z;
                }
                bounds->min.z = volumeMinZ;
                volumeMaxX = view->volumeBounds[1].x;
                if (!(bounds->max.x <= volumeMaxX)) {
                    volumeMaxX = bounds->max.x;
                }
                bounds->max.x = volumeMaxX;
                volumeMaxY = view->volumeBounds[1].y;
                if (!(bounds->max.y <= volumeMaxY)) {
                    volumeMaxY = bounds->max.y;
                }
                bounds->max.y = volumeMaxY;
                volumeMaxZ = view->volumeBounds[1].z;
                if (!(bounds->max.z <= volumeMaxZ)) {
                    volumeMaxZ = bounds->max.z;
                }
                bounds->max.z = volumeMaxZ;
                flags->flags = (s32)((u32)flags->flags | (u32)view->floorSurface);
                view = ((GameplayCamera *)(view->next));
#line 1604
            } while (view != 0);
        }
    }

    if (state->word34 != state->active.count) {
        state->word38 = 2;
        state->word34 = state->active.count;
        return;
    }
    timer = state->word38;
    if (timer != 0) {
        state->word38 = (s32) (timer - 1);
    }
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
extern void Menu_DispatchMenuListCallback(void *);
extern s32 Cinema_IsSequenceInWindow(void);
/* Per-frame race update: clears three per-frame flags of the race's own racer, passes the race's first word to Cache_MarkResourceInUse, runs the 30-frame flash timer (restarted while g_gameSession.simFrozen is set or in mode 3) and while it runs clears the screen with a full-screen viewport, scissor and fill before Geometry_InvalidateMaterialKeys, then updates every racer in the list until it ends or Cinema_IsSequenceActive or Cinema_IsSequenceInWindow reports, updates the race's own racer, hands the list to Playerai_DrawViewMatchCountdown when the replay flag of g_playerViewRenderContext is set, and passes the own racer's block at 0x554 to Menu_DispatchMenuListCallback. */
void Camera_DrawActiveViews(void *owner, void *world)
{
    struct ScreenMessageOwner *cameras = owner;
    GameplayCamera *self = (GameplayCamera *)&cameras->rendering;
    GameplayCamera *racer;
    self->color[0] = 0;
    self->color[1] = 0;
    self->color[2] = 0;
    if (cameras->allocation != 0) {
        Cache_MarkResourceInUse(0, ((void *)(cameras->allocation)));
    }
    if (g_gameSession.simFrozen != 0 || Camera_ViewsLeaveGap(Camera_SharedViews(cameras))) {
        g_cameraFramingTransitionTimer = 30.0f;
    }
    if (g_cameraFramingTransitionTimer != 0.0f) {
        g_cameraFramingTransitionTimer -= g_frameElapsedTime;
    }
    if (g_cameraFramingTransitionTimer < 0.0f) {
        g_cameraFramingTransitionTimer = 0.0f;
    }
    if (g_cameraFramingTransitionTimer != 0.0f) {
        racer = ((GameplayCamera *)(cameras->active.head));
#line 1666
        if (racer != 0) {
            Hud_Fill(0, 0, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight, 0, 0, 0, 255);
            Hud_Flush();
            Geometry_InvalidateMaterialKeys();
        }
    }
    for (racer = ((GameplayCamera *)(cameras->active.head)); racer != 0;) {
#line 1686
        const int player = camera_owner_port(find_owner((GameplayCamera *)racer));
        HUD_PANEL_BEGIN_PLAYER(cameras->active.count, player, racer->viewLeft, racer->viewTop, racer->viewWidth, racer->viewHeight); Camera_SetupViewportAndFog(racer);
        Camera_DrawWorldViewLayers((char *) racer, ((char *)(uintptr_t)(world)));
#line 1829
        Camera_DrawViewportOverlays((GameplayCamera *) racer);
        Camera_DrawAndAdvanceMessages(owner, racer);
        HUD_PANEL_END(cameras->active.count); Menu_DispatchMenuListCallback(&racer->messageList); /* menus outside the panel */
        HUD_PANEL_BEGIN_PLAYER(cameras->active.count, player, racer->viewLeft, racer->viewTop, racer->viewWidth, racer->viewHeight); Camera_DrawViewportBorder(racer); HUD_PANEL_END(cameras->active.count);
        if (Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0) {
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
    Camera_DrawAndAdvanceMessages(owner, self);
    if (g_gameSettings.local != 0) {
        racer = ((GameplayCamera *)(cameras->active.head));
#line 1718
        if (racer != 0) {
            Playerai_DrawViewMatchCountdown((void *)g_gameSession.menu, racer);
        }
    }
    HUD_DRAW_FRAME_RATE(cameras->active.count != 0 && g_gameSettings.state != 11 && g_gameSettings.state != 8 && g_gameSettings.counters.state == 0); Menu_DispatchMenuListCallback(&self->messageList);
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


extern ScreenMessageSubstitutionSource g_screenMessageSubstitutionSource;

static inline CCameraText *recycle(struct ScreenMessageOwner *owner, GameplayCamera *pool) {
    CCameraText *oldest;

    oldest = ((CCameraText *)(owner->activeMessages.head));
#line 1793
    if (oldest != 0) {
        Gsky_ClearScreenMessage(oldest);
        List_RemoveIntrusive(&owner->activeMessages, oldest);
        List_AppendIntrusive(&pool->objects, oldest);
    }
    return oldest;
}

static inline CCameraText *post_lines(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text, s32 kind, f32 size, intptr_t target) {
    CCameraText *message;
    s32 height;
    u8 *line;
    u8 *p;

    message = 0;
    if (pool == 0) {
        return message;
    }
    if (ScreenMessage_UsesSubstitution(text, &g_screenMessageSubstitutionSource)) {
        text = ((u8 *)(g_screenMessageSubstitutionReplacement));
#line 1813
    }
    line = text;
    /* Every newline ends a line, so a blank or leading line never joins the text that follows it. */
    for (p = text;; p++) {
        if (*p != '\n' && *p != 0) {
            continue;
        }
        if (line != p) {
            message = recycle(owner, pool);
            if (message != 0) {
                message->kind = kind;
                ((message->text) = (line));
#line 1824
                message->m_nAlpha = 0;
                message->alpha = 1.0f;
                message->m_DisplayTime = size * 15.0f;
                message->target = target;
                message->pad20 = 0;
                message->m_ModeTime = 0;
                message->pad2C = 0;
                message->m_XScale = 1.0f;
                message->m_YScale = 1.0f;
                height = g_hudReferenceViewportHeight;
                const s32 centre = g_hudReferenceViewportWidth / 2;
                message->x = (f32)centre;
                message->y = (f32)(height - 80);
            }
        }
        if (*p == 0) {
            break;
        }
        line = p + 1;
    }
    return message;
}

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
    return post_lines(owner, pool, text, kind, 1.0f, -1);
}

extern void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
#line 2092
void Camera_UpdateScreenMessages(struct ScreenMessageOwner *owner, GameplayCamera *pool) {
    f32 spacing;
    f32 fade;
    CCameraText *node;
    CCameraText *msg;
    CCameraText *waiting;

    spacing = 9.0f;
    if (pool != 0) {
        OnScreen_SetupTextRendering();
        OnScreen_LoadTextTileModeTwo();
        node = ((CCameraText *)(pool->objects.head));
#line 2104
        if (node != 0) {
            node->y = (f32)g_hudReferenceViewportHeight * 0.81f;
            for (msg = ((CCameraText *)(node->next)); msg != 0; msg = ((CCameraText *)(msg->next))) {
#line 2107
                msg->y = node->y + spacing;
                node = msg;
            }
        }
        for (msg = ((CCameraText *)(pool->objects.tail)); msg != 0; msg = ((CCameraText *)(msg->prev))) {
#line 2112
            Onscrn_DrawTextF(((void *)(msg->text)), msg->x, msg->y, msg->m_nAlpha, 1, 1, 1.0f, 1.0f);
#line 2113
        }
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

/* Draws and advances the screen messages of one view, retiring finished ones. */
void Camera_DrawAndAdvanceMessages(void *owner, GameplayCamera *racer) {
    struct ScreenMessageOwner *race = owner;
    f32 scale;
    f32 width, height, x, y;
    f32 scaleY;
    f32 scaleX;
    f32 offsetY;
    s32 small;
    CCameraText *message;
    CCameraText *prev;
    f32 drop;
    f32 offsetXf;
    f32 left;
    s32 centered;

    if (Cinema_IsSequenceInWindow() != 0) {
        Camera_UpdateScreenMessages((struct ScreenMessageOwner *)race, (GameplayCamera *)racer);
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
    message = ((CCameraText *)(((GameplayCamera *)racer)->objects.tail));
#line 2214
    for (; message != 0; message = prev) {
        prev = ((CCameraText *)(message->prev));
#line 2216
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
#line 2231
            /* The fades count authored frames. The hold runs on frame time, so it steps on every frame. */
            switch (message->kind == 3 || Game_AuthoredFrameDue() ? message->kind : 0) {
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
                left = message->m_Time;
                message->m_nAlpha = 255;
                message->alpha = g_cameraMessageFullAlpha;
                if (left < 0.0f) {
                    message->kind = 4;
                    message->m_nAlpha = 128;
                }
                break;
            case 4:
                message->alpha -= sinf(g_cameraMessageFadeOutPhase - (f32)message->m_nAlpha * g_cameraMessageFadeOutAngleScale) * g_cameraMessageFadeOutAmplitude;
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
        if (message->kind == 0) {
            List_RemoveIntrusive(&((GameplayCamera *)racer)->objects, message);
            List_PrependIntrusive(&race->activeMessages, message);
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
