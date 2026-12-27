/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The loading screen (sys/sys_boot_bar.h): the log of one line for each step with its percentage or DONE, its lines left
 * aligned above the one bar at every size of the test matrix, the punctuation of a top aligned font, and the stages of the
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
 * wide, a space blank. */
enum { ATLAS_W = 192, ATLAS_H = 72 };
static uint8_t atlas[ATLAS_W * ATLAS_H * 4];
static uint8_t widths[SYS_BOOT_FONT_COUNT];

static void make_font(SysBootFont *font) {
    memset(atlas, 0, sizeof atlas);
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i) {
        const bool blank = i == 0;
        widths[i] = blank ? 0 : (uint8_t)(4u + i % 4u);
        for (unsigned y = 2; !blank && y < 8; ++y)
            for (unsigned x = 0; x < widths[i]; ++x) {
                const unsigned px = (i % 16u) * 12u + x, py = (i / 16u) * 12u + y;
                atlas[((size_t)py * ATLAS_W + px) * 4u + 3u] = 255;
            }
    }
    check(sys_boot_font_init(font, atlas, ATLAS_W, ATLAS_H, widths, 2), "the test font binds");
}

static float absf(float v) {
    return v < 0.0f ? -v : v;
}

static void check_font_rules(const SysBootFont *font) {
    check(font->cell_w == 12 && font->cell_h == 12, "the cells are 12 pixels");
    check(font->ink_top['A' - 32] == 2 && font->ink_bottom['A' - 32] == 8, "the inked rows of a glyph are read");
    check(font->ink_top[0] >= font->ink_bottom[0], "a space has no ink");
    SysBootFont bad;
    check(!sys_boot_font_init(&bad, atlas, 190, ATLAS_H, widths, 2), "an atlas that is not 16 cells wide is refused");
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, 70, widths, 2), "an atlas that is not 6 cells high is refused");
    check(!sys_boot_font_init(&bad, nullptr, ATLAS_W, ATLAS_H, widths, 2), "no pixels is refused");
    uint8_t wide[SYS_BOOT_FONT_COUNT];
    memcpy(wide, widths, sizeof wide);
    wide[5] = 13;
    check(!sys_boot_font_init(&bad, atlas, ATLAS_W, ATLAS_H, wide, 2), "a width past the cell is refused");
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

static bool line_is(const SysBootLog *log, uint32_t i, const char *name, const char *state, SysBootStep step) {
    return i < log->count && !strcmp(log->line[i].name, name) && !strcmp(log->line[i].state, state) &&
           log->line[i].step == step;
}

static void check_log(void) {
    const SysBootPlan plan = sys_boot_plan(true);
    SysBootLog log;
    sys_boot_log(&plan, 0.0f, nullptr, &log);
    check(log.count == 1 && line_is(&log, 0, "Verifying ROM packs", "0%", SYS_BOOT_STEP_RUNNING),
          "the start lists the first step alone");
    sys_boot_log(&plan, sys_boot_fraction(&plan, SYS_BOOT_STAGE_UNPACK, 0.455f), "NUS-NRWE-USA", &log);
    check(log.count == 2 && line_is(&log, 0, "Verifying NUS-NRWE-USA", "Done", SYS_BOOT_STEP_DONE) &&
              line_is(&log, 1, "Extracting NUS-NRWE-USA", "45%", SYS_BOOT_STEP_RUNNING),
          "a step past is done, the running one has its own percentage and a step to come has no line");
    sys_boot_log(&plan, 1.0f, "NUS-NRWD-NOE", &log);
    for (uint32_t i = 0; i < log.count; ++i)
        check(log.line[i].step == SYS_BOOT_STEP_DONE, "a full bar has every step done");
    sys_boot_log_add(&log, SYS_BOOT_HOLD_PROMPT, "", SYS_BOOT_STEP_RUNNING);
    sys_boot_log_add(&log, "ONE TOO MANY", "", SYS_BOOT_STEP_RUNNING);
    check(log.count == SYS_BOOT_LOG_LINES && line_is(&log, 4, "Press any button", "", SYS_BOOT_STEP_RUNNING),
          "a full log takes no more");
    const SysBootPlan installed = sys_boot_plan(false);
    sys_boot_log(&installed, 1.0f, nullptr, &log);
    check(log.count == 3, "a start with installed packs has no extract line");
    sys_boot_log(nullptr, 0.5f, nullptr, &log);
    check(log.count == 0, "no plan has no lines");
    uint8_t done[3];
    sys_boot_color(SYS_BOOT_STEP_DONE, true, done);
    check(done[0] == 204 && done[2] == 210, "done is a muted white");
    for (int step = SYS_BOOT_STEP_RUNNING; step <= SYS_BOOT_STEP_DONE; ++step)
        for (int state = 0; state < 2; ++state) {
            uint8_t rgb[3];
            sys_boot_color((SysBootStep)step, state != 0, rgb);
            check(rgb[0] <= rgb[1] && rgb[1] <= rgb[2], "no line of the loading screen is warm");
        }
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
    float first_top = -1.0f;
    for (int percent = 0; percent <= 100; percent += 5) {
        SysBootLog log;
        sys_boot_log(&plan, (float)percent / 100.0f, "NUS-NRWE-USA", &log);
        static SysBootScene scene;
        check(sys_boot_scene(font, w, h, &log, &scene), size->label);
        check(scene.bar.track.x == track.x && scene.bar.track.width == track.width, "the bar is the boot track");
        check(scene.count == log.count || scene.count == 0, "every line or, with no room, none");
        float below = 0.0f;
        for (uint32_t i = 0; i < scene.count; ++i) {
            const SysBootText *name = &scene.rows[i].name, *state = &scene.rows[i].state;
            check(absf(name->left - (float)track.x) <= 0.01f, "a line starts at the left edge of the bar");
            check(state->left > name->right && state->right <= (float)w - (float)track.x + 0.51f,
                  "the state stands in its column inside the margin");
            check(name->top >= below && name->bottom <= (float)scene.percent_patch.y + 1.0f,
                  "a line is under the one before and above the percent");
            const SysBarRect patch = scene.rows[i].patch;
            check((float)patch.x <= name->left && (float)patch.y <= name->top &&
                      (float)patch.x + (float)patch.width >= state->right &&
                      (float)patch.y + (float)patch.height >= name->bottom,
                  "the patch covers the line");
            below = name->bottom;
        }
        if (scene.count) {
            check(absf(scene.percent.left - (float)track.x) <= 0.01f && scene.percent.bottom <= (float)track.y,
                  "the percent stands above the left end of the bar");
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
    sys_boot_log_add(&log, "\xC3\xA9", "", SYS_BOOT_STEP_RUNNING);
    check(!sys_boot_scene(font, 1920, 1080, &log, &scene), "a character outside the atlas is refused");
    log.count = 0;
    sys_boot_log_add(&log, "PREPARING SHADERS AND LOADING ALL THE GAME ASSETS NOW", "", SYS_BOOT_STEP_RUNNING);
    check(sys_boot_scene(font, 419, 1999, &log, &scene) && scene.count == 1 && scene.rows[0].name.right <= 419.0f,
          "a long line shrinks to the screen");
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
    check_punctuation(&font);
    (void)TestMatrix_EachSize(check_size, &font);
    check_scene_edges(&font);
    if (failures)
        return EXIT_FAILURE;
    puts("sys_boot_bar: ok");
    return EXIT_SUCCESS;
}
