/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The loading screen (sys/sys_boot_bar.h): the log of one line for each step with its growing dots, or Complete or Failed in
 * one column, its lines left aligned above the one bar at every size of the test matrix, the percent behind the bar with the
 * live text and the prompt under it, the pace of the frames, the punctuation of a top aligned font, and the stages of the
 * start that fill the bar from 0 to 100 percent and end with Preparing Shaders. */
#include "sys/sys_boot_bar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_matrix.h"

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* A prompt font as the archive's: 16 by 6 cells of 12 pixels, a glyph inked on rows 2 to 7 of its cell and 4 to 7 columns
 * wide, a space blank. Two clear pixels lie on each side of a cell. */
enum { ATLAS_W = 256, ATLAS_H = 96, GUTTER = 2 };
static uint8_t atlas[ATLAS_W * ATLAS_H * 4];
static uint8_t widths[SYS_BOOT_FONT_COUNT];

static void make_font(SysBootFont *font) {
    memset(atlas, 0, sizeof atlas);
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i) {
        const bool blank = i == 0;
        widths[i] = blank ? 0 : (uint8_t)(4u + i % 4u);
        for (unsigned y = 2; !blank && y < 8; ++y)
            for (unsigned x = 0; x < widths[i]; ++x) {
                const unsigned px = (i % 16u) * 16u + GUTTER + x, py = (i / 16u) * 16u + GUTTER + y;
                atlas[((size_t)py * ATLAS_W + px) * 4u + 3u] = 255;
            }
    }
    check(sys_boot_font_init(font, atlas, ATLAS_W, ATLAS_H, GUTTER, widths, 2), "the test font binds");
}

static float absf(float v) {
    return v < 0.0f ? -v : v;
}

static void check_font_rules(const SysBootFont *font) {
    check(font->cell_w == 12 && font->cell_h == 12, "the cells are 12 pixels");
    check(font->ink_top['A' - 32] == 2 && font->ink_bottom['A' - 32] == 8, "the inked rows of a glyph are read");
    check(font->ink_top[0] >= font->ink_bottom[0], "a space has no ink");
    SysBootFont bad;
    check(!sys_boot_font_init(&bad, atlas, 254, ATLAS_H, GUTTER, widths, 2),
          "an atlas that is not 16 cells wide is refused");
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, 94, GUTTER, widths, 2), "an atlas that is not 6 cells high is refused");
    check(!sys_boot_font_init(&bad, nullptr, ATLAS_W, ATLAS_H, GUTTER, widths, 2), "no pixels is refused");
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, ATLAS_H, 0, widths, 2), "an atlas with no gutters is refused");
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, ATLAS_H, 8, widths, 2), "gutters that leave no cell are refused");
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, ATLAS_H, UINT32_MAX, widths, 2), "a huge gutter is refused");
    uint8_t wide[SYS_BOOT_FONT_COUNT];
    memcpy(wide, widths, sizeof wide);
    wide[5] = 13;
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, ATLAS_H, GUTTER, wide, 2), "a width past the cell is refused");
}

static void check_percent(void) {
    check(sys_boot_percent(0.0f) == 0, "0.0 is 0 percent");
    check(sys_boot_percent(0.004f) == 0, "a fraction under one percent is 0");
    check(sys_boot_percent(0.5f) == 50, "half is 50 percent");
    check(sys_boot_percent(0.999f) == 99, "just short of full is 99, never 100");
    check(sys_boot_percent(1.0f) == 100, "full is 100 percent");
    check(sys_boot_percent(3.0f) == 100 && sys_boot_percent(-1.0f) == 0 && sys_boot_percent(NAN) == 0,
          "the percent is held to 0 through 100");
    int last = 0;
    for (int i = 0; i <= 1000; ++i) {
        const int now = sys_boot_percent((float)i / 1000.0f);
        check(now >= last && now <= 100, "the percent never runs backwards");
        last = now;
    }
}

static void check_plan(void) {
    for (int unpack = 0; unpack < 2; ++unpack) {
        const SysBootPlan plan = sys_boot_plan(unpack != 0);
        check(plan.start[SYS_BOOT_STAGE_VERIFY] == 0.0f, "the first stage starts the bar at 0");
        check(plan.end[SYS_BOOT_STAGE_SHADERS] == 1.0f, "the last stage ends the bar at 100 percent");
        for (int s = 0; s < SYS_BOOT_STAGE_COUNT; ++s) {
            check(plan.end[s] >= plan.start[s], "a stage never runs backwards");
            check(s == 0 || plan.start[s] == plan.end[s - 1], "the stages follow each other without a gap");
        }
        check(plan.end[SYS_BOOT_STAGE_SHADERS] - plan.start[SYS_BOOT_STAGE_SHADERS] > 0.2f,
              "Preparing Shaders fills the end of the one bar");
        check((plan.end[SYS_BOOT_STAGE_UNPACK] == plan.start[SYS_BOOT_STAGE_UNPACK]) == !unpack,
              "the unpack stage is empty on a start that finds the packs installed");
    }
    const SysBootPlan plan = sys_boot_plan(true);
    float last = 0.0f;
    for (int s = 0; s < SYS_BOOT_STAGE_COUNT; ++s)
        for (int i = 0; i <= 10; ++i) {
            const float f = sys_boot_fraction(&plan, (SysBootStage)s, (float)i / 10.0f);
            check(f >= last, "the one bar never runs backwards across the stages");
            last = f;
        }
    check(last == 1.0f, "the bar ends full after Preparing Shaders");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_SHADERS), "Preparing shaders") == 0, "the last stage is Preparing Shaders");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_UNPACK), "Extracting") == 0, "the unpack stage extracts");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_VERIFY), "Verifying ROM packs") == 0, "the first stage verifies the packs");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_ASSETS), "Loading game assets") == 0, "the assets stage is named");
    check(sys_boot_stage_label(SYS_BOOT_STAGE_COUNT) == nullptr, "a stage past the last has no name");
    check(sys_boot_fraction(nullptr, SYS_BOOT_STAGE_VERIFY, 0.5f) == 0.0f, "no plan is the start");
    check(sys_boot_fraction(&plan, (SysBootStage)9, 0.5f) == 0.0f, "no stage is the start");
}

static bool line_is(const SysBootLog *log, uint32_t i, const char *name, SysBootStep step) {
    return i < log->count && !strcmp(log->line[i].name, name) && log->line[i].step == step;
}

static void check_log(void) {
    const SysBootPlan plan = sys_boot_plan(true);
    SysBootLog log;
    sys_boot_log(&plan, 0.0f, nullptr, &log);
    check(log.count == 1 && line_is(&log, 0, "Verifying ROM packs", SYS_BOOT_STEP_RUNNING),
          "the start lists the first step alone");
    sys_boot_log(&plan, sys_boot_fraction(&plan, SYS_BOOT_STAGE_UNPACK, 0.455f), "NUS-NRWE-USA", &log);
    check(log.count == 2 && line_is(&log, 0, "Verifying ROM packs", SYS_BOOT_STEP_DONE) &&
              line_is(&log, 1, "Extracting NUS-NRWE-USA", SYS_BOOT_STEP_RUNNING),
          "a step past is done, one is running and a step to come has no line");
    check(!strcmp(sys_boot_step_state(SYS_BOOT_STEP_RUNNING), "") &&
              !strcmp(sys_boot_step_state(SYS_BOOT_STEP_DONE), "Complete") &&
              !strcmp(sys_boot_step_state(SYS_BOOT_STEP_FAILED), "Failed"),
          "only a finished step has a state");
    SysBootPlan broken = plan;
    broken.failed[SYS_BOOT_STAGE_UNPACK] = true;
    for (int i = 0; i <= 1; ++i) {
        const SysBootStage stage = i ? SYS_BOOT_STAGE_ASSETS : SYS_BOOT_STAGE_UNPACK;
        sys_boot_log(&broken, sys_boot_fraction(&broken, stage, 0.5f), "NUS-NRWE-USA", &log);
        check(line_is(&log, 0, "Verifying ROM packs", SYS_BOOT_STEP_DONE) &&
                  line_is(&log, 1, "Extracting NUS-NRWE-USA", SYS_BOOT_STEP_FAILED),
              "a failed step says so at once and for the rest of the start");
    }
    sys_boot_log(&plan, 1.0f, "NUS-NRWD-NOE", &log);
    for (uint32_t i = 0; i < log.count; ++i)
        check(log.line[i].step == SYS_BOOT_STEP_DONE, "a full bar has every step done");
    sys_boot_log_add(&log, "ONE TOO MANY", SYS_BOOT_STEP_RUNNING);
    check(log.count == SYS_BOOT_LOG_LINES && line_is(&log, 3, "Preparing shaders", SYS_BOOT_STEP_DONE),
          "a full log takes no more");
    const SysBootPlan installed = sys_boot_plan(false);
    sys_boot_log(&installed, 1.0f, nullptr, &log);
    check(log.count == 3, "a start with installed packs has no extract line");
    sys_boot_log(nullptr, 0.5f, nullptr, &log);
    check(log.count == 0, "no plan has no lines");
    uint8_t done[3];
    sys_boot_color(SYS_BOOT_STEP_DONE, true, done);
    check(done[0] == 204 && done[2] == 210, "done is a muted white");
    for (int step = SYS_BOOT_STEP_RUNNING; step <= SYS_BOOT_STEP_FAILED; ++step)
        for (int state = 0; state < 2; ++state) {
            uint8_t rgb[3];
            sys_boot_color((SysBootStep)step, state != 0, rgb);
            check(rgb[0] <= rgb[1] && rgb[1] <= rgb[2], "no line of the loading screen is warm");
        }
}

/* The dots run one, two, three and around again with the clock, and the live text keeps what a font can set. */
static void check_live(void) {
    for (uint64_t ms = 0; ms < (uint64_t)6 * SYS_BOOT_DOT_MS; ++ms)
        check(sys_boot_dots(ms) == 1u + ms / SYS_BOOT_DOT_MS % 3u, "the dots follow the clock");
    SysBootLog log = {0};
    sys_boot_log_live(&log, "Writing textures/world/0123.png", SYS_BOOT_DOT_MS);
    check(log.dots == 2 && !strcmp(log.activity, "Writing textures/world/0123.png"), "the live text is the work");
    sys_boot_log_live(&log, "caf\xC3\xA9\n", 0);
    check(log.dots == 1 && !strcmp(log.activity, "caf???"), "a character no boot font holds is a question mark");
    char longest[200];
    memset(longest, 'W', sizeof longest);
    longest[sizeof longest - 1] = '\0';
    sys_boot_log_live(&log, longest, 0);
    check(strlen(log.activity) == SYS_BOOT_TEXT_MAX, "a long text is cut to what a line holds");
    sys_boot_log_live(&log, nullptr, 0);
    check(log.activity[0] == '\0', "no work has no text");
}

/* Frames follow each other at the rate of a display, and a frame that costs time makes room for the work behind it. */
static void check_pace(void) {
    const uint64_t ms = 1000000u;
    check(sys_boot_frame_due(5, 0, 0), "the first frame draws");
    check(!sys_boot_frame_due(115 * ms, 100 * ms, 0) && sys_boot_frame_due(116 * ms, 100 * ms, 0), "sixty frames a second");
    check(!sys_boot_frame_due(189 * ms, 100 * ms, 10 * ms) && sys_boot_frame_due(190 * ms, 100 * ms, 10 * ms),
          "the frames take a tenth of the time");
    check(!sys_boot_frame_due(349 * ms, 100 * ms, UINT64_MAX) && sys_boot_frame_due(350 * ms, 100 * ms, UINT64_MAX),
          "the slowest device still shows four frames a second");
    check(sys_boot_frame_due(1, 100 * ms, 0), "a clock that went back draws");
}

/* A font whose period, comma and hyphen sit at the top of their cell stands the first two on the foot of the capitals and
 * the hyphen at their middle. A font that places them keeps them. */
static void check_punctuation(const SysBootFont *placed) {
    check(sys_boot_punctuation_rows(placed, '.') == 0.0f, "a glyph on the capitals' own rows stays");
    SysBootFont font = *placed;
    const char marks[] = {'.', ',', '-'};
    for (size_t i = 0; i < sizeof marks; ++i) {
        font.ink_top[marks[i] - 32] = 2;
        font.ink_bottom[marks[i] - 32] = 4;
    }
    check(sys_boot_punctuation_rows(&font, '.') == 4.0f && sys_boot_punctuation_rows(&font, ',') == 4.0f,
          "a period and a comma drop to the foot");
    check(sys_boot_punctuation_rows(&font, '-') == 2.0f, "a hyphen drops to the middle");
    check(sys_boot_punctuation_rows(&font, 'A') == 0.0f, "a letter stays");
    font.ink_top['.' - 32] = 6;
    font.ink_bottom['.' - 32] = 8;
    check(sys_boot_punctuation_rows(&font, '.') == 0.0f, "a placed period stays");
}

/* The lines are left aligned with the bar, one under the other above it, of one size, each over a black patch that covers
 * it, and each keeps its place as later ones appear. */
static int check_size(const TestMatrixSize *size, void *user) {
    const SysBootFont *font = user;
    const uint32_t w = size->width, h = size->height;
    const SysBarRect track = sys_progress_boot_track(w, h);
    const SysBootPlan plan = sys_boot_plan(true);
    float first_top = -1.0f, column = -1.0f;
    for (int percent = 0; percent <= 100; percent += 5) {
        SysBootLog log;
        sys_boot_log(&plan, (float)percent / 100.0f, "NUS-NRWE-USA", &log);
        sys_boot_log_live(&log, "Writing textures/world/0123456789abcdef_0123456789abcdef.png", (uint64_t)percent * 60u);
        log.prompt = percent == 100 ? SYS_BOOT_HOLD_PROMPT : nullptr;
        static SysBootScene scene;
        check(sys_boot_scene(font, w, h, &log, &scene), size->label);
        check(scene.bar.track.x == track.x && scene.bar.track.width == track.width, "the bar is the boot track");
        check(scene.count == log.count || scene.count == 0, "every line or, with no room, none");
        float below = 0.0f;
        for (uint32_t i = 0; i < scene.count; ++i) {
            const SysBootText *name = &scene.rows[i].name, *state = &scene.rows[i].state;
            check(absf(name->left - (float)track.x) <= 0.01f, "a line starts at the left edge of the bar");
            check((state->count > 0) == (log.line[i].step == SYS_BOOT_STEP_DONE), "a running step has no state");
            if (state->count) {
                check(state->left > name->right && state->right <= (float)w - (float)track.x + 0.51f,
                      "the state stands in its column inside the margin");
                check(column < 0.0f || state->left == column, "every state starts at the same distance");
                column = state->left;
            }
            check(name->top >= below && name->bottom <= (float)scene.live_patch.y + 1.0f,
                  "a line is under the one before and above the percent");
            const SysBarRect patch = scene.rows[i].patch;
            check((float)patch.x <= name->left && (float)patch.y <= name->top &&
                      (float)patch.x + (float)patch.width >= state->right &&
                      (float)patch.y + (float)patch.height >= name->bottom,
                  "the patch covers the line");
            below = name->bottom;
        }
        if (scene.count) {
            const float bar_end = (float)track.x + (float)track.width, foot = (float)track.y + (float)track.height;
            check(scene.percent.left >= bar_end && scene.percent.right <= (float)w &&
                      absf((scene.percent.top + scene.percent.bottom) * 0.5f - ((float)track.y + foot) * 0.5f) <= 1.0f,
                  "the percent stands behind the bar, at its middle");
            check(scene.activity.count > 0 && scene.activity.left > (float)track.x && scene.activity.top >= foot &&
                      scene.activity.right <= (float)w - (float)track.x + 0.51f,
                  "the live text stands under the bar, set in and inside the margin");
            check((scene.prompt.count > 0) == (percent == 100), "the prompt shows when there is one");
            check(!scene.prompt.count || (scene.prompt.top > scene.activity.bottom && scene.prompt.bottom <= (float)h &&
                                          absf(scene.prompt.left - (float)track.x) <= 0.01f),
                  "the prompt stands under the live text, left aligned with the bar");
            const SysBarRect under = scene.live_patch;
            const float patch_right = (float)under.x + (float)under.width, patch_foot = (float)under.y + (float)under.height;
            check((float)under.y <= scene.percent.top && under.y <= track.y && patch_right >= scene.percent.right &&
                      patch_right >= scene.activity.right && patch_foot >= scene.activity.bottom &&
                      patch_foot >= scene.prompt.bottom,
                  "one patch covers the texts of the bar");
            if (first_top < 0.0f)
                first_top = scene.rows[0].name.top;
            check(absf(scene.rows[0].name.top - first_top) <= 1.0f, "a line keeps its place");
        }
    }
    return 0;
}

static void check_scene_edges(const SysBootFont *font) {
    static SysBootScene scene;
    SysBootLog log = {.fraction = 0.5f};
    check(!sys_boot_scene(nullptr, 1920, 1080, &log, &scene), "no font is refused");
    check(!sys_boot_scene(font, 0, 1080, &log, &scene), "an empty target is refused");
    check(!sys_boot_scene(font, 1920, 1080, nullptr, &scene), "no log is refused");
    check(sys_boot_scene(font, 1920, 1080, &log, &scene) && scene.count == 0, "an empty log draws the bar alone");
    sys_boot_log_add(&log, "\xC3\xA9", SYS_BOOT_STEP_RUNNING);
    check(!sys_boot_scene(font, 1920, 1080, &log, &scene), "a character outside the atlas is refused");
    log.count = 0;
    sys_boot_log_add(&log, "PREPARING SHADERS AND LOADING ALL THE GAME ASSETS NOW", SYS_BOOT_STEP_RUNNING);
    check(sys_boot_scene(font, 419, 1999, &log, &scene) && scene.count == 1 && scene.rows[0].name.right <= 419.0f,
          "a long line shrinks to the screen");
    static SysBootScene grown;
    for (uint32_t dots = 1; dots <= SYS_BOOT_DOTS; ++dots) {
        log.dots = dots;
        check(sys_boot_scene(font, 419, 1999, &log, &grown) && grown.rows[0].name.count == 45u + dots,
              "a running line shows the dots of the moment");
        for (uint32_t i = 0; i < 45u; ++i)
            check(grown.rows[0].name.glyphs[i].x == scene.rows[0].name.glyphs[i].x &&
                      grown.rows[0].name.glyphs[i].w == scene.rows[0].name.glyphs[i].w,
                  "no letter moves as the dots grow");
    }
    sys_boot_log_live(&log, "W", 0);
    check(sys_boot_scene(font, 1920, 1080, &log, &scene) && scene.activity.count == 1, "a short live text");
    sys_boot_log_live(&log, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 0);
    check(sys_boot_scene(font, 1920, 1080, &log, &grown) && grown.activity.count > 1 &&
              grown.activity.glyphs[0].w == scene.activity.glyphs[0].w && grown.activity.glyphs[0].x == scene.activity.glyphs[0].x,
          "a live text of any length has letters of one size");
    log.fraction = 0.0f;
    check(sys_boot_scene(font, 1920, 1080, &log, &scene) && scene.bar.fill.width == 0, "0 percent is an empty fill");
    log.fraction = 1.0f;
    check(sys_boot_scene(font, 1920, 1080, &log, &scene) &&
              scene.bar.fill.width == scene.bar.track.width - 2u * (scene.bar.fill.x - scene.bar.track.x),
          "100 percent is a full fill");
}

int main(void) {
    SysBootFont font;
    make_font(&font);
    check_font_rules(&font);
    check_percent();
    check_plan();
    check_log();
    check_live();
    check_pace();
    check_punctuation(&font);
    (void)TestMatrix_EachSize(check_size, &font);
    check_scene_edges(&font);
    if (failures)
        return EXIT_FAILURE;
    puts("sys_boot_bar: ok");
    return EXIT_SUCCESS;
}
