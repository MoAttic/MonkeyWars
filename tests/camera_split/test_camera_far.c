/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_GAMESLOT.H"

extern void Camera_UpdateFrustumBounds(GameplayCamera *);
extern int Visdata_TestBoxAgainstFrustum(void *, float *);
extern void guPerspectiveF(float [4][4], u16 *, float, float, float, float, float);
extern void n64c_gu_set_cull_widening(float);
extern void n64c_gu_set_cull_heightening(float);

Shared_Game g_gameSettings;
const float g_cameraFrustumAngleConstants[] = {0.008726647f, 0.5f};
const float g_cameraFrustumHeightScale = 1.5f;
float g_vectorNormalizeUnitScale = 1.0f;
extern float n64c_sinf(float);
extern float n64c_cosf(float);
float Gu_Sinf(float x) { return n64c_sinf(x); }
float Math_Cosf(float x) { return n64c_cosf(x); }
float Gu_Sqrtf(float x) { return sqrtf(x); }

/* A distant patch seen near the left edge when the view rolls on death. */
static int patch(int width, int height, float roll, float depth, float clip[4]) {
    GameplayCamera camera = {0};
    float projection[4][4];
    float k = (float)width / height * .75f;
    float sx = fmaxf(1, k), sy = fmaxf(1, 1 / k);
    n64c_gu_set_cull_widening(sx);
    n64c_gu_set_cull_heightening(sy);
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
    guPerspectiveF(projection, NULL, camera.fovY, camera.aspect, 16, camera.farPlane, 1);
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

#ifdef CAMERA_EGL
int render_patch(int es, int width, int height, int visible, const float clip[4]);
#endif

int main(int argc, char **argv) {
    /* One tenth of the phone capture, other landscape ratios and portrait. */
    const int sizes[][2] = {{240,108}, {234,108}, {192,108}, {144,108}, {108,240}};
    int failures = 0;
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
            fprintf(stderr, "%dx%d far patch visibility mismatch\n", w, h);
            ++failures;
        }
    }
    return failures != 0;
}
