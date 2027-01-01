/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The late latch from the pointer event to the picture, with the two pointer jumps that ended the game on a stream
 * start. SDL events run through Sys_PollInput, the Input plugin, the game's own G_Tick and G_Render and the real renderer
 * plugin. The game step, the frame recording of the HUD and the platform are faked by the linker, so no window, device or
 * pack is needed.
 */
#include "pipeline.h"

#include <SDL3/SDL_init.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "game/g_public.h"
#include "in_look.h"
#include "in_sdl.h"
#include "motech/status.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"

struct GameSession;

enum { TICK_HZ = 60 };

/* The default sensitivity is 8.0 and one unit is 0.025 degree. */
#define RADIANS_PER_COUNT (8.0 * IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE)

static const MoTechGameModApi *game;
static bool view_reads; /* the faked game step has a view that reads the mouse */
static int latch_calls, latch_player, latch_status, published, counted, logged;
static double latch_yaw, latch_pitch, clock_seconds;

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here is reserved. */
#define FAKE(type, symbol, ...)                                  \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol); \
    type fake_##symbol(__VA_ARGS__)

int real_R_FrameLatch(int player, double yaw, double pitch) __asm__("__real_R_FrameLatch");

FAKE(int, Cache_LoadStart, void) {
    return MOTECH_OK;
}

FAKE(void, Cache_PumpLoads, void) {
}

FAKE(void, Game_Boot, struct GameSession *session) {
    (void)session;
}

FAKE(void, ItemMenu_RestoreBootMemory, void) {
}

FAKE(void, G_MenuFrameTick, double seconds, bool authored) {
    (void)seconds;
    (void)authored;
}

/* One game step that builds a frame. The pads are read on every step, the view reads the mouse when there is one. */
FAKE(void, Game_Tick, struct GameSession *session, double fixed_dt) {
    (void)session;
    (void)fixed_dt;
    (void)Pipe_Read(0);
    if (view_reads) {
        (void)IN_ModernInputRead(0);
        IN_LookViewTurned(0, (IN_LookRoom){.yaw = true, .share = 1.0, .down = 3.0, .up = 3.0});
    }
}

FAKE(bool, Hud_FrameIsOpen, void) {
    return true;
}

FAKE(bool, Hud_FramePublish, uint64_t tick, double alpha) {
    (void)tick;
    (void)alpha;
    ++published;
    return true;
}

FAKE(void, G_PictureShown, void) {
    ++counted;
}

/* The renderer's own answer, kept for the checks. */
FAKE(int, R_FrameLatch, int player, double yaw, double pitch) {
    ++latch_calls;
    latch_player = player;
    latch_yaw = yaw;
    latch_pitch = pitch;
    latch_status = real_R_FrameLatch(player, yaw, pitch);
    return latch_status;
}

static bool platform_present(void) {
    return true;
}

static bool platform_set_size(uint32_t width, uint32_t height) {
    return width > 0 && height > 0;
}

static bool platform_size(uint32_t *width, uint32_t *height) {
    *width = *height = 16;
    return true;
}

static bool platform_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool platform_render(const R_CommandList *commands) {
    return commands != nullptr;
}

/* No capture is taken, so none is ever handed back. */
static bool platform_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void platform_capture_done(unsigned char *rgb) {
    TEST_CHECK(rgb == nullptr);
}

static double host_clock(const MoTechHost *host) {
    (void)host;
    return clock_seconds;
}

static void host_log(const MoTechHost *host, int level, const char *message) {
    (void)host;
    (void)level;
    (void)message;
    ++logged;
}

static void tick(void) {
    game->tick(game->self, 1.0 / TICK_HZ);
}

/* Sends motion and lets the pads read it, as a step that builds no frame does. */
static void move(float x, float y) {
    Pipe_Motion(x, y);
    (void)Pipe_Poll();
    (void)Pipe_Read(0);
}

/* Draws one picture and tells whether the renderer took a turn for it. */
static bool picture_turns(void) {
    const int calls = latch_calls, shown = published;
    clock_seconds += 1.0 / TICK_HZ;
    game->render(game->self, 0.0);
    TEST_CHECK(published == shown + 1); /* every picture is shown, whatever the turn */
    TEST_CHECK(counted == published);   /* and the frame rate counter counts it, with or without a new built frame */
    TEST_CHECK(latch_calls <= calls + 1 && latch_player == 0); /* the one player who moved turns that player's view alone */
    return latch_calls > calls && latch_status == MOTECH_OK;
}

/* The pointer goes from the middle of the 1920x1080 output to the middle of the 640x480 window before the mouse is taken. */
static void a_pointer_jump_is_no_turn(float x, float y) {
    IN_SdlMouseCaptured(false);
    view_reads = false;
    const int calls = latch_calls;
    move(x, y);
    TEST_CHECK(!picture_turns());
    TEST_CHECK(latch_calls == calls); /* the source holds nothing, so nothing is asked of the renderer */
    TEST_CHECK(IN_ModernInputRead(0).mouse.x == 0.0);
}

/* The same counts from a held mouse are a flick. The picture stays as built and the view gets the whole turn. */
static void a_flick_is_not_latched_and_not_lost(float x, float y) {
    IN_SdlMouseCaptured(true);
    view_reads = true;
    tick();
    move(x, y);
    TEST_CHECK(!picture_turns() && latch_status == MOTECH_ERR_UNSUPPORTED);
    TEST_CHECK(fabs(latch_yaw - (double)x * RADIANS_PER_COUNT) < 1e-9);
    TEST_CHECK(fabs(latch_pitch + (double)y * RADIANS_PER_COUNT) < 1e-9);
    TEST_CHECK(!picture_turns()); /* a second picture of the same frame goes on too */
    TEST_CHECK(fabs(IN_ModernInputRead(0).turn.x - (double)x * RADIANS_PER_COUNT) < 1e-9);
}

static void a_small_turn_is_latched(void) {
    IN_SdlMouseCaptured(true);
    view_reads = true;
    tick();
    Pipe_Motion(3.0f, 0.0f);
    (void)Pipe_Poll();
    TEST_CHECK(picture_turns() && fabs(latch_yaw - 3.0 * RADIANS_PER_COUNT) < 1e-9); /* with no tick since the motion */
    tick();
    move(20.0f, 0.0f);
    TEST_CHECK(picture_turns() && fabs(latch_yaw - 20.0 * RADIANS_PER_COUNT) < 1e-9);
    /* A frame built with no view that reads the mouse drops what waits. */
    view_reads = false;
    tick();
    TEST_CHECK(!picture_turns());
}

/* The game steps as often as sim_hz says, and does not start without the setting. */
static void the_rate_is_the_setting(void) {
    static const int rates[] = {30, 60, 120, 240, 144, TICK_HZ};
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    MoTechHost quiet = *motech_engine_host(InTest_Engine());
    quiet.log = host_log;
    game = G_Plugin().api;
    TEST_CHECK(game->init(game->self, &quiet) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(motech_cvar_register(cvars, SYS_CVAR_SIM_HZ, "60", 0) != nullptr);
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        char text[16];
        TEST_CHECK(snprintf(text, sizeof text, "%d", rates[i]) > 0);
        TEST_CHECK(motech_cvar_set(cvars, SYS_CVAR_SIM_HZ, text) == MOTECH_OK);
        TEST_CHECK(game->init(game->self, &quiet) == MOTECH_OK);
        TEST_CHECK(fabs(motech_engine_fixed_dt(InTest_Engine()) - 1.0 / rates[i]) < 1e-12);
    }
    logged = 0;
}

int main(void) {
    static const R_HostSys platform = {.present = platform_present,
                                       .capture_to_memory = platform_capture,
                                       .free_capture = platform_capture_done,
                                       .render_target_size = platform_size,
                                       .update_resources = platform_update,
                                       .render = platform_render,
                                       .set_render_size = platform_set_size};
    the_rate_is_the_setting(); /* the engine starts the game before its first tick, so before it is booted */
    Pipe_Start(TICK_HZ, nullptr, nullptr);
    (void)Pipe_Poll();
    game = G_Plugin().api;
    MoTechHost host = *motech_engine_host(InTest_Engine());
    host.clock = host_clock;
    host.log = host_log;
    TEST_CHECK(game->init(game->self, &host) == MOTECH_OK);
    TEST_CHECK(R_PluginBind(&platform, false) == MOTECH_OK && R_FrameBegin(16, 16) == MOTECH_OK);
    tick();

    /* The turns of the two crash reports of 2026-12-26, from the pixels the pointer jumped. */
    a_pointer_jump_is_no_turn(-640.0f, -300.0f);
    a_pointer_jump_is_no_turn(-641.0f, -301.0f);
    TEST_CHECK(logged == 0);
    a_flick_is_not_latched_and_not_lost(-640.0f, -300.0f);
    TEST_CHECK(fabs(latch_yaw + 2.234021) < 1e-6 && fabs(latch_pitch - 1.047198) < 1e-6);
    a_flick_is_not_latched_and_not_lost(-641.0f, -301.0f);
    TEST_CHECK(fabs(latch_yaw + 2.237512) < 1e-6 && fabs(latch_pitch - 1.050688) < 1e-6);
    TEST_CHECK(logged == 1); /* the first refusal is said, the rest are not repeated */
    a_small_turn_is_latched();

    R_PluginShutdown();
    Pipe_Stop();
    SDL_Quit();
    puts("late latch: pointer jumps turn nothing, wide turns leave the picture as built");
    return EXIT_SUCCESS;
}
