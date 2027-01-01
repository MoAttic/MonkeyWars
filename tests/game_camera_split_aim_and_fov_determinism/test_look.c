/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Look and aim: the real view angle update, mouse invert, zoom and field of view, and the look-at
 * matrix. */
#include "camera_view.h"

#include "input/in_look.h"
#include "input/in_mouse.h"

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern f32 Graphu64_GetAngleDistance(f32 target, f32 current);

static const ViewTuning k_tuning = {1.0f, 0.1f, 0.1f, 1.0f, -1.0f, 1.2f};
static const float k_pi = 3.14159265f;

typedef struct Look {
    float yaw, pitch;
} Look;

typedef struct Stick {
    int sensitivity;
    float yaw, pitch, zoom;
} Stick;

static Look look_tick(Stick input) {
    view_world(1, (ViewSurface){320, 240}, 1.0f);
    SharedPlayer *player = &view_players[0];
    LevelActor body = {0};
    ViewTuning tuning = k_tuning;
    view_records[0].profileMode = 0;
    view_records[0].pitchMode = 1;
    view_records[0].sensitivity = (u8)input.sensitivity;
    view_records[0].yawSensitivity = (u8)input.sensitivity;
    player->stick = input.yaw;
    player->pitchInput = input.pitch;
    player->smoothedZoom = input.zoom;
    Player_UpdateViewAngles(player, &body, &tuning, g_frameElapsedTime);
    return (Look){body.yaw, player->pitch};
}

static void test_stick_look(void) {
    const Look still = look_tick((Stick){128, 0.0f, 0.0f, 0.0f});
    EXPECT(still.yaw == 0.0f && still.pitch == 0.0f, "a resting stick moved the view to %g %g",
           still.yaw, still.pitch);

    float yaw_before = 0.0f, pitch_before = 0.0f;
    static const int steps[] = {0, 32, 64, 128, 192, 255};
    for (size_t i = 0; i < sizeof steps / sizeof *steps; i++) {
        const Look look = look_tick((Stick){steps[i], 0.5f, 1.0f, 0.0f});
        EXPECT(look.yaw > yaw_before, "yaw does not grow with sensitivity %d: %g", steps[i],
               look.yaw);
        EXPECT(-look.pitch > pitch_before, "pitch does not grow with sensitivity %d: %g", steps[i],
               look.pitch);
        yaw_before = look.yaw;
        pitch_before = -look.pitch;
    }
    /* Sensitivity 128 is the centre: the tuned rates apply unscaled. */
    const Look centre = look_tick((Stick){128, 0.5f, 1.0f, 0.0f});
    const float turn = 0.5f * 80.0f * 0.017453294f;
    EXPECT(close_to(centre.yaw, turn * 0.1f * 0.875f, 1e-5f), "centre yaw is %g", centre.yaw);

    const Look left = look_tick((Stick){128, -0.5f, 0.0f, 0.0f});
    EXPECT(left.yaw == -centre.yaw, "yaw is not symmetric: %g and %g", left.yaw, centre.yaw);

    const Look zoomed = look_tick((Stick){128, 0.5f, 1.0f, 0.7f});
    EXPECT(close_to(zoomed.yaw / centre.yaw, 1.0f - 0.7f * 0.99f, 1e-4f), "zoom damps yaw by %g",
           zoomed.yaw / centre.yaw);
    EXPECT(close_to(zoomed.pitch / centre.pitch, 1.0f - 0.7f * 0.99f, 1e-4f),
           "zoom damps pitch by %g", zoomed.pitch / centre.pitch);

    /* A stick far outside its range still eases no further than its target in one step. */
    for (int sign = -1; sign <= 1; sign += 2) {
        const float extreme = (float)sign * 1000.0f;
        const Look look = look_tick((Stick){255, extreme, 0.0f, 0.0f});
        EXPECT(isfinite(look.yaw) && fabsf(look.yaw) <= fabsf(extreme * 80.0f * 0.017453294f),
               "extreme yaw is %g", look.yaw);
    }
}

static void test_locked_and_cooldown(void) {
    for (int which = 0; which < 2; which++) {
        view_world(1, (ViewSurface){320, 240}, 1.0f);
        LevelActor body = {0};
        ViewTuning tuning = k_tuning;
        view_players[0].stick = 1.0f;
        view_players[0].pitchInput = 1.0f;
        view_players[0].locked = which == 0;
        view_players[0].jumpCooldown = which == 1 ? 1.0f : 0.0f;
        Player_UpdateViewAngles(&view_players[0], &body, &tuning, g_frameElapsedTime);
        EXPECT(body.yaw == 0.0f && view_players[0].pitch == 0.0f, "gate %d let the view move",
               which);
    }
}

/* One mouse movement through the real invert, angle and view update path of the PC layout. */
static Look mouse_tick(bool invert, double dx, double dy, float start_pitch) {
    view_world(1, (ViewSurface){320, 240}, 1.0f);
    const IN_MouseTune tune = {.vertical_ratio = 100};
    const NativeMouseLook units = IN_MouseUnits(&tune, 50, invert, dx, dy);
    IN_LookStage(0, IN_LookMouseAngles(units), (NativeMouseLook){0});
    SharedPlayer *player = &view_players[0];
    LevelActor body = {0};
    ViewTuning tuning = k_tuning;
    view_records[0].profileMode = 2;
    player->pitch = start_pitch;
    view_pass_look(0);
    Player_UpdateViewAngles(player, &body, &tuning, g_frameElapsedTime);
    return (Look){body.yaw, player->pitch};
}

static void test_mouse_invert_and_pitch_clamp(void) {
    const Look normal = mouse_tick(false, 40.0, 40.0, 0.0f);
    const Look inverted = mouse_tick(true, 40.0, 40.0, 0.0f);
    EXPECT(normal.yaw == inverted.yaw && normal.yaw != 0.0f, "invert changed yaw: %g and %g",
           normal.yaw, inverted.yaw);
    EXPECT(normal.pitch != 0.0f && inverted.pitch == -normal.pitch, "invert pitch: %g and %g",
           normal.pitch, inverted.pitch);

    /* The view range is the full stick's radian, scaled by the tuning on each side. */
    const float full = 80.0f * 0.71619713f * 0.017453294f;
    const Look down = mouse_tick(false, 0.0, 1.0e7, 0.0f);
    const Look up = mouse_tick(false, 0.0, -1.0e7, 0.0f);
    EXPECT(close_to(fminf(down.pitch, up.pitch), full * k_tuning.downScale, 1e-5f),
           "low clamp is %g", fminf(down.pitch, up.pitch));
    EXPECT(close_to(fmaxf(down.pitch, up.pitch), full * k_tuning.upScale, 1e-5f),
           "high clamp is %g", fmaxf(down.pitch, up.pitch));
    const Look held = mouse_tick(false, 0.0, 0.0, 9.0f);
    EXPECT(close_to(held.pitch, full * k_tuning.upScale, 1e-5f),
           "a pitch past the range stays at %g", held.pitch);
    EXPECT(close_to(view_players[0].pitchInput, -1.0f, 1e-5f), "the pitch input at the top is %g",
           view_players[0].pitchInput);

    /* A command holds the heading a turn ends at, so whole turns within one step drop out and nothing else does. */
    const IN_MouseTune tune = {.vertical_ratio = 100};
    const double full_turn = 6.283185307179586;
    const double asked = IN_LookMouseAngles(IN_MouseUnits(&tune, 50, false, 1.0e6, 0.0)).x;
    const Look spun = mouse_tick(false, 1.0e6, 0.0, 0.0f);
    EXPECT(fabs(asked) > full_turn && close_to(spun.yaw, (float)remainder(asked, full_turn), 1e-5f),
           "a long mouse turn of %g ends at %g", asked, spun.yaw);
}

static void test_yaw_wraps(void) {
    static const float angles[] = {0.0f, 0.5f, 3.0f, -3.0f};
    for (size_t i = 0; i < sizeof angles / sizeof *angles; i++) {
        for (int turns = -3; turns <= 3; turns++) {
            const float wrapped = angles[i] + (float)turns * 2.0f * k_pi;
            const float distance = Graphu64_GetAngleDistance(wrapped, angles[i]);
            EXPECT(close_to(distance, 0.0f, 1e-4f), "%g and %g differ by %g", wrapped, angles[i],
                   distance);
        }
    }
    const float across = Graphu64_GetAngleDistance(-3.1f, 3.1f);
    EXPECT(fabsf(across) < 0.1f, "the short way across the seam is %g", across);
}

static void test_zoom_field_of_view(void) {
    static const float blends[] = {0.0f, 0.25f, 0.7f, 1.0f};
    float previous = 180.0f;
    for (size_t i = 0; i < sizeof blends / sizeof *blends; i++) {
        view_world(1, (ViewSurface){320, 240}, 1.0f);
        GameplayCamera *camera = &view_cams[0];
        camera->zoomBlend = blends[i];
        camera->zoomFov = 30.0f;
        Camera_UpdateViewProjectionAndEffects(camera);
        const float lens = (75.0f + blends[i] * (30.0f - 75.0f)) * 0.017453294f;
        const float want = atanf(tanf(lens) * 1.2792794f / (4.0f / 3.0f)) * 57.295776f;
        EXPECT(close_to(camera->fovY, want, 0.05f), "blend %g has fov %g, want %g", blends[i],
               camera->fovY, want);
        EXPECT(camera->fovY < previous, "zoom %g did not narrow the lens: %g", blends[i],
               camera->fovY);
        previous = camera->fovY;
    }

    /* A zoom is as strong on a seat's own field of view as on the lens of the game, and that field is the seat's alone. */
    view_world(2, (ViewSurface){320, 240}, 1.0f);
    float fovy = -1.0f;
    EXPECT(Camera_SetPlayerFov(1, 100) == 0, "seat 1 refused a field of view");
    EXPECT(!Camera_GameplayFovy(0, 0.0f, 30.0f, &fovy), "seat 0 took seat 1's field of view");
    EXPECT(Camera_GameplayFovy(1, 0.0f, 30.0f, &fovy) && fovy == 100.0f, "the field of view at rest is %g", fovy);
    const float shape = 1.2792794f / (4.0f / 3.0f);
    const float game = tanf(atanf(tanf(75.0f * 0.017453294f) * shape) / 2.0f);
    const float half_way = tanf(atanf(tanf(52.5f * 0.017453294f) * shape) / 2.0f);
    const float want = atanf(tanf(50.0f * 0.017453294f) * half_way / game) * 2.0f * 57.295776f;
    EXPECT(Camera_GameplayFovy(1, 0.5f, 30.0f, &fovy) && close_to(fovy, want, 0.01f),
           "the zoomed field of view is %g, want %g", fovy, want);
    EXPECT(Camera_GameplayFovy(1, 1.0f, -50.0f, &fovy) && fovy == 1.0f, "the low clamp is %g",
           fovy);
    EXPECT(Camera_GameplayFovy(1, 1.0f, 500.0f, &fovy) && fovy == 179.0f, "the high clamp is %g",
           fovy);
    Camera_UpdateViewProjectionAndEffects(&view_cams[0]);
    Camera_UpdateViewProjectionAndEffects(&view_cams[1]);
    EXPECT(view_cams[1].fovY > view_cams[0].fovY, "seat 1 is not wider: %g and %g",
           view_cams[1].fovY, view_cams[0].fovY);
    Camera_SetFov(0);
}

static void test_look_at(void) {
    static const float targets[][3] = {
        {0, 0, 10}, {10, 0, 0}, {-3, 4, -5}, {1000, -999, 1}, {0.001f, 0, 0.001f}};
    for (size_t t = 0; t < sizeof targets / sizeof *targets; t++) {
        const float eye[3] = {5.0f, -2.0f, 7.0f};
        float m[16];
        Camera_LookAt(m, eye[0], eye[1], eye[2], eye[0] + targets[t][0], eye[1] + targets[t][1],
                      eye[2] + targets[t][2], 0.0f, 1.0f, 0.0f);
        EXPECT(all_finite(m, 16), "look-at %zu is not finite", t);
        for (int a = 0; a < 3; a++) {
            for (int b = 0; b < 3; b++) {
                const float dot = m[a] * m[b] + m[4 + a] * m[4 + b] + m[8 + a] * m[8 + b];
                EXPECT(close_to(dot, a == b ? 1.0f : 0.0f, 1e-4f), "look-at %zu rows %d %d dot %g",
                       t, a, b, dot);
            }
            const float at_eye = m[a] * eye[0] + m[4 + a] * eye[1] + m[8 + a] * eye[2] + m[12 + a];
            EXPECT(close_to(at_eye, 0.0f, 1e-3f), "look-at %zu leaves the eye at %g", t, at_eye);
        }
        const float depth = m[2] * (eye[0] + targets[t][0]) + m[6] * (eye[1] + targets[t][1]) +
                            m[10] * (eye[2] + targets[t][2]) + m[14];
        EXPECT(depth < 0.0f, "look-at %zu puts the target behind: %g", t, depth);
    }
}

int main(void) {
    view_boot();
    test_stick_look();
    test_locked_and_cooldown();
    test_mouse_invert_and_pitch_clamp();
    test_yaw_wraps();
    test_zoom_field_of_view();
    test_look_at();
    return view_finish("camera look");
}
