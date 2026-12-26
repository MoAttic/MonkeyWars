/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "TYPES.H"
#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_GAMESLOT.H"

extern void Camera_UpdateFrustumBounds(GameplayCamera *);
extern int Visdata_TestBoxAgainstFrustum(void *, float *);

Shared_Game g_gameSettings;
const float g_cameraFrustumAngleConstants[] = {0.008726647f, 0.5f};
const float g_cameraFrustumHeightScale = 1.5f;
float g_vectorNormalizeUnitScale = 1.0f;

/* A distant patch seen near the left edge when the view rolls on death. */
static int patch(int width, int height, float roll, float depth, float clip[4]) {
    GameplayCamera camera = {0};
    float projection[4][4];
    float k = (float)width / (float)height * .75f;
    float sx = fmaxf(1, k), sy = fmaxf(1, 1 / k);
    Camera_SetCullWidening(sx);
    Camera_SetCullHeightening(sy);
    camera.dirty = 1;
    camera.farPlane = 7168;
    camera.aspect = 4.f / 3;
    /* Exercise an environment narrower than the gameplay lens. */
    camera.verticalFieldOfView = 60;
    camera.fovY = 74.4f;
    camera.viewOrient[0] = camera.viewOrient[5] = cosf(roll);
    camera.viewOrient[1] = sinf(roll);
    camera.viewOrient[4] = -sinf(roll);
    camera.viewOrient[10] = camera.viewOrient[15] = 1;
    Camera_Perspective(&projection[0][0], NULL, camera.fovY, camera.aspect, 16, camera.farPlane, 1);
    Camera_UpdateFrustumBounds(&camera);
    float x = -.92f * depth * sx / projection[0][0];
    float y = .92f * depth * sy / projection[1][1];
    float wx = x * cosf(roll) - y * sinf(roll);
    float wy = x * sinf(roll) + y * cosf(roll);
    float box[] = {wx - 1, wy - 1, -depth - 1, wx + 1, wy + 1, -depth + 1};
    clip[0] = x * projection[0][0] / sx;
    clip[1] = y * projection[1][1] / sy;
    clip[2] = -depth * projection[2][2] + projection[3][2];
    clip[3] = -depth * projection[2][3];
    return Visdata_TestBoxAgainstFrustum(camera.clipPlanes, box);
}

/* The projection of one pane of a 2 player horizontal split, built the way Camera_UpdateViewProjectionAndEffects builds it
 * from the grid's shape, on a target of any size. Both panes span the whole target width, so the frustum must hold every
 * point the projection shows, out to the pane's right and left edges, at any depth. Returns the count of misses. */
static int pane_misses(unsigned target_w, unsigned target_h, int widened) {
    const float ref_w = 320.0f, ref_h = 240.0f, base_aspect = 4.0f / 3.0f;
    const float pane_aspect = base_aspect * 2.0f; /* two rows, one column */
    const float horizontal_slope = tanf(75.0f * .017453294f) * 1.2792794f;
    const float vertical_slope = horizontal_slope / pane_aspect;
    int misses = 0;
    g_gameSettings.local = 1;
    /* The pane's pixel shape holds the whole width and half the height of the target, which is wider than the projection. */
    const float pane_px = ((float)target_w / ((float)target_h * 0.5f)) / pane_aspect;
    /* The camera sets the cull for the pane's pixels, here target_w by half of target_h, against its projection's shape. */
    if (widened) {
        Camera_SetCullPane((float)target_w, (float)target_h * 0.5f, pane_aspect);
    } else {
        Camera_SetCullPane(0.0f, 0.0f, 0.0f);
    }
    for (int side = -1; side <= 1; side += 2) {
        GameplayCamera camera = {0};
        float projection[4][4];
        camera.dirty = 1;
        camera.farPlane = 7168;
        camera.aspect = horizontal_slope / vertical_slope;
        camera.fovY = atanf(vertical_slope) * 57.295776f;
        camera.farHalfWidth = camera.farPlane * horizontal_slope;
        camera.farHalfHeight = camera.farPlane * vertical_slope;
        camera.viewWidth = ref_w;
        camera.viewHeight = ref_h * 0.5f;
        camera.viewOrient[0] = camera.viewOrient[5] = camera.viewOrient[10] = camera.viewOrient[15] = 1;
        Camera_Perspective(&projection[0][0], NULL, camera.fovY, camera.aspect, 16, camera.farPlane, 1);
        Camera_UpdateFrustumBounds(&camera);
        /* Nine depths from 64, each 1.7 times the last, reach most of the way to the far plane. */
        float depth = 64.0f;
        for (int step = 0; step < 9; ++step, depth *= 1.7f) {
            /* A point just inside the pane's edge, widened by the surface shape the renderer corrects for. */
            const float x = (float)side * .98f * depth * pane_px / projection[0][0];
            const float y = 0.0f;
            float box[] = {x - 1, y - 1, -depth - 1, x + 1, y + 1, -depth + 1};
            if (!Visdata_TestBoxAgainstFrustum(camera.clipPlanes, box)) {
                ++misses;
            }
        }
    }
    return misses;
}

#ifdef CAMERA_EGL
int render_patch(int es, int width, int height, int visible, const float clip[4]);
#endif

/* Which camera looks through the lens of the menus. The fighter of a paused bay stands at x 40, 100 before the shared camera:
 * under the lens of a player it lands far from its bay, which cuts it off. */
static int menu_lens_misses(void) {
    static const struct {
        bool frontend, menu_mode, paused, shared, menu_lens;
    } cases[] = {
        {false, false, false, true, false}, {false, true, false, false, false}, {true, true, false, true, true},
        {true, true, false, false, true},   {true, false, false, true, false},  {true, false, true, true, true},
        {true, false, true, false, false},
    };
    int misses = 0;
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        misses += Camera_TakesMenuLens(cases[i].frontend, cases[i].menu_mode, cases[i].paused, cases[i].shared) != cases[i].menu_lens;
    }
    const float menu = 40.0f / (100.0f * tanf(CAMERA_MENU_FOVY * .017453294f)), player = 40.0f / (100.0f * tanf(75.0f * .017453294f));
    return misses + (menu < 3.0f * player);
}

/* A model of a menu page lands on the same spot whatever lens the camera has, and nothing moves under the lens of the menus.
 * The fields of view are turned into angles as Camera_UpdateViewProjectionAndEffects turns them. */
static int menu_gain_misses(void) {
    static const float shapes[] = {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f, 0.6f};
    int misses = Camera_MenuLensGain(0.0f, 4.0f / 3.0f) != 1.0f || Camera_MenuLensGain(45.0f, 0.0f) != 1.0f;
    for (unsigned i = 0; i < sizeof shapes / sizeof *shapes; ++i) {
        float menu[16], player[16];
        const float narrow = atanf(tanf(CAMERA_MENU_FOVY * .017453294f) * CAMERA_FOVY_SHAPE / shapes[i]) * 57.295776f;
        const float wide = atanf(tanf(75.0f * .017453294f) * CAMERA_FOVY_SHAPE / shapes[i]) * 57.295776f;
        Camera_Perspective(menu, NULL, narrow, shapes[i], 16, 7168, 1);
        Camera_Perspective(player, NULL, wide, shapes[i], 16, 7168, 1);
        const float gain = Camera_MenuLensGain(wide, shapes[i]);
        misses += fabsf(Camera_MenuLensGain(narrow, shapes[i]) - 1.0f) > .001f;
        misses += !(gain > 1.2f);
        misses += fabsf(player[0] * gain - menu[0]) > .001f * menu[0] || fabsf(player[5] * gain - menu[5]) > .001f * menu[5];
    }
    return misses;
}

int main(int argc, char **argv) {
    /* One tenth of the phone capture, other landscape ratios and portrait. */
    int failures = menu_lens_misses() + menu_gain_misses(); /* the lens of the menus on the wrong camera or model */
    const int sizes[][2] = {{240,108}, {234,108}, {192,108}, {144,108}, {108,240}, {1337,777}, {419,1999}};
    /* 1920x1080 and other shapes: two stacked panes must keep every pixel of their width inside the frustum. */
    static const unsigned targets[][2] = {{1920, 1080}, {2560, 1080}, {1280, 720}, {1600, 1200},
                                          {20000, 10984}, {1337, 777}, {419, 1999}};
    for (unsigned i = 0; i < sizeof targets / sizeof *targets; ++i) {
        const int misses = pane_misses(targets[i][0], targets[i][1], 1);
        if (misses != 0) {
            (void)fprintf(stderr, "%ux%u 2P horizontal split pane edge culled at %d depths\n", targets[i][0], targets[i][1],
                    misses);
            ++failures;
        }
    }
    /* A neutral cull cannot hold the 2560x1080 pane, so the pane shape is what holds it. */
    if (pane_misses(2560, 1080, 0) == 0) {
        (void)fprintf(stderr, "a neutral cull holds a 2560x1080 pane, so the test does not exercise the widening\n");
        ++failures;
    }
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        int w = sizes[i][0], h = sizes[i][1];
        float clip[4];
        float roll = 75 * .017453293f;
        int visible = patch(w, h, roll, 7100, clip);
#ifdef CAMERA_EGL
        if (argc > 1) {
            if (!render_patch(!strcmp(argv[1], "es"), w, h, visible, clip)) ++failures;
            continue;
        }
#endif
        if (!visible || clip[2] >= clip[3] || patch(w, h, roll, 7200, clip) ||
            !patch(w, h, -roll, 7100, clip) || !patch(w, h, 0, 7100, clip)) {
            (void)fprintf(stderr, "%dx%d far patch visibility mismatch\n", w, h);
            ++failures;
        }
    }
    return failures != 0;
}
