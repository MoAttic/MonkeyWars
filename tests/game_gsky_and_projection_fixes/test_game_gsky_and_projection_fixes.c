/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera projection, distance, fade, shake and frame counter units at their edges: odd
 * viewports, a zero or huge clip w, coordinates that are not finite, missing inputs, indices past a
 * table and an exhausted resource cache. */
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/FRAME_RATE_HUD.H"
#include "PORT/GAME_FAIL.H"
#include "renderer/r_model.h"
#include "test_check.h"

#include <math.h>
#include <setjmp.h>
#include <string.h>

extern void Gsky_ProjectToScreen(void *view, void *point, f32 *screenX, f32 *screenY);
extern void Gsky_LoadProjectionMatrix(void *camera);
extern s32 Gsky_ContainsVisiblePoint(void *camera, CVector3 point);
extern f32 Gsky_GetDistanceTo(void *camera, CVector3 *position);
extern void Gsky_GetFloorSurfaceShake(void *camera, CVector3 *out);
extern void Gsky_GetMaskedEffectColor(GameplayCamera *camera, s8 *red, s8 *green, s8 *blue);
extern void *Gsky_FindScreenMessage(void *view);
extern void *Gsky_GetObjectPositionAt260(void *destination, void *source);
extern void Gsky_ResetFadeState(void *camera);
extern void Gsky_ResetHeadBob(GameplayCamera *camera);
extern void Gsky_SetDamageEffect(GameplayCamera *camera, signed char mode, signed char delay);
extern void Gsky_SetGameplayMode(void *camera, s16 mode);
extern void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bobSuppression, f32 one, f32 two,
                                     f32 three, f32 four, f32 x, f32 y, f32 z, f32 height,
                                     Shared_Quad data, void *polygon, f32 blend, f32 fov);
extern void Gsky_StartFade(GameplayCamera *camera, s32 mode, s32 start, s32 end, s32 step, s32 red,
                           s32 green, s32 blue);
extern void Gsky_StartFadeModeOne(GameplayCamera *camera);
extern int Gsky_StartFadeModeTwo(GameplayCamera *camera);
extern void Gsky_StartScaledShake(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 scale, s32 value,
                                  CVector3 position);

/* The globals the units read. */
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
f32 g_matrixClampAndProjectionConstants[2] = {0.0f, 1.0f};
s32 g_lightingBufferIndex;
Shared_World g_world;
Shared_Game g_gameSettings;
__typeof__(g_gameSession) g_gameSession;
int g_defaultCameraSurfaceType = 7;
float k_cameraFadeResetValue[2] = {0.25f, 0.0f};
float k_cameraInitialBobAmplitudeX = 1.0f;
float k_cameraInitialBobAmplitudeY = 2.0f;
float k_cameraInitialBobRateX = 3.0f;
f32 k_cameraInitialBobRateY[2] = {4.0f, 0.1f};
float k_floorSurfaceDistanceScale = 1.0f;
float k_floorSurfaceUpperDistance = 11.0f;
float k_floorSurfaceLowerDistance = 5.0f;
float k_cameraInputSurfaceDistanceScale = 1.0f;
float k_cameraInputSurfaceUpperDistance = 11.0f;
float k_cameraInputSurfaceLowerDistance = 5.0f;
float g_frameElapsedTime = 0.5f; /* one authored frame */
float k_floorShakeTargetHorizontal = 0.5f;
float k_floorShakeTargetVertical = 0.25f;
__typeof__(k_floorShakeHorizontalBlend) k_floorShakeHorizontalBlend = {0.2f};
__typeof__(k_floorShakeHorizontalScale) k_floorShakeHorizontalScale = {0.0174532942f};
__typeof__(k_floorShakeVerticalBlend) k_floorShakeVerticalBlend = {0.1f};
__typeof__(k_floorShakeVerticalScale) k_floorShakeVerticalScale = {10.24f};
int g_messageBufferAllocationLabelStorage;
s32 g_screenMessageAllocationLabel;

static int s_modeCalls;
static void count_mode(struct GameplayCamera *camera) {
    (void)camera;
    s_modeCalls++;
}
CameraModeCallback *g_cameraGameplayModeCallbacks[1][2] = {{count_mode, count_mode}};

/* The neighbours of the units. */
static jmp_buf s_fatal;
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_fatal, 1);
}

static const float *s_hudProjection;
int Camera_PlayerOf(const void *camera) {
    (void)camera;
    return 2;
}
const float *Camera_HudProjection(const void *camera, int index) {
    (void)camera;
    (void)index;
    return s_hudProjection;
}
static int s_viewPlayer = -1;
__typeof__(R_ViewSet(0, 0, 0)) R_ViewSet(int player, const float *projection,
                                         const float *modelview) {
    (void)projection;
    (void)modelview;
    s_viewPlayer = player;
    return MOTECH_OK;
}

static const Shared_Surface *s_surface;
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *modelIndex) {
    (void)world;
    return modelIndex ? s_surface : NULL;
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    return (low + high) * 0.5f;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void *Scene_FindFloorPolygon(struct Shared_World *world, struct CVector3_t *position) {
    (void)world;
    (void)position;
    return NULL;
}
static f32 s_polygonHeight;
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)node;
    (void)x;
    (void)z;
    return s_polygonHeight;
}
void *Cache_AllocateResource(int cache, int bytes, int flags, void *label) {
    (void)cache;
    (void)bytes;
    (void)flags;
    (void)label;
    return NULL;
}
void Cache_DrainAndCompactResources(s32 flags) {
    (void)flags;
}
static int s_released;
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    s_released++;
}

static int s_failures;
static void check(bool condition, const char *description) {
    if (!condition) {
        (void)fprintf(stderr, "FAIL: %s\n", description);
        s_failures++;
    }
}

static GameplayCamera camera;

static void identity(f32 matrix[16]) {
    memset(matrix, 0, 16 * sizeof *matrix);
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
}

static void test_projection(void) {
    static const struct {
        int width, height;
        f32 centreX, centreY;
    } viewports[] = {
        {1, 1, 0.5f, 0.5f}, {320, 240, 160, 120}, {1337, 777, 668.5f, 388.5f}, {419, 1999, 209.5f, 999.5f}};
    CVector3 origin = {0.0f, 0.0f, 0.0f};
    CVector3 huge = {1e30f, -1e30f, 1e30f};
    f32 x, y;

    identity(camera.viewProjection);
    for (size_t i = 0; i < sizeof viewports / sizeof viewports[0]; i++) {
        g_hudReferenceViewportWidth = viewports[i].width;
        g_hudReferenceViewportHeight = viewports[i].height;
        Gsky_ProjectToScreen(&camera, &origin, &x, &y);
        check(x == viewports[i].centreX && y == viewports[i].centreY,
              "the view axis lands on the centre");
        Gsky_ProjectToScreen(&camera, &huge, &x, &y);
        check(!isnan(x) && !isnan(y), "a huge point projects to a number");
    }
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    camera.viewProjection[15] = 0.0f;
    Gsky_ProjectToScreen(&camera, &origin, &x, &y);
    check(isfinite(x) && isfinite(y), "a zero w does not divide");
}

static void test_visibility_and_distance(void) {
    CVector3 inside = {0.0f, 0.0f, 0.0f};
    CVector3 unordered = {NAN, 0.0f, 0.0f};
    CVector3 far = {1e30f, 1e30f, 1e30f};
    CVector3 corner;

    memset(&camera, 0, sizeof camera);
    for (int i = 0; i < 6; i++) {
        camera.clipPlanes[i].x = 1.0f;
        camera.clipPlanes[i].w = 1.0f;
    }
    check(Gsky_ContainsVisiblePoint(&camera, inside) == 1,
          "a point inside all six planes is visible");
    check(Gsky_ContainsVisiblePoint(&camera, unordered) == 0,
          "a point that is not a number is not visible");
    check(Gsky_ContainsVisiblePoint(&camera, far) == 0, "a far point is not visible");
    check(Gsky_GetDistanceTo(&camera, &inside) == 0.0f,
          "the distance to the camera itself is zero");
    check(!(Gsky_GetDistanceTo(&camera, &far) < 1e20f), "a far point is never near");
    check(!(Gsky_GetDistanceTo(&camera, &unordered) < 1e20f),
          "a point that is not a number is never near");
    camera.corners[0] = far;
    Gsky_GetObjectPositionAt260(&corner, &camera);
    check(corner.x == far.x && corner.y == far.y && corner.z == far.z,
          "the first corner is copied");
}

static void test_projection_load(void) {
    static const float matrix[16] = {1.0f};

    s_hudProjection = matrix;
    Gsky_LoadProjectionMatrix(&camera);
    check(s_viewPlayer == 2, "the HUD projection becomes the view of the camera's player");
    s_hudProjection = NULL;
    if (setjmp(s_fatal) == 0) {
        Gsky_LoadProjectionMatrix(&camera);
        check(false, "a camera with no HUD projection stops the game");
    }
}

static void test_fade_shake_and_state(void) {
    CVector3 position = {1.0f, 2.0f, 3.0f};
    s8 red, green, blue;

    memset(&camera, 0, sizeof camera);
    Gsky_StartFade(NULL, 1, 2, 3, 4, 5, 6, 7);
    Gsky_StartFade(&camera, 128, 0, 255, 0, 255, 256, -1);
    check(camera.fadeEnabled == 1 && camera.fadeStep == 0 && (u8)camera.fadeMode == 128 &&
              (u8)camera.fadeEnd == 255,
          "a fade keeps its bytes and takes a zero step");
    check((u8)camera.fadeRed == 255 && camera.fadeGreen == 0 && (u8)camera.fadeBlue == 255,
          "fade colours narrow to their byte");
    Gsky_StartFadeModeOne(&camera);
    check(camera.fadeParameterMode == 1 && camera.fadeParameterState == 0, "fade mode one starts");
    check(Gsky_StartFadeModeTwo(&camera) == 2 && camera.fadeParameterMode == 2,
          "fade mode two starts");
    Gsky_ResetFadeState(&camera);
    check(camera.fadeParameterMode == 0 && camera.fadeScalarOne == 0.25f &&
              camera.fadeScalarTwo == 0.25f,
          "the fade state resets");
    Gsky_ResetHeadBob(NULL);
    Gsky_ResetHeadBob(&camera);
    check(camera.bobAmplitudeY == 2.0f && camera.bobRateY == 4.0f, "the head bob resets");
    Gsky_SetDamageEffect(NULL, 1, 1);
    Gsky_SetDamageEffect(&camera, 127, -128);
    check(camera.mode548 == 127 && camera.mode549 == -128,
          "the damage effect keeps its range ends");

    Gsky_StartScaledShake(NULL, 1.0f, 1.0f, 1.0f, 1.0f, 1, position);
    Gsky_StartScaledShake(&camera, 10.0f, 0.0f, -10.0f, 0.0f, 1, position);
    check(camera.shake.scale == 0.0f && fabsf(camera.shake.firstRate - 1.0f) < 1e-6f &&
              fabsf(camera.shake.thirdRate + 1.0f) < 1e-6f,
          "a shake of no radius is stored as given");

    camera.color[0] = 255;
    camera.color[1] = 7;
    camera.color[2] = 128;
    Gsky_GetMaskedEffectColor(&camera, &red, &green, &blue);
    check((u8)red == 0xF8 && green == 0 && (u8)blue == 128,
          "the effect colour is masked to five bits");
    g_gameSettings.flags = 0x4000;
    Gsky_GetMaskedEffectColor(&camera, &red, &green, &blue);
    check(red == 0 && green == 0 && blue == 0, "the setting blanks the effect colour");
    g_gameSettings.flags = 0;
}

static void test_floor_and_view_inputs(void) {
    static Node75 polygon;
    static Shared_Surface surface;
    Shared_Quad data = {0};
    CVector3 offset = {9.0f, 9.0f, 9.0f};

    memset(&camera, 0, sizeof camera);
    Gsky_GetFloorSurfaceShake(&camera, &offset);
    check(offset.x == 0.0f && offset.y == 0.0f && offset.z == 0.0f, "no floor gives no shake");
    surface.flags = 0x10000;
    s_surface = &surface;
    camera.floorPoly = &polygon;
    Gsky_GetFloorSurfaceShake(&camera, &offset);
    check(fabsf(camera.shakeHorizontal - 0.1f) < 1e-6f && isfinite(offset.y),
          "a shaking floor eases the amplitude in");

    polygon.mask = 99;
    s_polygonHeight = -8.0f;
    Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0, 0, 0, 0, data, &polygon, 0.0f, 3.0f);
    check(camera.floorSurface == 99, "a near floor gives its surface");
    Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0, NAN, 0, 0, data, &polygon, 0.0f, 3.0f);
    check(camera.floorSurface == g_defaultCameraSurfaceType,
          "a height that is not a number gives the default");
    Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0, 0, 0, 0, data, NULL, 0.0f, 3.0f);
    check(camera.floorSurface == g_defaultCameraSurfaceType, "no polygon gives the default");
}

static void test_message_lists(void) {
    static SharedPlayer player;
    static struct ScreenMessageOwner owner;
    int view;

    check(Gsky_FindScreenMessage(&view) == NULL, "an empty list holds nothing");
    player.view = (void *)&view;
    g_transientPlayerList = (void *)&player;
    check(Gsky_FindScreenMessage(&view) == &player, "the player of a view is found");
    check(Gsky_FindScreenMessage(&owner) == NULL, "another view is not found");
    g_transientPlayerList = 0;

    Gsky_ReleaseScreenMessageRendering(&owner);
    Gsky_ReleaseMessageBuffer(&owner);
    check(s_released == 0 && owner.state == 1, "storage that was never allocated is not released");
}

static void test_onscreen_text(void) {
    static const s32 rates[] = {0, 1, 37, 984, 2147483647};
    f32 box[4];

    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        Onscrn_FrameRateLayout(rates[i], 1.0f, 1.0f, box);
        check(box[2] > box[0] && box[2] <= 1.0f && box[3] <= 1.0f,
              "the frame counter fits a one pixel screen");
        Onscrn_FrameRateLayout(rates[i], 419.0f, 1999.0f, box);
        check(box[2] > box[0] && box[2] <= 419.0f && box[3] <= 1999.0f,
              "the frame counter fits a tall screen");
    }
}

static void test_gameplay_mode(void) {
    static const s16 outside[] = {-1, 1, 32767, -32768};

    memset(&camera, 0, sizeof camera);
    Gsky_SetGameplayMode(&camera, 0);
    check(s_modeCalls == 1, "the first mode runs its callback");
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        camera.mode = 0;
        if (setjmp(s_fatal) == 0) {
            Gsky_SetGameplayMode(&camera, outside[i]);
            check(false, "a mode outside the table stops the game");
        }
        check(camera.mode == 0, "a mode outside the table is not stored");
    }
}

static void test_exhausted_cache(void) {
    static struct ScreenMessageOwner owner;
    static MessageBuffer buffer;

    if (setjmp(s_fatal) == 0) {
        Gsky_AllocateScreenMessageStorage(&owner, 16);
        check(false, "screen message storage with an exhausted cache stops the game");
    }
    if (setjmp(s_fatal) == 0) {
        Gsky_AllocateMessageBuffer(&buffer, 1);
        check(false, "a message buffer with an exhausted cache stops the game");
    }
}

int main(void) {
    test_projection();
    test_visibility_and_distance();
    test_projection_load();
    test_fade_shake_and_state();
    test_floor_and_view_inputs();
    test_message_lists();
    test_onscreen_text();
    test_gameplay_mode();
    test_exhausted_cache();
    Test_Check(s_failures == 0, "every edge check passes");
    puts("game_gsky_and_projection_fixes: ok");
    return 0;
}
