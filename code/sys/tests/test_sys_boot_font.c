/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boot fonts (sys/sys_boot_font.h): the colourless atlas copy, the widths and every atlas size that is refused of the menu
 * font, the built in default font, the change from the default font to the menu font as soon as it is held, and the letter A
 * of both with opaque glyphs all around it, which shows no part of them at any size. */
#include "sys/sys_boot_font.h"
#include "glyph_bleed.h"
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

/* The four bytes of one pixel of a cell of a font. */
static const uint8_t *pixel_at(const SysBootFont *font, unsigned index, uint32_t x, uint32_t y) {
    return font->rgba + ((size_t)(sys_boot_cell_y(font, index) + y) * font->width + sys_boot_cell_x(font, index) + x) * 4u;
}

static void check_font(const SysBootFont *font) {
    Test_Check(font && font->cell_w == 12 && font->cell_h == 12, "the held font has 12 pixel cells");
    Test_Check(font->rgba != atlas, "the font holds its own copy");
    Test_Check(font->widths[0] == SYS_BOOT_HUD_SPACE && font->widths[1] == 0 && font->widths[2] == 0 &&
                   font->widths[3] == 5,
               "the space takes its own width and a glyph of no width has no ink");
    Test_Check(font->letter_spacing == SYS_BOOT_HUD_SPACING && font->smooth, "the menu font is spaced and takes any size");
    const uint8_t *px = pixel_at(font, 0, 0, 0);
    Test_Check(px[0] == 232 && px[1] == 232 && px[2] == 232 && px[3] == 255,
               "a gold glyph keeps its brightness and loses its colour");
    Test_Check(font->rgba[0] == 232 && font->rgba[3] == 0, "a gutter is clear and has the brightness of its glyph");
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

enum { SPRITE_CELL = 24, SPRITE_W = 16 * SPRITE_CELL, SPRITE_H = 6 * SPRITE_CELL, A_CELL = 'A' - SYS_BOOT_FONT_FIRST };
enum { A_COLUMN = A_CELL % SYS_BOOT_FONT_COLUMNS, A_ROW = A_CELL / SYS_BOOT_FONT_COLUMNS };

/* Draws the letter A of a font from an atlas with opaque neighbours and from one with clear neighbours, from the least size
 * of the loading text up. The cell left of it is the at sign. */
static void a_shows_alone(const SysBootFont *font, const uint8_t *marked, const uint8_t *clear) {
    BleedAtlas opaque = Bleed_Open(marked, font->width, font->height), empty = Bleed_Open(clear, font->width, font->height);
    static const float capitals[] = {SYS_BOOT_CAPITAL_LEAST, 7.2f, 11.0f, 14.4f, 23.5f, 32.4f, 64.8f};
    for (size_t i = 0; i < sizeof capitals / sizeof capitals[0]; ++i) {
        static SysBootText line;
        Test_Check(sys_boot_text_layout(font, "A", 200.0f, 200.0f, INFINITY, capitals[i], &line) && line.count == 1,
                   "the letter lays out");
        const SysBootGlyph *a = &line.glyphs[0];
        Test_Check(!Bleed_Shows(&opaque, &empty, (BleedRect){a->u0, a->v0, a->u1, a->v1}, a->w, a->h),
                   "no part of a neighbour shows in the letter A");
    }
    Bleed_Close(&opaque);
    Bleed_Close(&empty);
}

/* An atlas as a pack holds it, cells side by side, with an A that fills its cell to every edge between glyphs of one
 * alpha. */
static void sprite_fill(uint8_t rgba[SPRITE_W * SPRITE_H * 4], uint8_t alpha) {
    memset(rgba, 200, (size_t)SPRITE_W * SPRITE_H * 4u);
    const size_t left = A_COLUMN * (size_t)SPRITE_CELL, top = A_ROW * (size_t)SPRITE_CELL;
    for (size_t y = 0; y < SPRITE_CELL; ++y)
        for (size_t x = 0; x < SPRITE_CELL; ++x)
            rgba[((top + y) * SPRITE_W + left + x) * 4u + 3u] =
                (uint8_t)(55u + (x * 7u + y * 13u) % 5u * 50u);
    const BleedGrid grid = {.columns = 16, .rows = 6, .cell_w = SPRITE_CELL, .cell_h = SPRITE_CELL, .keep = A_CELL};
    Bleed_FillOthers(rgba, &grid, alpha);
}

/* A copy of the pixels a font holds. */
static uint8_t *pixels_of(const SysBootFont *font) {
    const size_t bytes = (size_t)font->width * font->height * 4u;
    uint8_t *copy = malloc(bytes);
    Test_Check(copy != NULL, "the copy of an atlas allocates");
    memcpy(copy, font->rgba, bytes);
    return copy;
}

static void menu_font_shows_no_neighbour(void) {
    static uint8_t marked[SPRITE_W * SPRITE_H * 4], clear[SPRITE_W * SPRITE_H * 4];
    sprite_fill(marked, 255);
    sprite_fill(clear, 0);
    uint8_t full[SYS_BOOT_FONT_COUNT];
    memset(full, SPRITE_CELL, sizeof full);

    /* The plain atlas shows the at sign in the A, which the gutters are there for. */
    BleedAtlas opaque = Bleed_Open(marked, SPRITE_W, SPRITE_H), empty = Bleed_Open(clear, SPRITE_W, SPRITE_H);
    const float left = A_COLUMN, top = A_ROW;
    const BleedRect plain = {left / 16.0f, top / 6.0f, (left + 1.0f) / 16.0f, (top + 1.0f) / 6.0f};
    Test_Check(Bleed_Shows(&opaque, &empty, plain, 32.4f, 32.4f), "cells side by side bleed under a filter");
    Bleed_Close(&opaque);
    Bleed_Close(&empty);

    Test_Check(Sys_BootFontSet(clear, SPRITE_W, SPRITE_H, full), "the atlas with clear neighbours is held");
    uint8_t *held = pixels_of(Sys_BootFontGet());
    Test_Check(Sys_BootFontSet(marked, SPRITE_W, SPRITE_H, full), "the atlas with opaque neighbours is held");
    a_shows_alone(Sys_BootFontGet(), Sys_BootFontGet()->rgba, held);
    free(held);
    Sys_BootFontRelease();
}

static void default_font_shows_no_neighbour(void) {
    static const float heights[] = {8.0f, 14.4f, 32.4f, 64.0f};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; ++i) {
        Test_Check(Sys_BootFontDefault(heights[i]), "the default font");
        const SysBootFont *font = Sys_BootFontNow();
        const BleedGrid grid = {.columns = 16, .rows = 6, .cell_w = font->cell_w, .cell_h = font->cell_h,
                                .gutter = font->gutter, .keep = A_CELL};
        uint8_t *marked = pixels_of(font), *clear = pixels_of(font);
        Bleed_FillOthers(marked, &grid, 255);
        Bleed_FillOthers(clear, &grid, 0);
        a_shows_alone(font, marked, clear);
        /* The glyphs themselves run into no gutter: with every cell cleared too, nothing is left. */
        const BleedGrid all = {.columns = 16, .rows = 6, .cell_w = font->cell_w, .cell_h = font->cell_h,
                               .gutter = font->gutter, .keep = UINT32_MAX};
        Bleed_FillOthers(clear, &all, 0);
        for (size_t at = 3; at < (size_t)font->width * font->height * 4u; at += 4)
            Test_Check(clear[at] == 0, "the gutters of the default font are clear");
        free(marked);
        free(clear);
        Sys_BootFontRelease();
    }
}

/* Every character of the default font has its ink inside its cell, with clear pixels around it. */
static void default_font_has_every_glyph(void) {
    static const float heights[] = {0.0f, 14.4f, 5000.0f};
    for (size_t i = 0; i < sizeof heights / sizeof *heights; ++i) {
        Sys_BootFontRelease();
        Test_Check(Sys_BootFontNow() == NULL, "no font is held at first");
        Test_Check(Sys_BootFontDefault(heights[i]), "the default font is made with no file");
        const SysBootFont *font = Sys_BootFontNow();
        Test_Check(font && font->smooth && font->letter_spacing == 0, "the default font sets the bar");
        for (unsigned g = 1; g < SYS_BOOT_FONT_COUNT - 1u; ++g) {
            Test_Check(font->widths[g] > 0 && font->ink_top[g] < font->ink_bottom[g], "a printable character has ink");
            Test_Check(font->ink_top[g] > 0 && font->ink_bottom[g] < font->cell_h, "the ink is whole from top to bottom");
            Test_Check(font->widths[g] < font->cell_w, "a cell is wider than its glyph");
            for (uint32_t y = 0; y < font->cell_h; ++y)
                for (uint32_t x = font->widths[g]; x < font->cell_w; ++x)
                    Test_Check(pixel_at(font, g, x, y)[3] == 0, "no ink runs into the next cell");
        }
        Test_Check(font->widths[0] > 0 && font->ink_top[0] >= font->ink_bottom[0], "a space moves on and has no ink");
    }
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(32.4f), "the default font at 1080 lines");
    const SysBootFont *font = Sys_BootFontNow();
    Test_Check(sys_boot_punctuation_rows(font, '.') == 0.0f && sys_boot_punctuation_rows(font, ',') == 0.0f &&
                   sys_boot_punctuation_rows(font, '-') == 0.0f,
               "the default font places its own punctuation");
    const int tall = font->ink_bottom['H' - 32] - font->ink_top['H' - 32];
    Test_Check(tall >= 31 && tall <= 34, "a capital is as tall as the text it sets");
}

/* A start that unpacks its first ROM: the default font sets every frame until the menu font is held, wherever the bar is, and
 * the menu font every frame after. No frame is without the whole of its text. */
static void the_font_changes_when_it_is_held(void) {
    const SysBootPlan plan = sys_boot_plan(true);
    for (int held_at = 0; held_at <= 100; held_at += 10) {
        Sys_BootFontRelease();
        Test_Check(Sys_BootFontDefault(32.4f), "the default font");
        const SysBootFont *before = Sys_BootFontNow();
        for (int percent = 0; percent <= 100; ++percent) {
            if (percent == held_at)
                Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "the font of the first pack");
            const SysBootFont *font = Sys_BootFontNow();
            Test_Check(font == (percent >= held_at ? Sys_BootFontGet() : before), "the change is at once");
            SysBootLog log;
            sys_boot_log(&plan, (float)percent / 100.0f, "NUS-NRWE-USA", &log);
            static SysBootScene scene;
            Test_Check(sys_boot_scene(font, 1920, 1080, &log, &scene) && scene.count == log.count && scene.count > 0,
                       "every frame has its text");
            for (uint32_t i = 0; i < log.count; ++i) {
                uint32_t letters = log.line[i].step == SYS_BOOT_STEP_RUNNING ? log.dots : 0;
                for (const char *c = log.line[i].name; *c; ++c)
                    letters += *c != ' ';
                Test_Check(scene.rows[i].name.count == letters &&
                               scene.rows[i].state.count == strlen(sys_boot_step_state(log.line[i].step)),
                           "no character is blank");
            }
        }
    }
}

static void one_font_sets_the_whole_bar(void) {
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(20.0f), "the default font");
    Test_Check(Sys_BootFontNow() && Sys_BootFontNow()->smooth, "with no menu font the default font stays");
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "the font of an installed pack");
    Test_Check(Sys_BootFontNow() == Sys_BootFontGet(), "an installed pack sets the bar from its first frame");
}

int main(void) {
    make_inputs();
    Sys_BootFontRelease();
    refused_inputs_hold_no_font();
    Test_Check(Sys_BootFontSet(atlas, ATLAS_W, ATLAS_H, widths), "a whole atlas is taken");
    check_font(Sys_BootFontGet());
    odd_sizes_keep_the_previous_font();
    const SysBootFont *held = Sys_BootFontGet();
    const uint32_t pitch = held->cell_w + 2u * held->gutter;
    Test_Check(Sys_BootFontSet(held->rgba, held->width, held->height, widths) && Sys_BootFontGet()->cell_w == pitch,
               "the held pixels can be set again, as an atlas of their own");
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontGet() == NULL, "release drops the font");
    Sys_BootFontRelease();
    default_font_has_every_glyph();
    Sys_BootFontRelease();
    menu_font_shows_no_neighbour();
    default_font_shows_no_neighbour();
    widths[2] = 5; /* every character the bar shows has ink from here on */
    widths[1] = 5;
    the_font_changes_when_it_is_held();
    one_font_sets_the_whole_bar();
    Sys_BootFontRelease();
    puts("sys_boot_font: ok");
    return 0;
}
