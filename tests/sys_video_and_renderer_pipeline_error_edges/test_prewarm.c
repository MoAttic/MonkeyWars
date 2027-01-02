/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pipeline prewarm of code/sys/sys_video.c: its order, its progress bar and every way it stops
 * or fails. */
#include "harness.h"
#include "sys/sys_extract_paint.h"
#include "motech/gpu_prewarm.h"
#include "sys/sys_progress_bar.h"
#include <math.h>

enum { WIDTH = 640, HEIGHT = 480 };

static void states_in_table_order(unsigned count) {
    CHECK(harness_seen.state_count == count);
    for (unsigned i = 0; i < count; ++i) {
        SysPipelineState wanted;
        CHECK(sys_pipeline_state(i, &wanted));
        const SysPipelineState *seen = &harness_seen.states[i];
        CHECK(seen->depth_test == wanted.depth_test && seen->depth_write == wanted.depth_write);
        CHECK(seen->cull == wanted.cull && seen->blend == wanted.blend && seen->lit == wanted.lit);
        CHECK(seen->filtered == wanted.filtered);
    }
}

/* The clip space right edge of the bar's fill at a fraction on a target. */
static float fill_edge_on(uint32_t width, uint32_t height, float fraction) {
    const SysProgressBar bar = sys_progress_bar(sys_progress_boot_track(width, height), fraction);
    return 2.0f * (float)(bar.fill.x + (int32_t)bar.fill.width) / (float)width - 1.0f;
}

static float fill_edge(float fraction) {
    return fill_edge_on(WIDTH, HEIGHT, fraction);
}

/* Runs one more prewarm on the open window with the switches as they are now. */
static bool again(void) {
    harness_seen.state_count = 0;
    harness_seen.fill_right = -2.0f;
    harness_log_clear();
    return Sys_PrewarmPipelines();
}

static void healthy(void) {
    CHECK(Sys_VideoInit("prewarm", WIDTH, HEIGHT, SYS_WINDOW_WINDOWED));
    states_in_table_order(SYS_PIPELINE_STATES);
    CHECK(harness_logged("pipeline prewarm first frame took") &&
          harness_logged("pipeline prewarm took"));
    CHECK(fabsf(harness_seen.fill_right - fill_edge(1.0f)) < 1e-6f);
    CHECK(!Sys_VideoPrewarming());
}

static void progress_range(void) {
    static const float ranges[][3] = {{0.25f, 0.5f, 0.5f}, {0.0f, 1.0f, 1.0f}, {0.75f, 0.75f, 0.75f}};
    for (size_t i = 0; i < sizeof ranges / sizeof ranges[0]; ++i) {
        harness_reset();
        const SysBootPlan plan = {.start = {[SYS_BOOT_STAGE_SHADERS] = ranges[i][0]},
                                  .end = {[SYS_BOOT_STAGE_SHADERS] = ranges[i][1]}};
        Sys_VideoSetBootSteps(&plan);
        CHECK(again());
        CHECK(fabsf(harness_seen.fill_right - fill_edge(ranges[i][2])) < 1e-6f);
    }
    Sys_VideoSetBootSteps(NULL);
}

static void silent_whoosh(void *user) {
    (void)user;
}

/* With an extraction screen bound, its picture draws on its own and the prewarm reports under its bar. Nothing of the
 * loading bar draws, not even with its font held. */
static void extraction(void) {
    static uint8_t rgba[16 * 10 * 6 * 10 * 4];
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    memset(rgba, 255, sizeof rgba);
    memset(widths, 8, sizeof widths);
    static SysBootFont font;
    CHECK(sys_boot_font_init(&font, rgba, 16 * 10, 6 * 10, 1, widths, 0));
    static MoTechExtractScreen screen;
    const MoTechExtractTheme theme = sys_extract_theme();
    CHECK(motech_extract_screen_init(&screen, 1u, (MoTechExtractSounds){silent_whoosh, NULL}, "1.1.0") == MOTECH_OK);
    CHECK(motech_extract_screen_fonts_ready(&screen, &theme) == MOTECH_OK);
    CHECK(motech_extract_screen_advance(&screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK);
    CHECK(motech_extract_screen_add_rom(&screen, "NUS-NRWE-USA") == MOTECH_OK);
    static SysBootFont bar;
    harness_font(&bar, 3);
    harness_reset();
    Sys_VideoSetBootFont(&bar);
    Sys_VideoSetBootExtract(&screen, &font);
    CHECK(Sys_VideoDrawExtract());
    const unsigned uploads = harness_seen.uploads;
    CHECK(again());
    CHECK(harness_seen.fill_right == -2.0f);
    CHECK(harness_seen.uploads == uploads); /* the textures of the screen stay on the device */
    CHECK(!strncmp(screen.status, "Building index  (", 17));
    CHECK(screen.fraction == 1.0f);
    /* A picture of the first run screen takes the device's textures, so the next frame uploads the screen's again. */
    static const uint8_t picture[4] = {255, 255, 255, 255};
    CHECK(Sys_VideoPresentRgba(picture, 1, 1));
    const unsigned pictured = harness_seen.uploads;
    CHECK(Sys_VideoDrawExtract());
    CHECK(harness_seen.uploads == pictured + 1u);
    Sys_VideoSetBootExtract(NULL, NULL);
    Sys_VideoSetBootFont(NULL);
    CHECK(Sys_VideoDrawExtract());
}

static void stops(void) {
    /* No swapchain image for a few frames: each is drawn again and no state is lost or doubled. */
    harness_reset();
    harness_fail.skip_frames = 5;
    CHECK(again());
    states_in_table_order(SYS_PIPELINE_STATES);

    /* Never an image: the wait is bounded and the states are left for first use. */
    harness_reset();
    harness_fail.skip_frames = 100000;
    unsigned draws = harness_seen.draws;
    CHECK(again());
    CHECK(harness_seen.state_count == 0 && harness_logged("gave no room for a frame"));
    CHECK(harness_seen.draws - draws < 500);

    /* A slow device, past its time budget long before the first states are made: it makes all of those, leaves the rest and
     * shows a full bar. */
    harness_reset();
    harness_fail.frame_ns = 900000000u;
    CHECK(again());
    CHECK(SYS_PIPELINE_STATES_FIRST * (uint64_t)900000000u > MOTECH_GPU_PREWARM_BUDGET_NS);
    CHECK(harness_seen.state_count == SYS_PIPELINE_STATES_FIRST);
    CHECK(harness_logged("states within its time"));
    states_in_table_order(harness_seen.state_count);
    CHECK(fabsf(harness_seen.fill_right - fill_edge(1.0f)) < 1e-6f);

    /* A small machine: the memory bound ends the loop. */
    harness_reset();
    harness_fail.available_kib = 1024;
    harness_fail.rss_growth_pages = 70; /* two frames pass half of the 1 MiB of room */
    CHECK(again());
    CHECK(harness_seen.state_count > 0 && harness_seen.state_count < SYS_PIPELINE_STATES);
    CHECK(harness_logged("bounded by memory"));
    states_in_table_order(harness_seen.state_count);

    /* The same machine on a first start: most of the growth is what the compiler freed, and it goes back after each state, so the
     * bound sees what the states keep and every first state is made. */
    harness_reset();
    harness_fail.available_kib = 1024;
    harness_fail.rss_growth_pages = 70;
    harness_fail.rss_free_pages = 63;
    CHECK(again());
    CHECK(harness_seen.state_count == SYS_PIPELINE_STATES_FIRST);
    CHECK(!harness_logged("bounded by memory"));
    states_in_table_order(harness_seen.state_count);

    /* A driver that keeps much for each state: the first states take more than a sixteenth of the room and less than
     * half, so the states of the previews are left for first use and the log names the memory it measured. */
    harness_reset();
    harness_fail.available_kib = 1024;
    harness_fail.rss_growth_pages = 7; /* 28 KiB for each frame */
    CHECK(again());
    CHECK(harness_seen.state_count == SYS_PIPELINE_STATES_FIRST);
    CHECK(harness_logged("leaves the states of the previews at 14 of 18 states"));
    CHECK(harness_logged("limit"));
    states_in_table_order(harness_seen.state_count);
}

/* A window rotated during the prewarm, to portrait and back: the frames after it are laid out for the new shape and the
 * new target is cleared once. */
static void rotation(void) {
    static const uint32_t shapes[][2] = {{HEIGHT, WIDTH}, {WIDTH, HEIGHT}};
    static SysBootFont solid;
    harness_font(&solid, 3);
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        harness_reset();
        Sys_VideoSetBootFont(&solid);
        harness_fail.rotate_at = 3;
        const unsigned clears = harness_seen.clears;
        CHECK(again());
        CHECK(harness_seen.target_width == shapes[i][0] && harness_seen.target_height == shapes[i][1]);
        CHECK(fabsf(harness_seen.fill_right - fill_edge_on(shapes[i][0], shapes[i][1], 1.0f)) < 1e-6f);
        CHECK(harness_seen.clears == clears + 2u);
        states_in_table_order(SYS_PIPELINE_STATES);
    }
    Sys_VideoSetBootFont(NULL);
}

/* Runs a prewarm under a tier setting and level lighting, and checks which tier and edge its lit states stood under. */
static void lit_states_stand_under(uint32_t setting, bool dynamic, uint32_t tier, unsigned lit) {
    harness_reset();
    memset(harness_seen.tiers, 0, sizeof harness_seen.tiers);
    harness_seen.soft_tiers = 0;
    Sys_VideoSetPrewarmLights(setting, dynamic);
    CHECK(again());
    CHECK(harness_seen.tiers[tier] == lit);
    CHECK(harness_seen.soft_tiers == (dynamic ? lit : 0));
}

/* The lit states stand under the shadow tier that the match draws with, so a match builds no body of its own. That is the
 * tier of the player with level lighting on, and no shadows with it off. */
static void player_tier(void) {
    unsigned lit = 0;
    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState state;
        CHECK(sys_pipeline_state(i, &state));
        lit += state.lit;
    }
    CHECK(lit > 0);
    for (uint32_t tier = R_SHADOW_OFF; tier < R_SHADOW_LEVELS; ++tier) {
        lit_states_stand_under(tier, true, tier, lit);
        lit_states_stand_under(tier, false, R_SHADOW_OFF, lit);
    }
    Sys_VideoSetPrewarmLights(R_SHADOW_HIGH, true);
}

static void failures(void) {
    char error[512];
    harness_reset();
    harness_fail.draw = true;
    CHECK(!again() && !Sys_VideoPrewarming());

    harness_reset();
    harness_fail.present = true;
    CHECK(!again());

    harness_reset();
    harness_fail.state_calloc = true;
    CHECK(!again());
    CHECK(harness_logged("allocate prewarm states"));

    harness_reset();
    harness_fail.window_size = true;
    CHECK(!again());
    CHECK(harness_logged("size the prewarm frames"));

    harness_reset();
    CHECK(Sys_SetRenderSize(1200, 700));
    harness_fail.target = true;
    CHECK(!again());
    CHECK(harness_logged("prepare render targets"));
    harness_fail.target = false;
    CHECK(Sys_SetRenderSize(0, 0));

    /* Every command list allocation may fail: the prewarm says so and frees what it made. */
    long refused = 0;
    for (;; ++refused) {
        harness_reset();
        harness_alloc_fail_at(refused);
        (void)Sys_PrewarmPipelines();
        if (!harness_alloc_ok())
            break;
    }
    CHECK(refused > 0);

    /* The boot font: an atlas the device refuses, then text the font cannot set. */
    static SysBootFont blank, solid;
    harness_font(&blank, 0);
    harness_font(&solid, 3);
    harness_reset();
    harness_fail.upload = true;
    Sys_VideoSetBootFont(&solid);
    CHECK(!again());
    CHECK(!harness_loading(0.5f));
    harness_fail.upload = false;
    CHECK(again());
    states_in_table_order(SYS_PIPELINE_STATES);
    CHECK(harness_loading(0.5f));
    Sys_VideoSetBootFont(&blank);
    CHECK(!again());
    Sys_GetLastError(error, sizeof error);
    CHECK(strstr(error, "set the loading text"));
    CHECK(!harness_loading(0.5f));
    Sys_VideoSetBootFont(NULL);
}

static void init_survives_a_failed_prewarm(void) {
    Sys_VideoShutdown();
    harness_reset();
    harness_fail.draw = true;
    CHECK(Sys_VideoInit("prewarm", WIDTH, HEIGHT, SYS_WINDOW_WINDOWED));
    CHECK(harness_logged("pipeline prewarm did not finish"));
}

int main(void) {
    harness_begin();
    CHECK(!Sys_PrewarmPipelines()); /* before any window */
    healthy();
    progress_range();
    extraction();
    stops();
    rotation();
    player_tier();
    failures();
    init_survives_a_failed_prewarm();
    harness_end();
    return EXIT_SUCCESS;
}
