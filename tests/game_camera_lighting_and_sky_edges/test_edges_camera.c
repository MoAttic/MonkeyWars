/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the camera: the lens math, the float conversion, the split screen layout at
 * extreme sizes and tick rates, the distance scaled shake an explosion gives, the eased viewport
 * and the frustum bounds. */
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "CAMERA/CAMERA.H"
#include "CAMERA/CAMERA_LENS.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "CINEMA/CINEMA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "motech/engine.h"
#include "qcommon/com_seat.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);
extern void Camera_AccumulateDistanceScaledShake(CShake *shake, CVector3 position, CVector3 *out);
extern void Camera_EaseViewportRectangle(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 d);
extern void Camera_UpdateFrustumBounds(GameplayCamera *camera);
extern float g_frameElapsedTime;
extern s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
extern float g_cameraViewportTopInset, g_cameraViewportRightInset, g_cameraViewportBottomInset;

static const int k_rates[] = {1, 37, 984};
static const struct {
    float w, h;
} k_sizes[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
static const float k_hostile[] = {NAN,   INFINITY, -INFINITY,    0.0f,
                                  -0.0f, -1.0f,    FLT_TRUE_MIN, -FLT_TRUE_MIN};

#define COUNT(a) (sizeof(a) / sizeof *(a))

/* The layout and easing reach these. None of them is under test. */
u32 Weapon_UpdateShakeAxis(CShakeAxis *axis) {
    (void)axis;
    return 1;
}
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) {
    (void)camera;
}
s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
s32 Cinema_GetPlaybackPauseState(void) {
    return 0;
}
s32 Control_IsSnapshotActive(void) {
    return 0;
}

static bool close_to(float a, float b) {
    return fabsf(a - b) <= 1e-4f * fmaxf(1.0f, fabsf(b));
}

/* The half extents of a 10 by 10 cull box after the window factors, with no frustum part. */
static void cull_factors(float *x, float *y) {
    *x = 10.0f;
    *y = 10.0f;
    Camera_CullExtents(1000.0f, 0.0f, 1.0f, x, y);
}

static void test_cull_pane(void) {
    const float projection = 4.0f / 3.0f;
    float x, y;
    for (size_t i = 0; i < COUNT(k_sizes); i++) {
        const float ratio = (k_sizes[i].w / k_sizes[i].h) / projection;
        Camera_SetCullPane(k_sizes[i].w, k_sizes[i].h, projection);
        cull_factors(&x, &y);
        Test_Check(close_to(x, 10.0f * fmaxf(1.0f, ratio)), "a wide pane widens the cull box");
        Test_Check(close_to(y, 10.0f * fmaxf(1.0f, 1.0f / ratio)),
                   "a tall pane heightens the cull box");
    }
    for (size_t i = 0; i < COUNT(k_hostile); i++) {
        const float bad = k_hostile[i];
        if (bad > 0.0f)
            continue;
        Camera_SetCullPane(bad, 777.0f, projection);
        cull_factors(&x, &y);
        Test_Check(x == 10.0f && y == 10.0f, "a pane without a positive width is neutral");
        Camera_SetCullPane(1337.0f, bad, projection);
        cull_factors(&x, &y);
        Test_Check(x == 10.0f && y == 10.0f, "a pane without a positive height is neutral");
        Camera_SetCullPane(1337.0f, 777.0f, bad);
        cull_factors(&x, &y);
        Test_Check(x == 10.0f && y == 10.0f,
                   "a pane without a positive projection aspect is neutral");
    }
    Camera_SetCullPane(INFINITY, INFINITY, projection);
    cull_factors(&x, &y);
    Test_Check(x == 10.0f && y == 10.0f, "an infinite by infinite pane is neutral");
    Camera_SetCullWidening(NAN);
    Camera_SetCullHeightening(-INFINITY);
    cull_factors(&x, &y);
    Test_Check(x == 10.0f && y == 10.0f,
               "factors that are no number or below one are raised to one");
    Camera_SetCullPane(0.0f, 0.0f, 0.0f);
}

static void test_cull_extents(void) {
    const float outside[] = {0.0f, -0.0f, -90.0f, 180.0f, 1e9f, NAN, INFINITY, -INFINITY};
    float x, y;
    for (size_t i = 0; i < COUNT(outside); i++) {
        x = 3.0f;
        y = 4.0f;
        Test_Check(Camera_CullExtents(1000.0f, outside[i], 2.0f, &x, &y) == 0 && x == 3.0f &&
                       y == 4.0f,
                   "a field of view outside zero to 180 adds no extent");
    }
    x = 3.0f;
    y = 4.0f;
    Test_Check(Camera_CullExtents(0.0f, 90.0f, 2.0f, &x, &y) == 0 && x == 3.0f && y == 4.0f,
               "a zero far plane adds none");
    x = 0.0f;
    y = 0.0f;
    Test_Check(Camera_CullExtents(100.0f, 90.0f, 2.0f, &x, &y) != 0 && close_to(y, 100.0f) &&
                   close_to(x, 200.0f),
               "a right angle view covers the far plane");
}

static void test_fov(void) {
    float fovy = -1.0f;
    const int seats[] = {-1, COM_SEAT_MAX, 1000, -2147483647 - 1, 2147483647};
    for (size_t i = 0; i < COUNT(seats); i++) {
        Test_Check(Camera_SetPlayerFov(seats[i], 90) == COM_SEAT_ERR_RANGE,
                   "a seat that does not exist is refused");
        Test_Check(Camera_GameplayFovy(seats[i], 0.5f, 30.0f, &fovy) == 0 && fovy == -1.0f,
                   "a seat that does not exist has no field of view");
    }
    Test_Check(Camera_SetPlayerFov(0, -1) == COM_SEAT_ERR_INVALID, "a negative angle is refused");
    Test_Check(Camera_SetPlayerFov(0, 180) == COM_SEAT_ERR_INVALID, "a flat angle is refused");
    Test_Check(Camera_SetPlayerFov(0, 179) == COM_SEAT_OK, "179 degrees is the widest");
    const float blends[] = {NAN, INFINITY, -INFINITY, -1e30f, 1e30f, 0.0f, 1.0f};
    for (size_t i = 0; i < COUNT(blends); i++) {
        Test_Check(Camera_GameplayFovy(0, blends[i], 30.0f, &fovy) == 1 && fovy >= 1.0f &&
                       fovy <= 179.0f,
                   "a hostile zoom blend stays between one and 179 degrees");
    }
    Camera_SetFov(0);
    Test_Check(Camera_GameplayFovy(0, 1.0f, 30.0f, &fovy) == 0,
               "zero hands the field of view back to the scene");

    const float neutral = 1.7320508f;
    float vertical = neutral, horizontal = 2.0f;
    Test_Check(close_to(Camera_ApplyFov(60.0f, neutral, &vertical, &horizontal), 60.0f) &&
                   close_to(horizontal, 2.0f),
               "the neutral angle renders unchanged");
    const float flat[] = {0.0f, -1.0f, -FLT_MAX};
    for (size_t i = 0; i < COUNT(flat); i++) {
        vertical = 1.0f;
        horizontal = 2.0f;
        Test_Check(Camera_ApplyFov(75.0f, flat[i], &vertical, &horizontal) == 75.0f &&
                       vertical == 1.0f && horizontal == 2.0f,
                   "a scene without a neutral slope keeps its cull slopes");
    }
}

static bool affine_row(const float *m) {
    return m[3] == 0.0f && m[7] == 0.0f && m[11] == 0.0f && m[15] == 1.0f;
}

static bool orthonormal(const float *m) {
    for (int a = 0; a < 3; a++) {
        for (int b = 0; b < 3; b++) {
            const float dot = m[a] * m[b] + m[a + 4] * m[b + 4] + m[a + 8] * m[b + 8];
            if (!(fabsf(dot - (a == b ? 1.0f : 0.0f)) < 1e-3f))
                return false;
        }
    }
    return true;
}

static void test_look_at(void) {
    float m[16];
    const float distances[] = {1e-15f, 1.0f, 1e15f};
    for (size_t i = 0; i < COUNT(distances); i++) {
        Camera_LookAt(m, 0, 0, 0, distances[i], 0, -distances[i], 0, 1, 0);
        Test_Check(orthonormal(m) && affine_row(m),
                   "a target at any sane distance gives a rotation");
    }
    Camera_LookAt(m, 0, 0, 0, 0, 0, -1, 0, FLT_MAX / 4.0e19f, 0);
    Test_Check(affine_row(m), "a long up vector keeps the last row");
    /* Degenerate inputs have no basis. The last row stays affine and the call returns. */
    const float degenerate[][9] = {
        {5, 5, 5, 5, 5, 5, 0, 1, 0},            /* target on the eye */
        {0, 0, 0, 0, 10, 0, 0, 1, 0},           /* up parallel to the look */
        {0, 0, 0, 0, -10, 0, 0, 1, 0},          /* up against the look */
        {0, 0, 0, 0, 0, -1, 0, 0, 0},           /* no up */
        {0, 0, 0, FLT_TRUE_MIN, 0, 0, 0, 1, 0}, /* a subnormal look whose square is zero */
        {NAN, 0, 0, 0, 0, -1, 0, 1, 0},
        {0, 0, 0, INFINITY, 0, 0, 0, 1, 0},
    };
    for (size_t i = 0; i < COUNT(degenerate); i++) {
        const float *d = degenerate[i];
        Camera_LookAt(m, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8]);
        Test_Check(affine_row(m), "a degenerate look keeps the last row");
        Test_Check(!orthonormal(m), "a degenerate look is no rotation");
    }
}

static void test_perspective(void) {
    float m[16];
    uint16_t norm;
    for (size_t i = 0; i < COUNT(k_sizes); i++) {
        const float aspect = k_sizes[i].w / k_sizes[i].h;
        Camera_Perspective(m, &norm, 90.0f, aspect, 10.0f, 20000.0f, 1.0f);
        Test_Check(close_to(m[5], 1.0f) && close_to(m[0], 1.0f / aspect) && m[11] == -1.0f &&
                       norm == 6,
                   "the projection follows the aspect");
    }
    Camera_Perspective(m, &norm, 90.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    Test_Check(norm == 0xFFFFu, "planes that sum to two or less take the largest normalisation");
    Camera_Perspective(m, &norm, 90.0f, 1.0f, 1.0f, 1e30f, 1.0f);
    Test_Check(norm == 1, "a huge far plane takes the smallest normalisation");
    Camera_Perspective(m, &norm, 90.0f, 1.0f, 1.0f, INFINITY, 1.0f);
    Test_Check(norm == 1, "an infinite far plane takes the smallest normalisation");
    Camera_Perspective(m, NULL, 90.0f, 1.0f, 1.0f, 100.0f, 0.0f);
    for (int i = 0; i < 16; i++)
        Test_Check(m[i] == 0.0f, "a zero scale clears the projection");
}

static void test_float_to_u32(void) {
    const struct {
        float in;
        uint32_t out;
    } cases[] = {
        {NAN, 0x7FFFFFFFu},
        {-NAN, 0x7FFFFFFFu},
        {INFINITY, 0xFFFFFFFFu},
        {-INFINITY, 0x80000000u},
        {0.0f, 0},
        {-0.0f, 0},
        {FLT_TRUE_MIN, 0},
        {-FLT_TRUE_MIN, 0},
        {0.99999994f, 0},
        {-0.99999994f, 0},
        {1.0f, 1},
        {-1.5f, 0xFFFFFFFFu},
        {4294967040.0f, 4294967040u},
        {4294967296.0f, 0xFFFFFFFFu},
        {FLT_MAX, 0xFFFFFFFFu},
        {-2147483648.0f, 0x80000000u},
        {-3e9f, 0x80000000u},
        {-FLT_MAX, 0x80000000u},
    };
    for (size_t i = 0; i < COUNT(cases); i++)
        Test_Check(Game_F32ToU32(cases[i].in) == cases[i].out,
                   "the conversion saturates like the original");
}

static struct {
    struct ScreenMessageOwner state;
    GameplayCamera cams[4];
} arena;

static void test_layout_at_extreme_sizes(void) {
    g_cameraViewportLeftInset = g_cameraViewportTopInset = 0.0f;
    g_cameraViewportRightInset = g_cameraViewportBottomInset = 0.0f;
    for (size_t s = 0; s < COUNT(k_sizes); s++) {
        g_hudReferenceViewportWidth = (s32)k_sizes[s].w;
        g_hudReferenceViewportHeight = (s32)k_sizes[s].h;
        /* Zero views first: nothing is solved and the shared rendering view takes the whole
         * surface. */
        for (int count = 0; count <= 4; count++) {
            memset(&arena, 0, sizeof arena);
            arena.state.active.count = count;
            arena.state.active.head = count ? &arena.cams[0] : NULL;
            for (int i = 0; i + 1 < count; i++)
                arena.cams[i].next = &arena.cams[i + 1];
            Camera_UpdateViewportLayoutAndBounds(&arena.state);
            Test_Check(arena.state.rendering.viewWidth == k_sizes[s].w &&
                           arena.state.rendering.viewHeight == k_sizes[s].h,
                       "the rendering view covers the surface");
            for (int i = 0; i < count; i++) {
                const GameplayCamera *a = &arena.cams[i];
                Test_Check(a->viewWidth > 0.0f && a->viewHeight > 0.0f && a->viewLeft >= 0.0f &&
                               a->viewTop >= 0.0f &&
                               a->viewLeft + a->viewWidth <= k_sizes[s].w * 1.00001f &&
                               a->viewTop + a->viewHeight <= k_sizes[s].h * 1.00001f,
                           "every view lies inside the surface");
                for (int j = 0; j < i; j++) {
                    const GameplayCamera *b = &arena.cams[j];
                    Test_Check(a->viewLeft + a->viewWidth <= b->viewLeft + 0.001f ||
                                   b->viewLeft + b->viewWidth <= a->viewLeft + 0.001f ||
                                   a->viewTop + a->viewHeight <= b->viewTop + 0.001f ||
                                   b->viewTop + b->viewHeight <= a->viewTop + 0.001f,
                               "two views do not overlap");
                }
            }
        }
    }
}

static void test_eased_viewport(void) {
    static GameplayCamera camera;
    for (size_t r = 0; r < COUNT(k_rates); r++) {
        g_frameElapsedTime = 1.0f / (float)k_rates[r];
        for (size_t s = 0; s < COUNT(k_sizes); s++) {
            camera.viewWidth = camera.viewHeight = 1.0f;
            camera.viewLeft = camera.viewTop = 0.0f;
            const int steps = (int)(fmaxf(k_sizes[s].w, k_sizes[s].h) / 16.0f) + 1;
            for (int i = 0; i < steps; i++)
                Camera_EaseViewportRectangle(&camera, k_sizes[s].w, k_sizes[s].h, 0.0f, 0.0f);
            Test_Check(camera.viewWidth == k_sizes[s].w && camera.viewHeight == k_sizes[s].h,
                       "the viewport reaches its target without passing it at every tick rate");
        }
    }
    camera.viewWidth = 320.0f;
    Camera_EaseViewportRectangle(&camera, NAN, camera.viewHeight, 0.0f, 0.0f);
    Test_Check(camera.viewWidth == 320.0f, "a target that is no number moves nothing");
}

static CShake shake_at(float radius) {
    CShake shake;
    memset(&shake, 0, sizeof shake);
    shake.m_Radius = radius;
    shake.x = (AxisWave){.mode = 1, .m_Amp = 2.0f, .m_Angle = 90.0f};
    shake.y = (AxisWave){.mode = 2, .m_Amp = 2.0f, .m_Angle = 90.0f};
    shake.z = (AxisWave){.mode = 1, .m_Amp = 0.0f, .m_Angle = 90.0f};
    return shake;
}

static void test_distance_scaled_shake(void) {
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    const float none[] = {0.0f, -0.0f, -5.0f, NAN, -INFINITY};
    for (size_t i = 0; i < COUNT(none); i++) {
        CShake shake = shake_at(none[i]);
        CVector3 out = {1.0f, 2.0f, 3.0f};
        Camera_AccumulateDistanceScaledShake(&shake, origin, &out);
        Test_Check(out.x == 1.0f && out.y == 2.0f && out.z == 3.0f,
                   "a blast without a radius shakes nothing");
    }
    const float full[] = {FLT_TRUE_MIN, 1.0f, FLT_MAX, INFINITY};
    for (size_t i = 0; i < COUNT(full); i++) {
        CShake shake = shake_at(full[i]);
        CVector3 out = {0};
        Camera_AccumulateDistanceScaledShake(&shake, origin, &out);
        Test_Check(close_to(out.x, 2.0f) && out.y == 0.0f && out.z == 0.0f,
                   "a camera on the blast takes the whole shake");
    }
    const CVector3 away[] = {
        {NAN, 0, 0}, {INFINITY, 0, 0}, {0, -INFINITY, 0}, {10.0f, 0, 0}, {1e30f, 1e30f, 0}};
    for (size_t i = 0; i < COUNT(away); i++) {
        CShake shake = shake_at(10.0f);
        CVector3 out = {0};
        Camera_AccumulateDistanceScaledShake(&shake, away[i], &out);
        Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f,
                   "a camera at or past the radius is still");
    }
}

static void test_frustum_bounds(void) {
    static GameplayCamera camera;
    memset(&camera, 0, sizeof camera);
    camera.volumeBounds[0].x = 7.0f;
    Camera_UpdateFrustumBounds(&camera);
    Test_Check(camera.volumeBounds[0].x == 7.0f, "a clean camera keeps its bounds");
    camera.dirty = 1;
    camera.viewOrient[0] = camera.viewOrient[5] = camera.viewOrient[10] = camera.viewOrient[15] =
        1.0f;
    camera.aspect = 4.0f / 3.0f;
    camera.verticalFieldOfView = 60.0f;
    Camera_UpdateFrustumBounds(&camera);
    for (int i = 0; i < 5; i++)
        Test_Check(camera.corners[i].x == 0.0f && camera.corners[i].y == 0.0f &&
                       camera.corners[i].z == 0.0f,
                   "a zero far plane puts every corner on the eye");
    Test_Check(camera.volumeBounds[0].x == 0.0f && camera.volumeBounds[1].x == 0.0f &&
                   camera.volumeBounds[0].y == 0.0f && camera.volumeBounds[1].z == 0.0f,
               "a zero far plane has an empty volume");
}

static void test_missing_views(void) {
    static const int camera;
    Test_Check(!Camera_ViewState(-1) && !Camera_ViewState(COM_SEAT_MAX) &&
                   !Camera_ViewState(2147483647),
               "a player outside the seats has no view");
    Test_Check(!Camera_HudProjection(&camera, -1) && !Camera_HudProjection(&camera, 3) &&
                   !Camera_HudProjection(&camera, 0),
               "a camera that was never built has no HUD projection");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "the engine is created");
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the cvars register");
    Sys_EngineBind(engine);
    test_cull_pane();
    test_cull_extents();
    test_fov();
    test_look_at();
    test_perspective();
    test_float_to_u32();
    test_layout_at_extreme_sizes();
    test_eased_viewport();
    test_distance_scaled_shake();
    test_frustum_bounds();
    test_missing_views();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("edges_camera: 11 cases ok");
    return 0;
}
