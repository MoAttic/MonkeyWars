/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boot fonts (sys/sys_boot_font.h): the colourless atlas copy, the widths and every atlas size that is refused of the menu
 * font, the built in default font, and the change from the default font to the menu font halfway along the bar. */
#include "sys/sys_boot_font.h"
#include "test_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ATLAS_W = 192, ATLAS_H = 72, ATLAS_BYTES = ATLAS_W * ATLAS_H * 4 };

static uint8_t atlas[ATLAS_BYTES];
static uint8_t widths[SYS_BOOT_FONT_COUNT];

static void make_inputs(void) {
    for (size_t i = 0; i < ATLAS_BYTES; i += 4) { /* the warm gold of the cartridge's glyphs */
        atlas[i] = 232;
        atlas[i + 1] = 166;
        atlas[i + 2] = 44;
        atlas[i + 3] = 255;
    }
    memset(widths, 5, sizeof widths);
    widths[1] = 0;
    widths[2] = 0; /* no ink */
}

static void refused_inputs_hold_no_font(void) {
    Test_Check(!Sys_BootFontSet(NULL, ATLAS_W, ATLAS_H, widths), "no pixels is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, NULL), "no widths are refused");
    Test_Check(!Sys_BootFontSet(atlas, 0, ATLAS_H, widths), "no width is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, 0, widths), "no height is refused");
    /* Refused on the size alone, before any pixel is read. */
    Test_Check(!Sys_BootFontSet(atlas, 20000, 10984, widths), "20000x10984 is past the atlas limit");
    Test_Check(!Sys_BootFontSet(atlas, 4097, ATLAS_H, widths), "a width past 4096 is refused");
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, UINT32_MAX, widths), "a huge height is refused");
    Test_Check(Sys_BootFontGet() == NULL, "a refused atlas holds no font");
}

static void check_font(const SysBootFont *font) {
    Test_Check(font && font->cell_w == 12 && font->cell_h == 12, "the held font has 12 pixel cells");
    Test_Check(font->rgba != atlas, "the font holds its own copy");
    Test_Check(font->widths[0] == SYS_BOOT_HUD_SPACE && font->widths[1] == 0 && font->widths[2] == 0 &&
                   font->widths[3] == 5,
               "the space takes its own width and a glyph of no width has no ink");
    Test_Check(font->letter_spacing == SYS_BOOT_HUD_SPACING && font->smooth, "the menu font is spaced and takes any size");
    Test_Check(font->rgba[0] == 232 && font->rgba[1] == 232 && font->rgba[2] == 232 && font->rgba[3] == 255,
               "a gold glyph keeps its brightness and loses its colour");
}

/* Atlas sizes that are inside the limit and are not a whole number of cells. */
static void odd_sizes_keep_the_previous_font(void) {
    static const struct {
        uint32_t width, height;
    } sizes[] = {{1337, 777}, {419, 1999}, {4080, 1536}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        uint8_t *pixels = calloc((size_t)sizes[i].width * sizes[i].height, 4);
        Test_Check(pixels != NULL, "the odd atlas allocates");
        Test_Check(!Sys_BootFontSet(pixels, sizes[i].width, sizes[i].height, widths), "an odd atlas size is refused");
        free(pixels);
        check_font(Sys_BootFontGet());
    }
    uint8_t wide[SYS_BOOT_FONT_COUNT];
    memcpy(wide, widths, sizeof wide);
    wide[10] = 13;
    Test_Check(!Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, wide), "a glyph wider than its cell is refused");
    check_font(Sys_BootFontGet());
}

/* The alpha of one pixel of a cell of a font. */
static uint8_t alpha_at(const SysBootFont *font, unsigned index, uint32_t x, uint32_t y) {
    const size_t px = (size_t)(index % SYS_BOOT_FONT_COLUMNS) * font->cell_w + x;
    const size_t py = (size_t)(index / SYS_BOOT_FONT_COLUMNS) * font->cell_h + y;
    return font->rgba[(py * font->width + px) * 4u + 3u];
}

/* Every character of the default font has its ink inside its cell, with clear pixels around it. */
static void default_font_has_every_glyph(void) {
    static const float heights[] = {0.0f, 14.4f, 5000.0f};
    for (size_t i = 0; i < sizeof heights / sizeof *heights; ++i) {
        Sys_BootFontRelease();
        Test_Check(Sys_BootFontAt(0.0f) == NULL, "no font is held at first");
        Test_Check(Sys_BootFontDefault(heights[i]), "the default font is made with no file");
        const SysBootFont *font = Sys_BootFontAt(0.0f);
        Test_Check(font && font->smooth && font->letter_spacing == 0, "the default font sets the bar");
        for (unsigned g = 1; g < SYS_BOOT_FONT_COUNT - 1u; ++g) {
            Test_Check(font->widths[g] > 0 && font->ink_top[g] < font->ink_bottom[g], "a printable character has ink");
            Test_Check(font->ink_top[g] > 0 && font->ink_bottom[g] < font->cell_h, "the ink is whole from top to bottom");
            Test_Check(font->widths[g] < font->cell_w, "a cell is wider than its glyph");
            for (uint32_t y = 0; y < font->cell_h; ++y)
                for (uint32_t x = font->widths[g]; x < font->cell_w; ++x)
                    Test_Check(alpha_at(font, g, x, y) == 0, "no ink runs into the next cell");
        }
        Test_Check(font->widths[0] > 0 && font->ink_top[0] >= font->ink_bottom[0], "a space moves on and has no ink");
    }
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(32.4f), "the default font at 1080 lines");
    const SysBootFont *font = Sys_BootFontAt(0.0f);
    Test_Check(sys_boot_punctuation_rows(font, '.') == 0.0f && sys_boot_punctuation_rows(font, ',') == 0.0f &&
                   sys_boot_punctuation_rows(font, '-') == 0.0f,
               "the default font places its own punctuation");
    const int tall = font->ink_bottom['H' - 32] - font->ink_top['H' - 32];
    Test_Check(tall >= 31 && tall <= 34, "a capital is as tall as the text it sets");
}

/* A start that unpacks its first ROM: the default font sets every frame below half, the prompt font the rest, and no frame
 * is without the whole of its text. */
static void a_first_unpack_changes_the_font_halfway(void) {
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(32.4f), "the default font");
    const SysBootFont *before = Sys_BootFontAt(0.0f);
    const SysBootPlan plan = sys_boot_plan(true);
    int below = 0, above = 0;
    for (int stage = 0; stage < SYS_BOOT_STAGE_COUNT; ++stage)
        for (int i = 0; i <= 100; ++i) {
            /* The import hands the font over at its start, long before the bar is halfway. */
            if (stage == SYS_BOOT_STAGE_UNPACK && i == 1)
                Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "the font of the ROM");
            const float fraction = sys_boot_fraction(&plan, (SysBootStage)stage, (float)i / 100.0f);
            const SysBootFont *font = Sys_BootFontAt(fraction);
            const bool half = fraction >= SYS_BOOT_FONT_SWAP;
            Test_Check(font == (half ? Sys_BootFontGet() : before), "each half of the bar has its own font");
            SysBootLog log;
            sys_boot_log(&plan, fraction, "NUS-NRWE-USA", &log);
            static SysBootScene scene;
            Test_Check(sys_boot_scene(font, 1920, 1080, &log, &scene) && scene.count == log.count && scene.count > 0,
                       "every frame has its text");
            for (uint32_t i = 0; i < log.count; ++i) {
                uint32_t letters = 0;
                for (const char *c = log.line[i].name; *c; ++c)
                    letters += *c != ' ';
                Test_Check(scene.rows[i].name.count == letters && scene.rows[i].state.count == strlen(log.line[i].state),
                           "no character is blank");
            }
            below += !half;
            above += half;
        }
    Test_Check(below > 100 && above > 100, "both halves were drawn");
    const float swap = (SYS_BOOT_FONT_SWAP - plan.start[SYS_BOOT_STAGE_UNPACK]) /
                       (plan.end[SYS_BOOT_STAGE_UNPACK] - plan.start[SYS_BOOT_STAGE_UNPACK]);
    Test_Check(swap > 0.0f && swap < 1.0f, "the change falls while the ROM unpacks");
    Test_Check(Sys_BootFontAt(0.1f) == Sys_BootFontGet(), "a later frame does not go back to the default font");
}

static void one_font_sets_the_whole_bar(void) {
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(20.0f), "the default font");
    Test_Check(Sys_BootFontAt(1.0f) && Sys_BootFontAt(1.0f)->smooth, "with no menu font the default font stays");
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "the font of an installed pack");
    Test_Check(Sys_BootFontAt(0.0f) == Sys_BootFontGet(), "an installed pack sets the bar from its first frame");
}

int main(void) {
    make_inputs();
    Sys_BootFontRelease();
    refused_inputs_hold_no_font();
    Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "a whole atlas is taken");
    check_font(Sys_BootFontGet());
    odd_sizes_keep_the_previous_font();
    const SysBootFont *held = Sys_BootFontGet();
    Test_Check(Sys_BootFontSet(held->rgba, held->width, held->height, widths), "the held pixels can be set again");
    check_font(Sys_BootFontGet());
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontGet() == NULL, "release drops the font");
    Sys_BootFontRelease();
    default_font_has_every_glyph();
    widths[2] = 5; /* every character the bar shows has ink from here on */
    widths[1] = 5;
    a_first_unpack_changes_the_font_halfway();
    one_font_sets_the_whole_bar();
    Sys_BootFontRelease();
    puts("sys_boot_font: ok");
    return 0;
}
