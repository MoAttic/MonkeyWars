/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera lens, shake, colour blend, screen messages and HUD layout on odd viewports and frame
 * rates, with NaN, infinite and coincident input. The real units run. */
#include "CAMERA/CAMERA_LENS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VIEWFLAGS.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/HUD_COUNTER.H"
#include "SYSTEM/LIST.H"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern s32 g_hudReferenceViewportWidth;
extern u32 g_gameLoopFrameCount;
extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern void Gsky_ProjectToScreen(void *view, void *point, f32 *screenX, f32 *screenY);
extern void *Gsky_FindNearestCamera(struct ScreenMessageOwner *owner, CVector3 *target);
extern f32 Gsky_GetMeanViewDistance(struct ScreenMessageOwner *owner, void *target);
extern void Camera_AccumulateDistanceScaledShake(CShake *shake, CVector3 position, CVector3 *out);
extern void Camera_BlendEnvironmentColors(GameplayCamera *self);

static const struct {
    int width, height;
} k_viewports[] = {{1, 1}, {1337, 777}, {419, 1999}};

static CVector3 s_projected;
static ColorBlendRecord s_blend;

/** Stands in for the projection of a point. */
void Graphu64_ProjectPoint(void *matrix, void *point, CVector3 *out) {
    (void)matrix;
    (void)point;
    *out = s_projected;
}

/** Stands in for the model record under the floor polygon. */
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *index) {
    (void)world;
    (void)index;
    return (const Shared_Surface *)&s_blend;
}

/** Stands in for the shared random draw with the top of its range. */
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    (void)low;
    return high;
}

static bool near_to(float value, float expected, float slack) {
    return fabsf(value - expected) <= slack;
}

static void check_cull_and_fov(void) {
    for (size_t i = 0; i < sizeof k_viewports / sizeof k_viewports[0]; i++) {
        const float width = (float)k_viewports[i].width;
        const float height = (float)k_viewports[i].height;
        const float ratio = width / height / (4.0f / 3.0f);
        float x = 100.0f;
        float y = 100.0f;
        Camera_SetCullPane(width, height, 4.0f / 3.0f);
        Camera_CullExtents(1000.0f, 0.0f, 1.0f, &x, &y);
        Test_Check(near_to(x, 100.0f * fmaxf(1.0f, ratio), 0.01f),
                   "a wide pane widens the cull box");
        Test_Check(near_to(y, 100.0f * fmaxf(1.0f, 1.0f / ratio), 0.01f),
                   "a tall pane heightens the cull box");
    }
    const float bad[][3] = {{NAN, 100, 1}, {100, NAN, 1}, {100, 100, NAN},
                            {0, 100, 1},   {100, -1, 1},  {100, 100, 0}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        float x = 7.0f;
        float y = 9.0f;
        Camera_SetCullPane(bad[i][0], bad[i][1], bad[i][2]);
        Test_Check(Camera_CullExtents(1000.0f, NAN, 1.0f, &x, &y) == 0 && x == 7.0f && y == 9.0f,
                   "a pane with no shape and a view with no angle leave the box");
    }
    Camera_SetCullWidening(NAN);
    Camera_SetCullHeightening(-INFINITY);
    float x = 1.0f;
    float y = 1.0f;
    Camera_CullExtents(100.0f, 180.0f, 1.0f, &x, &y);
    Test_Check(x == 1.0f && y == 1.0f, "a flat angle and hostile factors add nothing");

    float fovy = -1.0f;
    Camera_SetFov(0);
    Test_Check(!Camera_GameplayFovy(0, 1.0f, 30.0f, &fovy) && fovy == -1.0f,
               "no custom angle keeps the scene's");
    Test_Check(Camera_SetPlayerFov(-1, 90) != 0 && Camera_SetPlayerFov(COM_SEAT_MAX, 90) != 0 &&
                   Camera_SetPlayerFov(0, 180) != 0 && Camera_SetPlayerFov(0, -1) != 0,
               "a seat or angle out of range is refused");
    Camera_SetFov(179);
    Test_Check(!Camera_GameplayFovy(-1, 0.0f, 30.0f, &fovy) &&
                   !Camera_GameplayFovy(COM_SEAT_MAX, 0.0f, 30.0f, &fovy),
               "a seat outside the contract has no angle");
    Test_Check(Camera_GameplayFovy(COM_SEAT_MAX - 1, 0.0f, 30.0f, &fovy) && fovy == 179.0f,
               "the last seat has its angle");
    const float blends[] = {NAN, INFINITY, -INFINITY, 1000.0f, -1000.0f};
    for (size_t i = 0; i < sizeof blends / sizeof blends[0]; i++)
        Test_Check(Camera_GameplayFovy(3, blends[i], 30.0f, &fovy) && fovy >= 1.0f &&
                       fovy <= 179.0f,
                   "a hostile zoom blend stays inside one through 179");
    Camera_SetFov(0);

    float vertical = 0.5f;
    float horizontal = 0.7f;
    Test_Check(Camera_ApplyFov(75.0f, 0.0f, &vertical, &horizontal) == 75.0f && vertical == 0.5f &&
                   horizontal == 0.7f,
               "a scene with no neutral angle leaves the slopes");
}

static void check_matrices_and_conversion(void) {
    float matrix[16];
    uint16_t norm = 0;
    for (size_t i = 0; i < sizeof k_viewports / sizeof k_viewports[0]; i++) {
        const float aspect = (float)k_viewports[i].width / (float)k_viewports[i].height;
        Camera_Perspective(matrix, &norm, 90.0f, aspect, 10.0f, 1000.0f, 1.0f);
        Test_Check(near_to(matrix[0] * aspect, matrix[5], 0.001f) &&
                       near_to(matrix[5], 1.0f, 0.001f),
                   "the aspect only scales the horizontal term");
        Test_Check(norm == 129 && matrix[11] == -1.0f && matrix[15] == 0.0f,
                   "the norm follows the two planes");
    }
    Camera_Perspective(matrix, &norm, 90.0f, 1.0f, 1.0f, 1.0f + 0.5f, 1.0f);
    Test_Check(norm == 52428, "a shallow view still has its norm");
    Camera_Perspective(matrix, &norm, 90.0f, 1.0f, 0.5f, 1.5f, 1.0f);
    Test_Check(norm == 0xFFFFu, "planes summing to two saturate the norm");
    Camera_Perspective(matrix, &norm, 90.0f, 1.0f, 1.0f, 1.0e9f, 1.0f);
    Test_Check(norm == 1, "a huge view keeps a norm of one");
    Camera_Perspective(matrix, nullptr, 90.0f, 1.0f, 10.0f, 1000.0f, 0.0f);
    Test_Check(matrix[0] == 0.0f && matrix[14] == 0.0f,
               "no norm is asked for and a zero scale empties the matrix");

    Camera_LookAt(matrix, 0, 0, 10, 0, 0, 0, 0, 1, 0);
    Test_Check(matrix[0] == 1.0f && matrix[5] == 1.0f && matrix[10] == 1.0f && matrix[14] == -10.0f,
               "a camera down the z axis only moves back");

    const struct {
        float in;
        uint32_t out;
    } values[] = {
        {NAN, 0x7FFFFFFFu},
        {INFINITY, 0xFFFFFFFFu},
        {-INFINITY, 0x80000000u},
        {0.999f, 0u},
        {-0.999f, 0u},
        {-1.0f, 0xFFFFFFFFu},
        {4294967040.0f, 0xFFFFFF00u},
        {4294967296.0f, UINT32_MAX},
        {-2147483648.0f, 0x80000000u},
        {-4.0e9f, 0x80000000u},
    };
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++)
        Test_Check(Game_F32ToU32(values[i].in) == values[i].out,
                   "the conversion saturates like the cartridge");
}

static void check_hud_layout(void) {
    const HudAmmoMetrics metrics = {0, 8, 16, 4, 4};
    for (size_t i = 0; i < sizeof k_viewports / sizeof k_viewports[0]; i++) {
        const float width = (float)k_viewports[i].width;
        const float height = (float)k_viewports[i].height;
        const HudCounterView full = {0, 0, width, height, width, height, 1.0f};
        const HudCounterView quarter = {width / 2, height / 2, width / 2, height / 2,
                                        width,     height,     1.0f};
        Test_Check(Hud_CounterShare(&full) == 1.0f && Hud_CounterShare(&quarter) == 0.5f,
                   "a quarter has half a share");
        const HudAmmoPlace ammo = Hud_AmmoPlace(&quarter, &metrics, 0.0f, 0.0f);
        Test_Check(ammo.scale == height * 0.5f / 360.0f && ammo.iconX < quarter.left &&
                       ammo.iconY < height,
                   "the ammo counter hangs from the corner of its view");
        const HudScorePlace one = Hud_ClockPlace(&full, 1);
        const HudScorePlace four = Hud_ClockPlace(&quarter, 4);
        Test_Check(one.x == width * 0.5f && four.x == one.x && one.y < four.y && four.y < height,
                   "the clock stays on the middle column and inside the screen");
        const HudSpritePlace sprite = Hud_CentredSprite(&full, 640, 480, 0, 0, 0, 0, 1);
        Test_Check(sprite.x == width * 0.5f && sprite.y == height * 0.5f,
                   "an empty sprite sits on the centre");
        const HudSpritePlace corner = Hud_CornerSprite(&quarter, 0.0f);
        Test_Check(corner.x == width && corner.y == height, "no offset is the corner of the view");
        Test_Check(Hud_LineLimit(width, width, 1.0f) == width - 44.0f,
                   "a full screen keeps the cartridge margin");
    }
    Test_Check(Hud_LineLimit(1.0f, 0.0f, 1.0f) == 0.0f, "a panel of no width holds no line");
    Test_Check(Hud_KillNameLeft(100.0f, 0.0f, 12.0f, 3.0f) == 100.0f,
               "an indent of the gap ends at the counter");
}

static void check_projection_to_screen(void) {
    static GameplayCamera camera;
    float x = 0.0f;
    float y = 0.0f;
    const struct {
        int width, height;
        float right, bottom;
    } expected[] = {{1, 1, 1, 1}, {1337, 777, 1337, 777}, {419, 1999, 419, 1999}};
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        g_hudReferenceViewportWidth = expected[i].width;
        g_hudReferenceViewportHeight = expected[i].height;
        s_projected = (CVector3){1.0f, -1.0f, 0.0f};
        Gsky_ProjectToScreen(&camera, nullptr, &x, &y);
        Test_Check(x == expected[i].right && y == expected[i].bottom,
                   "the far corner is the whole size, odd or even");
        s_projected = (CVector3){-1.0f, 1.0f, 0.0f};
        Gsky_ProjectToScreen(&camera, nullptr, &x, &y);
        Test_Check(x == 0.0f && y == 0.0f, "the near corner is the origin");
    }
}

enum { LINES = 3 };

static struct ScreenMessageOwner s_owner;
static GameplayCamera s_pool;
static CCameraText s_lines[LINES];

static void reset_messages(void) {
    memset(s_lines, 0, sizeof s_lines);
    List_InitializeIntrusive(&s_owner.activeMessages, offsetof(CCameraText, prev),
                             offsetof(CCameraText, next));
    List_InitializeIntrusive(&s_pool.objects, offsetof(CCameraText, prev),
                             offsetof(CCameraText, next));
    for (int i = 0; i < LINES; i++)
        List_AppendIntrusive(&s_owner.activeMessages, &s_lines[i]);
}

static void check_messages(void) {
    for (size_t i = 0; i < sizeof k_viewports / sizeof k_viewports[0]; i++) {
        static u8 text[] = "one\ntwo\n";
        g_hudReferenceViewportWidth = k_viewports[i].width;
        g_hudReferenceViewportHeight = k_viewports[i].height;
        reset_messages();
        CCameraText *last = Gsky_PostScaledScreenMessage(&s_owner, &s_pool, text, 2.0f);
        Test_Check(last == &s_lines[1] && s_pool.objects.count == 2 &&
                       s_owner.activeMessages.count == 1,
                   "a trailing newline adds no line");
        Test_Check(s_lines[0].text == text && s_lines[1].text == text + 4,
                   "each line points into the text");
        const int middle = k_viewports[i].width / 2;
        Test_Check(last->x == (float)middle && last->y == (float)(k_viewports[i].height - 80) &&
                       last->m_DisplayTime == 30.0f && last->kind == 2,
                   "a line is placed from the middle and the bottom");
    }
    static u8 many[] = "a\nb\nc\nd\ne";
    static u8 empty[] = "";
    reset_messages();
    Test_Check(Gsky_PostScaledScreenMessage(&s_owner, &s_pool, many, 1.0f) == nullptr,
               "past the pool posts nothing");
    Test_Check(s_pool.objects.count == LINES && s_owner.activeMessages.count == 0,
               "a full pool holds its count");
    reset_messages();
    Test_Check(Gsky_PostScaledScreenMessage(&s_owner, &s_pool, empty, 1.0f) == nullptr &&
                   s_pool.objects.count == 0,
               "an empty text posts nothing");
    Test_Check(Gsky_PostScaledScreenMessage(&s_owner, nullptr, many, 1.0f) == nullptr,
               "no view takes no message");
}

static void check_nearest_views(void) {
    static struct ScreenMessageOwner owner;
    static GameplayCamera views[2];
    List_InitializeIntrusive(&owner.active, offsetof(GameplayCamera, prev),
                             offsetof(GameplayCamera, next));
    owner.state = 0;
    CVector3 target = {0, 0, 0};
    Test_Check(Gsky_GetMeanViewDistance(&owner, &target) == 0.0f, "no view has no mean distance");
    Test_Check(Gsky_FindNearestCamera(&owner, &target) == &owner.rendering,
               "no view falls back to the renderer's");
    for (int i = 0; i < 2; i++) {
        views[i].position = (CVector3){3, 4, 0};
        List_AppendIntrusive(&owner.active, &views[i]);
    }
    Test_Check(Gsky_GetMeanViewDistance(&owner, &target) == 5.0f,
               "the mean of equal distances is that distance");
    Test_Check(Gsky_FindNearestCamera(&owner, &target) == &views[0],
               "coincident views pick the first");
    target = (CVector3){NAN, NAN, NAN};
    Test_Check(Gsky_FindNearestCamera(&owner, &target) == &owner.rendering,
               "a target that is no point picks none");
}

static void check_shake(void) {
    static CShake shake;
    CShakeAxis *const axes[] = {&shake.x, &shake.y, &shake.z};
    const float radii[] = {0.0f, -1.0f, NAN};
    memset(&shake, 0, sizeof shake);
    for (int i = 0; i < 3; i++) {
        axes[i]->mode = 0;
        axes[i]->m_Amp = 4.0f;
    }
    for (size_t i = 0; i < sizeof radii / sizeof radii[0]; i++) {
        CVector3 out = {1, 2, 3};
        shake.m_Radius = radii[i];
        Camera_AccumulateDistanceScaledShake(&shake, shake.m_vPos, &out);
        Test_Check(out.x == 1 && out.y == 2 && out.z == 3,
                   "an emitter with no reach does not shake, even on top of it");
    }
    shake.m_Radius = 100.0f;
    CVector3 out = {1, 2, 3};
    Camera_AccumulateDistanceScaledShake(&shake, (CVector3){NAN, 0, 0}, &out);
    Test_Check(out.x == 1 && out.y == 2 && out.z == 3, "a camera that is nowhere is not shaken");
    for (int mode = 0; mode < 2; mode++) {
        for (int i = 0; i < 3; i++) {
            axes[i]->mode = mode;
            axes[i]->m_Angle = 90.0f;
        }
        out = (CVector3){0, 0, 0};
        Camera_AccumulateDistanceScaledShake(&shake, shake.m_vPos, &out);
        Test_Check(fabsf(out.x) <= 4.0f && fabsf(out.y) <= 4.0f && fabsf(out.z) <= 4.0f,
                   "a shake at the centre stays within its amplitude");
    }
    for (int i = 0; i < 3; i++)
        axes[i]->mode = -1;
    out = (CVector3){1, 2, 3};
    Camera_AccumulateDistanceScaledShake(&shake, shake.m_vPos, &out);
    Test_Check(out.x == 1 && out.y == 2 && out.z == 3, "an unknown wave adds nothing");
}

static void check_colour_blend_rates(void) {
    static GameplayCamera view;
    static u16 floorKey = 7;
    const int rates[] = {1, 37, 984};
    memset(&s_blend, 0, sizeof s_blend);
    s_blend.color[0] = 200;
    s_blend.n = 5000;
    s_blend.period = 1.0f;
    g_gameLoopFrameCount = 1;
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        memset(&view, 0, sizeof view);
        view.floorPoly = &floorKey;
        view.lastKey = floorKey;
        /* One period is fifteen units of elapsed time, spread over one second of frames. */
        g_frameElapsedTime = 15.0f / (float)rates[r];
        int previous = 0;
        for (int frame = 0; frame <= rates[r]; frame++) {
            Camera_BlendEnvironmentColors(&view);
            Test_Check(view.blendTime <= 1.0f && view.color[0] >= previous &&
                           view.color[0] <= 200 && view.fogNear <= 995,
                       "a blend rises and never passes its target");
            previous = view.color[0];
        }
        Test_Check(view.blendTime == 1.0f && view.color[0] == 200 && view.fogNear == 995,
                   "every frame rate lands on the target, with the fog clamped");
    }
    g_frameElapsedTime = INFINITY;
    view.blendTime = 0.0f;
    Camera_BlendEnvironmentColors(&view);
    Test_Check(view.blendTime == 1.0f, "an endless frame finishes the blend");
}

int main(void) {
    Com_RngReseed(7); /* the shakes draw numbers */
    check_cull_and_fov();
    check_matrices_and_conversion();
    check_hud_layout();
    check_projection_to_screen();
    check_messages();
    check_nearest_views();
    check_shake();
    check_colour_blend_rates();
    puts("camera_and_onscrn_edges: ok");
    return 0;
}
