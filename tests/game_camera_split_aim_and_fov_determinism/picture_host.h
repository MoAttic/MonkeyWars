/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A platform that keeps the camera of every pass of the last picture, and the real view update of a player that the
 * pictures follow. */
#ifndef TESTS_PICTURE_HOST_H
#define TESTS_PICTURE_HOST_H

#include "camera_view.h"

#include "in_life.h"
#include "in_players.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "renderer/r_plugin.h"

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);

enum { WIDTH = 1920, HEIGHT = 1080, SHOWN_PASSES = 2 };

/** The view range of a standing player, straight down to straight up. */
static const ViewTuning k_tuning = {0.25f, 0.9f, 0.6f, 0.3f, -1.57079649f, 1.57079649f};

static float shown_passes[SHOWN_PASSES][16]; /* the camera of each pass of the last picture */
static size_t shown_count;                   /* the passes the last picture had */

static bool platform_present(void) {
    return true;
}

static bool platform_size(uint32_t *width, uint32_t *height) {
    *width = WIDTH;
    *height = HEIGHT;
    return true;
}

static bool platform_set_size(uint32_t width, uint32_t height) {
    return width == WIDTH && height == HEIGHT;
}

static bool platform_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool platform_render(const R_CommandList *commands) {
    shown_count = commands->pass_count;
    for (size_t i = 0; i < shown_count && i < SHOWN_PASSES; ++i)
        memcpy(shown_passes[i], commands->passes[i].projection.matrix, sizeof shown_passes[i]);
    return shown_count <= SHOWN_PASSES && R_Validate(commands);
}

/* No capture is taken, so none is ever handed back. */
static bool platform_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void platform_capture_done(unsigned char *rgb) {
    EXPECT(rgb == nullptr, "a capture nobody took came back");
}

/** Starts the engine, the Input plugin with a captured mouse and the renderer over the platform. */
static inline void picture_start(void) {
    static const R_HostSys platform = {.present = platform_present,
                                       .capture_to_memory = platform_capture,
                                       .free_capture = platform_capture_done,
                                       .render_target_size = platform_size,
                                       .update_resources = platform_update,
                                       .render = platform_render,
                                       .set_render_size = platform_set_size};
    view_engine = InTest_Engine();
    assert(view_engine != nullptr);
    const int registered = Sys_CvarsRegister(motech_engine_cvars(view_engine));
    assert(registered == MOTECH_OK);
    const MoTechPluginInfo input = IN_Plugin();
    assert(input.kind == MOTECH_PLUGIN_INPUT);
    IN_SdlMouseCaptured(true);
    EXPECT(R_PluginBind(&platform, false) == MOTECH_OK, "the fake platform does not bind");
}

/** Puts the late turn of every player on the open picture, as the game does before it presents. */
static inline void picture_latch(void) {
    for (int player = 0; player < IN_PLAYERS; ++player) {
        const NativeMouseLook late = IN_LookLateOffset(player);
        if (late.x != 0.0 || late.y != 0.0)
            EXPECT(R_FrameLatch(player, late.x, late.y) == MOTECH_OK, "a turn of player %d was refused", player);
    }
}

/** Where the middle of a picture looks: the heading in radians, right is positive, and how far up. It is the one
 * direction with no clip x and no clip y, so it holds whatever way the picture was turned. */
static inline void picture_middle(const float shown[16], double *yaw, double *pitch) {
    const double x[3] = {shown[0], shown[4], shown[8]}, y[3] = {shown[1], shown[5], shown[9]};
    double ahead[3];
    for (size_t i = 0; i < 3; ++i) {
        const size_t j = (i + 1) % 3, k = (i + 2) % 3;
        ahead[i] = x[j] * y[k] - x[k] * y[j];
    }
    const double side = ahead[0] * shown[3] + ahead[1] * shown[7] + ahead[2] * shown[11] < 0.0 ? -1.0 : 1.0;
    *yaw = atan2(-side * ahead[0], -side * ahead[2]);
    *pitch = atan2(side * ahead[1], hypot(ahead[0], ahead[2]));
}

/** Ends what picture_start began and gives the exit code of the test. */
static inline int picture_finish(const char *name) {
    R_PluginShutdown();
    IN_Shutdown();
    InTest_Destroy();
    (void)printf(failures ? "%s: %d failure(s)\n" : "%s: ok\n", name, failures);
    return failures ? 1 : 0;
}

#endif
