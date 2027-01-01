/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prepack screen (sys/sys_prepack.h) with no window: the same frame twice at odd sizes, the install screen left
 * aligned on its flat ground, the letter A alone among the glyphs that touch it in the font atlas, the sizes and text it
 * refuses, the hit areas of a very large frame and the calls with nothing to work on. */
#include "sys/sys_prepack.h"
#include "sys/sys_boot_bar.h"
#include "motech/font.h"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The atlas the glyphs are read from, the one of the font when it is null. */
static const uint8_t *stand_in;
const uint8_t *font_atlas(void) __asm__("__real_motech_font_atlas");
const uint8_t *fake_font_atlas(void) __asm__("__wrap_motech_font_atlas");
const uint8_t *fake_font_atlas(void) {
    return stand_in ? stand_in : font_atlas();
}

static const SysPrepackScreen screen = {
    .title = "Game data needed",
    .body = "Select your cartridge dump.\n\nIt is read once.",
    .detail = "/home/player/.local/share/monkeywars/roms",
    .primary = "Select ROM",
    .secondary = "Quit",
    .hint = "Enter or A to choose",
};

static void draws_the_same(uint32_t width, uint32_t height) {
    const size_t bytes = (size_t)width * height * 4u;
    uint8_t *first = malloc(bytes), *second = malloc(bytes);
    Test_Check(first && second, "frames");
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackFrame a, b;
    char error[128];
    Test_Check(Sys_PrepackRender(first, width, height, &screen, &input, &a, error, sizeof error), "the screen draws");
    Test_Check(Sys_PrepackRender(second, width, height, &screen, &input, &b, nullptr, 0), "with no error buffer too");
    Test_Check(memcmp(first, second, bytes) == 0, "the same input draws the same bytes");
    Test_Check(a.button_count == 2 && a.glyphs_drawn == a.glyphs_expected && a.glyphs_drawn > 0, "every glyph");
    free(first);
    free(second);
}

/* Every row of text and the button of the install screen start at the left margin, no row is set smaller than the
 * loading text and nothing runs into the button or past the right margin. A portrait window holds it as a landscape
 * one does. */
static void install_is_left_aligned(int w, int h, int margin) {
    static const SysPrepackScreen install = {
        .install = true,
        .title = "Turok: Rage Wars",
        .body = "Select your ROM file to install and play.",
        .list_title = "Supported versions",
        .detail = "NUS-NRWE-USA\nNUS-NRWP-EUR",
        .aside = "v1.1\nEurope",
        .primary = "Click to install Rage Wars",
    };
    uint8_t *rgba = malloc((size_t)w * (size_t)h * 4u);
    Test_Check(rgba != nullptr, "the frame");
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackFrame frame;
    char error[128];
    Test_Check(Sys_PrepackRender(rgba, (uint32_t)w, (uint32_t)h, &install, &input, &frame, error, sizeof error),
               "the install screen draws");
    const SysPrepackRect button = frame.button[0];
    Test_Check(frame.button_count == 1 && button.x == margin && frame.glyphs_drawn == frame.glyphs_expected,
               "one button at the margin and every glyph");
    Test_Check(button.x + button.w <= w - margin && button.y + button.h <= h, "the button is on the screen");
    for (int x = 0; x < w; ++x)
        Test_Check(rgba[((size_t)(button.y - 2) * (size_t)w + (size_t)x) * 4u] == 20, "no text runs into the button");
    /* Each run of inked pixel rows is one line: its leftmost ink, a descender or a dot aside, is at the margin. */
    int rows = 0, left = w, top = 0;
    const int capitals = (int)sys_boot_text_height((uint32_t)w, (uint32_t)h);
    for (int y = 0; y <= h; ++y) {
        int first = w;
        if (y < h && (y < button.y || y >= button.y + button.h))
            for (int x = w - 1; x >= 0; --x)
                if (rgba[((size_t)y * (size_t)w + (size_t)x) * 4u] > 120) {
                    Test_Check(x < w - margin + 2, "text stays inside the right margin");
                    first = x;
                }
        if (first < w) {
            top = left == w ? y : top;
            left = first < left ? first : left;
        } else if (left < w) {
            Test_Check(left >= margin - 2 && left < margin + 12, "a line starts at the margin");
            Test_Check(y - top >= capitals, "a line is as tall as the loading text");
            ++rows;
            left = w;
        }
    }
    Test_Check(rows >= 5, "one line each");
    Test_Check(rgba[0] == 20 && rgba[((size_t)w * (size_t)h - 1u) * 4u] == 20, "a flat ground with no ornament");
    free(rgba);
}

/* Reads the letter A at many sizes from the font atlas and from one whose every texel outside of the A is solid. The two
 * give the same coverage to the bit, in the middle of each pixel and on its edges. */
static void a_reads_no_neighbour(void) {
    enum { W = MOTECH_FONT_ATLAS_W, H = MOTECH_FONT_ATLAS_H };
    static uint8_t solid[W * H];
    MoTechFontGlyph a;
    Test_Check(motech_font_glyph('A', &a) == MOTECH_OK && a.w > 0 && a.h > 0, "the font has the letter A");
    memset(solid, 255, sizeof solid);
    for (size_t y = a.y; y < (size_t)a.y + a.h; ++y)
        memcpy(&solid[y * W + a.x], &font_atlas()[y * W + a.x], a.w);
    static const float sizes[] = {1.5f, 4.0f, 8.6f, 20.0f, 46.3f, 137.5f};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        MoTechFontQuad quad;
        size_t count = 0;
        const MoTechFontPen pen = {.size = sizes[i], .x = 3.3f, .baseline_y = 150.7f};
        Test_Check(motech_font_layout("A", pen, &quad, 1, &count) == MOTECH_OK && count == 1, "the letter lays out");
        const float range = motech_font_sdf_range(sizes[i]);
        const int columns = (int)ceilf((quad.x1 - quad.x0) * 2.0f), rows = (int)ceilf((quad.y1 - quad.y0) * 2.0f);
        float ink = 0.0f;
        for (int y = 0; y <= rows; ++y)
            for (int x = 0; x <= columns; ++x) {
                const float px = quad.x0 + (quad.x1 - quad.x0) * (float)x / (float)columns;
                const float py = quad.y0 + (quad.y1 - quad.y0) * (float)y / (float)rows;
                stand_in = nullptr;
                const float alone = Sys_PrepackGlyphCoverage(&quad, px, py, range);
                stand_in = solid;
                Test_Check(Sys_PrepackGlyphCoverage(&quad, px, py, range) == alone,
                           "the letter A reads its own texels alone");
                ink += alone;
            }
        Test_Check(ink > 0.0f, "the letter has ink");
    }
    stand_in = nullptr;
}

int main(void) {
    a_reads_no_neighbour();
    install_is_left_aligned(1920, 1080, 96);
    install_is_left_aligned(1080, 2400, 96);
    install_is_left_aligned(2400, 1080, 96);
    draws_the_same(1080, 2400);
    draws_the_same(2400, 1080);
    draws_the_same(1337, 777);
    draws_the_same(419, 1999);

    static uint8_t small[64 * 64 * 4];
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackFrame frame;
    char error[128];
    static const uint32_t refused[][2] = {{0, 0}, {63, 64}, {64, 63}, {32769, 64}, {64, 32769}, {UINT32_MAX, UINT32_MAX}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!Sys_PrepackRender(small, refused[i][0], refused[i][1], &screen, &input, &frame, error, sizeof error) &&
                       error[0],
                   "a size out of range is refused");
    SysPrepackScreen bad = screen;
    bad.notice = "bell \a";
    Test_Check(!Sys_PrepackRender(small, 64, 64, &bad, &input, &frame, error, sizeof error) && strstr(error, "0x07"),
               "a byte with no glyph is named");

    char out[4];
    Sys_PrepackAscii(out, sizeof out, nullptr);
    Test_Check(out[0] == '\0', "no text is empty text");
    Sys_PrepackAscii(out, 1, "abc");
    Test_Check(out[0] == '\0', "room for the end only");
    Sys_PrepackAscii(out, sizeof out, "\x80\t\nz");
    Test_Check(!strcmp(out, "? \n"), "bytes outside the font, tabs and line feeds");
    Sys_PrepackAscii(nullptr, 8, "x");

    /* The hit areas of a 20000x10984 frame. */
    const SysPrepackFrame large = {.button = {{8000, 9000, 1900, 640}, {10100, 9000, 1900, 640}}, .button_count = 2};
    Test_Check(Sys_PrepackHit(&large, 8000.0f, 9000.0f) == 0 && Sys_PrepackHit(&large, 11999.0f, 9639.0f) == 1 &&
                   Sys_PrepackHit(&large, 9900.0f, 9000.0f) == -1 && Sys_PrepackHit(&large, 19999.0f, 10983.0f) == -1,
               "inside, the far corner, the gap and the frame corner");
    Test_Check(Sys_PrepackHit(nullptr, 1.0f, 1.0f) == -1, "no frame has no button");
    SysPrepackInput state = {.focus = 0, .hover = -1};
    SDL_Event event = {0};
    event.type = SDL_EVENT_QUIT;
    Test_Check(Sys_PrepackEvent(nullptr, &large, &state, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   Sys_PrepackEvent(&event, nullptr, &state, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   Sys_PrepackEvent(&event, &large, nullptr, 1.0f, 1.0f) == SYS_PREPACK_NONE,
               "an event with nothing to act on does nothing");
    Test_Check(Sys_PrepackShow(nullptr) == SYS_PREPACK_NONE, "no screen shows nothing");
    return 0;
}
