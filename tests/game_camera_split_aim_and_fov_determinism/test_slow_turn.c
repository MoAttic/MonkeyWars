/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A slow turn of the mouse, followed from the SDL event to the picture. The counts go through the real Input plugin,
 * the pads are read by a 60 Hz tick, every second tick builds a frame through the real view angle and camera update, and
 * every picture shows that frame through the real renderer plugin with the late turn on it. The clock is a counter, so each
 * run is the same. A picture must show the camera that a frame built at that very moment would have: all counts polled so
 * far, no more and no less. The expected camera is built by the game's own camera code from the sum of the counts sent.
 */
#include "camera_view.h"

#include <SDL3/SDL_events.h>
#include <stdlib.h>

#include "COMMON/FIXED_STEP.H"
#include "in_life.h"
#include "in_look_host.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "renderer/r_plugin.h"

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);

enum { WIDTH = 1920, HEIGHT = 1080, SECONDS = 1 };

/** The view range of a standing player, straight down to straight up. */
static const ViewTuning k_tuning = {0.25f, 0.9f, 0.6f, 0.3f, -1.57079649f, 1.57079649f};

/** One turn of the mouse. */
typedef struct Turn {
    const char *name;
    const char *sensitivity; /* tenths, as the setting stores it */
    int counts_hz;           /* motion events a second, a slow hand sends few */
    float dx, dy;            /* counts of one event */
    float pitch;             /* where the view looks at the start, in radians */
    bool uneven;             /* pictures come a little early or late, as from a loop that shares its machine */
} Turn;

/** What the pictures of a turn showed. */
typedef struct Seen {
    int pictures;
    int stalls;       /* pictures that hold still though the mouse moved since the last one */
    int steps_back;   /* pictures that turn against the mouse */
    double worst;     /* the farthest a point stands from where the expected camera shows it, in pixels */
    double worst_yaw; /* the farthest heading from the expected one, in radians */
} Seen;

static float shown[16];
static LevelActor body;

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
    if (commands->pass_count != 1)
        return false;
    memcpy(shown, commands->passes[0].projection.matrix, sizeof shown);
    return R_Validate(commands);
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

/** Opens the frame of the camera as it stands and records one pass of the world in it. */
static void build_frame(void) {
    static const R_Vertex corners[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                        {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t indices[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batch = {.index_count = 3};
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = corners, .vertex_count = 3, .indices = indices, .index_count = 3,
                         .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
    memcpy(pass.projection.matrix, view_cams[0].viewProjection, sizeof pass.projection.matrix);
    EXPECT(R_FrameBegin(WIDTH, HEIGHT) == MOTECH_OK && R_FramePass(&pass) == MOTECH_OK, "no frame was built");
}

/** One tick: the pads are read, and every second tick the view takes the mouse and a frame is built. */
static bool tick(uint32_t *since) {
    IN_PadFrame pad;
    EXPECT(IN_PadRead(0, &pad) == MOTECH_OK, "the pad was not read");
    if (!Game_StepFrame(since))
        return false;
    ViewTuning tuning = k_tuning;
    IN_LookStage(0, IN_ModernInputRead(0).turn);
    Player_UpdateViewAngles(&view_players[0], &body, &tuning, g_frameElapsedTime);
    Player_UpdatePlayerCamera(&view_players[0], &body);
    build_frame();
    IN_LookFrameBuilt();
    return true;
}

/** The camera of the player at a heading and a pitch, built by the game. The player stays as it was. */
static void camera_at(double yaw, double pitch, float out[16]) {
    const GameplayCamera camera = view_cams[0];
    const f32 heading = body.yaw, tilt = view_players[0].pitch;
    body.yaw = (f32)yaw;
    view_players[0].pitch = (f32)pitch;
    Player_UpdatePlayerCamera(&view_players[0], &body);
    memcpy(out, view_cams[0].viewProjection, 16 * sizeof *out);
    body.yaw = heading;
    view_players[0].pitch = tilt;
    view_cams[0] = camera;
}

/** Where a view shows a point, in pixels from the middle of the picture. False for a point outside the picture. */
static bool on_screen(const float m[16], const double at[3], double pixel[2]) {
    double clip[4];
    for (int row = 0; row < 4; ++row)
        clip[row] = m[row] * at[0] + m[4 + row] * at[1] + m[8 + row] * at[2] + m[12 + row];
    if (!(clip[3] > 0.0))
        return false;
    pixel[0] = clip[0] / clip[3] * WIDTH / 2.0;
    pixel[1] = clip[1] / clip[3] * HEIGHT / 2.0;
    return fabs(clip[0]) <= clip[3] && fabs(clip[1]) <= clip[3];
}

/** The farthest any point of the picture stands from its place in the expected camera, in pixels. */
static double picture_error(const float want[16], double yaw, double pitch) {
    const CVector3 eye = view_cams[0].position;
    double worst = 0.0;
    int seen = 0;
    for (int across = -3; across <= 3; ++across) {
        for (int high = -3; high <= 3; ++high) {
            const double heading = yaw + across * 0.26, tilt = pitch + high * 0.16;
            const double at[3] = {eye.x - 1000.0 * sin(heading) * cos(tilt), eye.y + 1000.0 * sin(tilt),
                                  eye.z - 1000.0 * cos(heading) * cos(tilt)};
            double expected[2], got[2] = {0.0, 0.0};
            if (!on_screen(want, at, expected))
                continue;
            ++seen;
            (void)on_screen(shown, at, got);
            worst = fmax(worst, hypot(got[0] - expected[0], got[1] - expected[1]));
        }
    }
    EXPECT(seen > 12, "only %d points are in the picture", seen);
    return worst;
}

/** Where the middle of the last picture looks: the heading in radians, right is positive, and how far up. It is the one
 * direction with no clip x and no clip y, so it holds whatever way the picture was turned. */
static void shown_middle(double *yaw, double *pitch) {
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

/** Puts the player in a world far from its origin, where a camera loses the most precision, with a view at rest. */
static void stand(const Turn *turn) {
    view_world(1, (ViewSurface){320, 240}, GAME_FRAME_TIME_UNITS);
    body = (LevelActor){0};
    body.position0 = (CVector3){6100.0f, 220.0f, -5300.0f};
    body.rotation.w = 1.0f;
    view_players[0].controlKind = 1;
    view_players[0].pitch = turn->pitch;
    view_records[0].profileMode = 2;
    IN_LookClear(0);
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), "in_mouseSensitivity", turn->sensitivity) == MOTECH_OK,
           "no sensitivity %s", turn->sensitivity);
}

/** Runs a turn at a picture rate and compares every picture with the counts sent before it. */
static Seen run(const Turn *turn, int hz) {
    static const int late_us[] = {0, 2900, -2300, 700, 3100, -3100, 0, -900};
    const double sensitivity = strtod(turn->sensitivity, nullptr) / 10.0;
    const double count = sensitivity * IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE;
    Seen seen = {0};
    uint32_t since = 0;
    int64_t sent = 0, ticks = 0;
    double last_yaw = 0.0, last_pitch = turn->pitch;
    stand(turn);
    (void)InTest_Frame();
    (void)tick(&since);
    (void)tick(&since);
    bool open = true;
    for (int picture = 0; picture <= hz * SECONDS; ++picture) {
        const int64_t us = picture * INT64_C(1000000) / hz + (turn->uneven && picture ? late_us[picture % 8] : 0);
        const int64_t before = sent;
        while ((sent + 1) * INT64_C(1000000) / turn->counts_hz <= us) {
            const SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = turn->dx, .yrel = turn->dy}};
            IN_SdlEvent(&event);
            ++sent;
        }
        (void)InTest_Frame();
        for (; ticks < us * GAME_TICK_HZ / 1000000; ++ticks) {
            if (open && since + 1 == GAME_TICKS_PER_FRAME) /* two ticks of one picture can build only one frame */
                EXPECT(false, "a frame was built over an open one");
            open = tick(&since) || open;
        }
        if (!open)
            EXPECT(R_FrameReplay(WIDTH, HEIGHT) == MOTECH_OK, "no frame to show again");
        NativeMouseLook late;
        if (IN_LookLatePrimary(&late))
            EXPECT(R_FrameLatch(late.x, late.y) == MOTECH_OK, "a slow turn was refused");
        EXPECT(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "no picture");
        open = false;

        const double yaw = (double)sent * turn->dx * count;
        const double pitch = fmax(-1.5707, fmin(1.5707, turn->pitch - (double)sent * turn->dy * count));
        float want[16];
        camera_at(yaw, pitch, want);
        double now_yaw, now_pitch;
        shown_middle(&now_yaw, &now_pitch);
        const double turned = (now_yaw - last_yaw) * turn->dx - (now_pitch - last_pitch) * turn->dy;
        const double least = (double)(sent - before) * count * (turn->dx * turn->dx + turn->dy * turn->dy);
        seen.steps_back += turned < -1e-6;
        seen.stalls += sent > before && turned < least * 0.5;
        seen.worst = fmax(seen.worst, picture_error(want, yaw, pitch));
        seen.worst_yaw = fmax(seen.worst_yaw, fabs(now_yaw - yaw));
        last_yaw = now_yaw;
        last_pitch = now_pitch;
        ++seen.pictures;
    }
    return seen;
}

/** Every picture of a slow turn shows the mouse as it stands: it never holds still, steps back or bends at its edges. */
static void test_slow_turns(void) {
    static const Turn turns[] = {
        {"right, level", "80", 50, 1.0f, 0.0f, 0.0f, false},
        {"right, uneven pictures", "80", 50, 1.0f, 0.0f, 0.0f, true},
        {"left, one event a picture or more", "80", 250, -1.0f, 0.0f, 0.0f, true},
        {"right, finest sensitivity", "1", 125, 1.0f, 0.0f, 0.0f, true},
        {"right, a quarter count", "80", 125, 0.25f, 0.0f, 0.0f, true},
        {"right, looking down", "80", 50, 1.0f, 0.0f, -1.0f, true},
        {"right, looking up", "80", 50, 1.0f, 0.0f, 0.9f, true},
        {"up", "80", 50, 0.0f, -1.0f, -0.3f, true},
        {"right and down", "80", 50, 1.0f, 0.5f, 0.2f, true},
    };
    static const int rates[] = {60, 144};
    for (size_t t = 0; t < sizeof turns / sizeof *turns; ++t) {
        for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
            const Seen seen = run(&turns[t], rates[r]);
            (void)printf("%s at %d Hz: %d pictures, %d stalls, %d steps back, off by %.4f pixels and %.8f radians\n",
                         turns[t].name, rates[r], seen.pictures, seen.stalls, seen.steps_back, seen.worst, seen.worst_yaw);
            EXPECT(seen.stalls == 0, "%s at %d Hz holds still", turns[t].name, rates[r]);
            EXPECT(seen.steps_back == 0, "%s at %d Hz steps back", turns[t].name, rates[r]);
            EXPECT(seen.worst < 0.1, "%s at %d Hz is off by %g pixels", turns[t].name, rates[r], seen.worst);
        }
    }
}

/** A view at the end of its range holds still while the mouse pushes on, and a blocked view holds still altogether. */
static void test_held_views(void) {
    static const Turn push = {"up at the end of the range", "80", 50, 0.0f, -1.0f, 1.5f, true};
    static const int rates[] = {60, 144};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        const Seen seen = run(&push, rates[r]);
        (void)printf("%s at %d Hz: %d steps back\n", push.name, rates[r], seen.steps_back);
        EXPECT(seen.steps_back == 0, "%s at %d Hz steps back", push.name, rates[r]);
    }

    static const Turn still = {"a cooldown", "80", 50, 1.0f, 0.0f, 0.0f, false};
    stand(&still);
    view_players[0].jumpCooldown = 1.0f;
    uint32_t since = 0;
    (void)tick(&since);
    (void)tick(&since);
    const SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = 9.0f}};
    IN_SdlEvent(&event);
    (void)InTest_Frame();
    NativeMouseLook late;
    EXPECT(IN_LookLatePrimary(&late) == 0, "a view that cannot turn shows %g radians", late.x);
    EXPECT(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "no picture");
}

int main(void) {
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
    test_slow_turns();
    test_held_views();
    R_PluginShutdown();
    IN_Shutdown();
    InTest_Destroy();
    if (failures) {
        (void)printf("slow turn: %d failure(s)\n", failures);
        return 1;
    }
    (void)puts("slow turn: ok");
    return 0;
}
