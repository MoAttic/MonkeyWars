/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one boot bar (sys/sys_boot_bar.h): the geometry of the bar and the percentage above it, the percentage centred on the
 * bar and the stage text centred on the screen at every size of the test matrix, and the stages of the start that fill the
 * one bar from 0 to 100 percent and end with Preparing Shaders. */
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
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_SHADERS), "PREPARING SHADERS") == 0, "the last stage is Preparing Shaders");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_UNPACK), "UNPACKING ROM PACKS") == 0, "the unpack stage names the packs");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_VERIFY), "VERIFYING ROM PACKS") == 0, "the first stage verifies the packs");
    check(strcmp(sys_boot_stage_label(SYS_BOOT_STAGE_ASSETS), "LOADING GAME ASSETS") == 0, "the assets stage is named");
    check(sys_boot_stage_label(SYS_BOOT_STAGE_COUNT) == nullptr, "a stage past the last has no name");
    check(sys_boot_fraction(nullptr, SYS_BOOT_STAGE_VERIFY, 0.5f) == 0.0f, "no plan is the start");
    check(sys_boot_fraction(&plan, (SysBootStage)9, 0.5f) == 0.0f, "no stage is the start");
}

/* The percentage sits above the bar, centred on it, as tall as the stage text in whole multiples of the font's rows and
 * over its own black patch, and the stage text is centred on the target, at every size of the matrix and every percent. */
static int check_size(const TestMatrixSize *size, void *user) {
    const SysBootFont *font = user;
    const uint32_t w = size->width, h = size->height;
    const SysBarRect track = sys_progress_boot_track(w, h);
    for (int percent = 0; percent <= 100; percent += (percent < 10 || percent > 95) ? 1 : 9) {
        SysBootScene scene;
        const float fraction = percent == 100 ? 1.0f : ((float)percent + 0.25f) / 100.0f;
        check(sys_boot_scene(font, w, h, fraction, sys_boot_stage_label(SYS_BOOT_STAGE_SHADERS), &scene), size->label);
        check(scene.percent == percent, "the scene carries the percent");
        char expected[8];
        (void)snprintf(expected, sizeof expected, "%d%%", percent);
        check(strcmp(scene.percent_text, expected) == 0, "the percent text is NN%");
        check(scene.bar.track.x == track.x && scene.bar.track.width == track.width, "the bar is the boot track");
        check(scene.has_percent && scene.has_stage, "both texts are laid out");
        const SysBootText *p = &scene.percent_glyphs;
        check(p->count == strlen(expected), "one glyph for each character of the percent");
        const float cx = (float)track.x + (float)track.width * 0.5f;
        check(absf((p->left + p->right) * 0.5f - cx) <= 0.51f, "the percent is centred across the bar");
        const float tall = p->bottom - p->top, multiple = tall / 6.0f; /* the test font inks 6 rows */
        check(multiple >= 1.0f && absf(multiple - roundf(multiple)) < 1e-3f, "the percent is a whole multiple of its rows");
        check(tall >= (float)h * 0.03f - 3.0f, "the percent is as tall as the stage text");
        check(p->top >= 0.0f && p->bottom < (float)track.y, "the percent stands above the bar");
        const SysBarRect patch = scene.percent_patch;
        const float shadow = R_TextShadowOffset((float)h);
        check((float)patch.x <= p->left && (float)patch.y <= p->top, "the patch starts before the percent");
        check((float)patch.x + (float)patch.width >= p->right + shadow &&
                  (float)patch.y + (float)patch.height >= p->bottom + shadow,
              "the patch covers the percent and its shadow");
        check(patch.y + (int32_t)patch.height <= track.y, "the patch leaves the bar whole");
        float previous = p->left;
        for (uint32_t g = 0; g < p->count; ++g) {
            check(p->glyphs[g].x >= previous - 0.01f, "the glyphs follow each other left to right");
            check(p->glyphs[g].u1 > p->glyphs[g].u0 && p->glyphs[g].v1 > p->glyphs[g].v0, "each glyph shows a part of the atlas");
            previous = p->glyphs[g].x;
        }
        const SysBootText *s = &scene.stage_glyphs;
        check(absf((s->left + s->right) * 0.5f - (float)w * 0.5f) <= 0.51f, "the stage is centred across the screen");
        check(absf((s->top + s->bottom) * 0.5f - (float)h * 0.5f) <= 0.51f, "the stage is centred down the screen");
        check(s->left >= 0.0f && s->right <= (float)w, "the stage stays on the screen");
        check(s->bottom <= (float)patch.y || size->height < 100, "the stage does not run into the percent");
    }
    return 0;
}

static void check_scene_edges(const SysBootFont *font) {
    SysBootScene scene;
    check(!sys_boot_scene(nullptr, 1920, 1080, 0.5f, nullptr, &scene), "no font is refused");
    check(!sys_boot_scene(font, 0, 1080, 0.5f, nullptr, &scene), "an empty target is refused");
    check(sys_boot_scene(font, 1920, 1080, 0.5f, nullptr, &scene) && !scene.has_stage && scene.has_percent,
          "no stage text draws the percent alone");
    check(!sys_boot_scene(font, 1920, 1080, 0.5f, "\xC3\xA9", &scene), "a character outside the atlas is refused");
    check(!sys_boot_scene(font, 1920, 1080, 0.5f, "", &scene), "an empty stage text is refused");
    /* a stage text wider than the screen shrinks to fit */
    sys_boot_scene(font, 419, 1999, 0.5f, "PREPARING SHADERS AND LOADING ALL THE GAME ASSETS NOW", &scene);
    check(scene.has_stage && scene.stage_glyphs.left >= 0.0f && scene.stage_glyphs.right <= 419.0f,
          "a long stage text shrinks to the screen");
    /* the bar fills by the fraction */
    sys_boot_scene(font, 1920, 1080, 0.0f, nullptr, &scene);
    check(scene.bar.fill.width == 0 && scene.percent == 0, "0 percent is an empty fill");
    sys_boot_scene(font, 1920, 1080, 1.0f, nullptr, &scene);
    check(scene.bar.fill.width == scene.bar.track.width - 2u * (scene.bar.fill.x - scene.bar.track.x) && scene.percent == 100,
          "100 percent is a full fill");
}

int main(void) {
    SysBootFont font;
    make_font(&font);
    check_font_rules(&font);
    check_percent();
    check_plan();
    (void)TestMatrix_EachSize(check_size, &font);
    check_scene_edges(&font);
    if (failures)
        return EXIT_FAILURE;
    puts("sys_boot_bar: ok");
    return EXIT_SUCCESS;
}
