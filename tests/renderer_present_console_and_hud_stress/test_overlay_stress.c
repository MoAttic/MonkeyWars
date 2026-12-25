/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile inputs for the 2D overlay units: HUD pass open, close, abandon and reset churn,
 * the font cache and the glyph textures over a registry clear, hostile UTF-8, and the console with
 * empty, overlong and deep text.
 */
#include "renderer/r_console.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "stress_platform.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { TARGET_W = 1337, TARGET_H = 777 };

static const uint8_t k_white_rgba[4] = {255, 255, 255, 255};
static const R_Viewport k_full = {0.0f, 0.0f, (float)TARGET_W, (float)TARGET_H, 0.0f, 1.0f, true};

static void remember_font(int language) {
    uint8_t texels[32];
    memset(texels, 0xff, sizeof texels);
    for (unsigned code = '0'; code <= '9'; ++code)
        R_FontRemember(language, code, texels, 8, 8);
    for (unsigned code = 'A'; code <= 'Z'; ++code)
        R_FontRemember(language, code, texels, 8, 8);
}

static void frame_open(void) {
    Test_Check(R_FrameBegin(TARGET_W, TARGET_H) == MOTECH_OK, "a frame opens");
}

static size_t frame_vertices(const R_FramePacket *packet) {
    size_t total = 0;
    for (size_t i = 0; i < packet->list.pass_count; ++i)
        total += packet->list.passes[i].has_mesh ? packet->list.passes[i].mesh.vertex_count : 0u;
    return total;
}

static size_t frame_close_count(void) {
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    const size_t total = frame_vertices(&packet);
    R_FramePacketFree(&packet);
    return total;
}

static void hud_contract(void) {
    const float nan_value = NAN;
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT && R_HudDepthClear() == MOTECH_ERR_CONTRACT &&
                   R_HudText("1", 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_ERR_CONTRACT,
               "calls without an open pass are refused");
    frame_open();
    const R_Viewport bad[] = {{nan_value, 0, 1, 1, 0, 1, true}, {0, INFINITY, 1, 1, 0, 1, true},
                              {0, 0, 0, 1, 0, 1, true},         {0, 0, 1, -1, 0, 1, true},
                              {0, 0, nan_value, 1, 0, 1, true}, {0, 0, INFINITY, 1, 0, 1, true},
                              {0, 0, 3.0e38f, 1, 0, 1, true},   {3.0e38f, 0, 1, 1, 0, 1, true}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(R_HudBegin(0, &bad[i]) == MOTECH_ERR_INVALID, "a hostile view is refused");
    Test_Check(R_HudBegin(INT_MIN, &k_full) == MOTECH_ERR_INVALID, "the lowest player is refused");
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT, "a refused open leaves no pass");
    Test_Check(R_HudBegin(INT_MAX, &k_full) == MOTECH_OK, "any player index from zero up opens");
    Test_Check(R_HudImage(R_TEXTURE_NONE, &(R_Quad){0, 0, 1, 1, 0, 0, 1, 1}, k_white_rgba,
                          R_BLEND_ALPHA) == MOTECH_ERR_INVALID,
               "an image without a texture is refused");
    Test_Check(R_HudImage(UINT32_MAX - 1u, &(R_Quad){0, 0, 1, 1, 0, 0, 1, 1}, k_white_rgba,
                          R_BLEND_ALPHA) == MOTECH_ERR_NOT_FOUND,
               "an unknown texture is refused");
    Test_Check(R_HudFill(0, 0, 1, 1, NULL) == MOTECH_ERR_INVALID,
               "a fill without a color is refused");
    Test_Check(R_HudText(NULL, 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_ERR_INVALID,
               "no text is refused");
    Test_Check(R_HudText("", 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_OK,
               "empty text draws nothing");
    Test_Check(R_HudText("1", 0.0f, 0.0f, 0.0f, k_white_rgba) == MOTECH_ERR_INVALID &&
                   R_HudText("1", 0.0f, 0.0f, -1.0f, k_white_rgba) == MOTECH_ERR_INVALID &&
                   R_HudText("1", 0.0f, NAN, 1.0f, k_white_rgba) == MOTECH_ERR_INVALID,
               "a hostile scale or origin is refused");
    Test_Check(R_HudEnd() == MOTECH_OK && frame_close_count() == 0u, "nothing refused was drawn");
}

static void hud_churn(void) {
    frame_open();
    for (int i = 0; i < 4000; ++i)
        Test_Check(R_HudBegin(i % 4, &k_full) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
                   "an empty pass opens and ends");
    Test_Check(frame_close_count() == 0u, "empty passes submit nothing");

    frame_open();
    for (int i = 0; i < 300; ++i) {
        Test_Check(R_HudBegin(i % 4, &k_full) == MOTECH_OK &&
                       R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
                   "a pass fills");
        Test_Check(R_HudBegin(0, &k_full) == MOTECH_ERR_CONTRACT, "a nested open is refused");
        Test_Check(R_HudDepthClear() == MOTECH_OK && R_HudDepthClear() == MOTECH_OK,
                   "depth clears twice in a row");
        Test_Check(R_HudEnd() == MOTECH_OK && R_HudEnd() == MOTECH_ERR_CONTRACT,
                   "a pass ends once");
    }
    Test_Check(frame_close_count() == (size_t)300 * 4, "every fill survives the churn");
}

static void hud_abandon(void) {
    /* A pass left open over a frame end is dropped with it, and the next frame starts free. */
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
               "a pass");
    Test_Check(frame_close_count() == 0u, "an abandoned pass is not in its frame");
    frame_open();
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT, "the abandoned pass is gone");
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
                   frame_close_count() == 4u,
               "a new pass draws only what it holds");

    /* With no frame the close is refused, and the HUD is free again. */
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
               "a pass");
    Test_Check(R_HudEnd() != MOTECH_OK && R_HudEnd() == MOTECH_ERR_CONTRACT,
               "an end without a frame closes it");
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
               "a pass");
    Test_Check(R_HudDepthClear() != MOTECH_OK && R_HudEnd() == MOTECH_ERR_CONTRACT,
               "a depth clear that cannot submit closes the pass");

    /* The platform goes away under an open pass. */
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
               "a pass");
    R_PluginShutdown();
    Test_Check(R_HudEnd() != MOTECH_OK, "the pass cannot be submitted after a shutdown");
    stress_bind();
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
                   frame_close_count() == 0u,
               "the HUD works again after a new bind");

    /* A view the HUD accepts but a pass refuses ends with an error and no draw. */
    const R_Viewport outside = {-5.0f, 0.0f, 100.0f, 100.0f, 0.0f, 1.0f, true};
    frame_open();
    Test_Check(R_HudBegin(0, &outside) == MOTECH_OK &&
                   R_HudFill(0, 0, 4, 4, k_white_rgba) == MOTECH_OK,
               "a pass");
    Test_Check(R_HudEnd() == MOTECH_ERR_INVALID && R_HudEnd() == MOTECH_ERR_CONTRACT,
               "the view is refused once");
    Test_Check(frame_close_count() == 0u, "the refused pass drew nothing");
}

static void draw_digits(void) {
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudText("0123456789", 1.0f, 1.0f, 1.0f, k_white_rgba) == MOTECH_OK &&
                   R_HudEnd() == MOTECH_OK,
               "digits draw");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1u &&
                   frame_vertices(&packet) == 40u,
               "ten glyph quads");
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    for (size_t i = 0; i < mesh->material_count; ++i)
        Test_Check(R_TextureFromHandle(mesh->materials[i].texture_index) != NULL,
                   "every glyph texture is registered");
    R_FramePacketFree(&packet);
}

static void font_and_glyph_cache(void) {
    R_FontClear();
    R_FontClear();
    Test_Check(R_FontCount() == 0u && !R_FontLookup(0, '0', NULL), "a cleared cache holds nothing");
    R_FontLanguageSet(0);
    remember_font(0);
    draw_digits();
    R_RegistryClear();
    draw_digits();
    Test_Check(R_RegistryTextureCount() >= 1u,
               "the glyph textures were made again after the registry clear");
    R_FontClear();
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudText("1", 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_ERR_NOT_FOUND &&
                   R_HudEnd() == MOTECH_OK,
               "a cleared font refuses text the HUD drew before");
    Test_Check(frame_close_count() == 0u, "refused text draws nothing");

    /* A registry clear under an open pass leaves quads that name textures no longer held. */
    remember_font(0);
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudText("12", 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_OK,
               "text in an open pass");
    R_RegistryClear();
    Test_Check(R_HudEnd() == MOTECH_ERR_INVALID, "the pass with dropped textures is refused");
    (void)frame_close_count();
}

static void font_growth(void) {
    R_FontClear();
    enum { COUNT = 5000 };
    uint8_t texel = 0x12;
    for (unsigned i = 0; i < COUNT; ++i)
        R_FontRememberCell((int)(i % 7u) - 3, i * 977u, &texel, 1, 1, (int)(i % 3u) - 1);
    Test_Check(R_FontCount() == COUNT, "the cache grows past every table size");
    texel = 0x34;
    for (unsigned i = 0; i < COUNT; ++i) {
        const int language = (int)(i % 7u) - 3;
        R_FontRemember(language, i * 977u, &texel, 1, 1);
        R_FontGlyph glyph;
        Test_Check(R_FontLookup(language, i * 977u, &glyph) && glyph.texels[0] == 0x12,
                   "the first copy stays");
    }
    R_FontRemember(0, UINT_MAX, &texel, 1, 1);
    R_FontRemember(INT_MIN, 0, &texel, 1, 1);
    Test_Check(R_FontLookup(0, UINT_MAX, NULL) && R_FontLookup(INT_MIN, 0, NULL),
               "extreme keys are kept");
    const size_t count = R_FontCount();
    R_FontRemember(1, 1, NULL, 1, 1);
    R_FontRemember(1, 1, &texel, 0, 1);
    R_FontRemember(1, 1, &texel, 1, -1);
    R_FontRemember(1, 1, &texel, INT_MIN, INT_MIN);
    Test_Check(R_FontCount() == count, "a glyph without pixels is not kept");
    R_FontClear();
}

static void text_layout(void) {
    R_FontClear();
    size_t n = 77;
    Test_Check(R_FontLayout(0, " ", 0, 0, 1.0f, NULL, 0, &n) == MOTECH_ERR_NOT_FOUND && n == 77u,
               "a space needs the digit zero");
    remember_font(0);
    const char *const bad[] = {"\x80",         "\xC0\xAF",         "\xC3",
                               "\xE0\x80\xAF", "\xED\xA0\x80",     "\xF0\x80\x80\xAF",
                               "\xF0\x9F",     "\xF4\x90\x80\x80", "\xF5\x80\x80\x80",
                               "\xFF",         "12\xE2\x82"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(R_FontLayout(0, bad[i], 0, 0, 1.0f, NULL, 0, &n) == MOTECH_ERR_INVALID &&
                       n == 77u,
                   "hostile UTF-8 is refused and writes no count");
    Test_Check(R_FontLayout(0, "\xF4\x8F\xBF\xBF", 0, 0, 1.0f, NULL, 0, &n) == MOTECH_ERR_NOT_FOUND,
               "the last scalar value is valid and was never drawn");
    Test_Check(R_FontLayout(0, "", 0, 0, 1.0f, NULL, 0, &n) == MOTECH_OK && n == 0u,
               "empty text has no glyph");
    Test_Check(R_FontLayout(0, "1", 0, 0, 1.0f, NULL, 0, NULL) == MOTECH_ERR_INVALID,
               "a count is needed");

    enum { LONG = 100000 };
    char *line = malloc(LONG + 1);
    R_FontPlace *places = malloc((size_t)LONG * sizeof *places);
    Test_Check(line && places, "memory for a long line");
    memset(line, '7', LONG);
    line[LONG] = '\0';
    Test_Check(R_FontLayout(0, line, 0, 0, 1.0f, places, LONG, &n) == MOTECH_OK && n == LONG &&
                   places[LONG - 1].x > places[LONG - 2].x,
               "an overlong line lays out and keeps advancing");
    Test_Check(R_FontLayout(0, line, 0, 0, 1.0f, places, LONG - 1, &n) == MOTECH_ERR_INVALID,
               "one place too few is refused");
    Test_Check(R_FontLayout(0, line, 0, 0, 1.0e36f, NULL, 0, &n) == MOTECH_ERR_INVALID,
               "a pen that leaves the range of a float is refused");
    line[20000] = '\0';
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_HudText(line, 0.0f, 0.0f, 1.0f, k_white_rgba) == MOTECH_OK &&
                   R_HudEnd() == MOTECH_OK,
               "a long line draws in one pass");
    Test_Check(frame_close_count() == (size_t)20000 * 4, "every glyph of the long line is drawn");
    free(line);
    free(places);
}

static void console_maths(void) {
    Test_Check(R_ConsoleEase(NAN) == 0.0f && R_ConsoleEase(-INFINITY) == 0.0f &&
                   R_ConsoleEase(INFINITY) == 1.0f,
               "a hostile slide position is held in range");
    Test_Check(R_ConsoleStep(NAN, true, 0.0) == 0.0f && R_ConsoleStep(0.5f, true, NAN) == 0.5f &&
                   R_ConsoleStep(0.5f, true, -1.0) == 0.5f &&
                   R_ConsoleStep(0.5f, true, (double)INFINITY) == 0.5f,
               "a hostile time step does not move the slide");
    Test_Check(R_ConsoleStep(0.0f, true, 1.0e300) == 1.0f &&
                   R_ConsoleStep(1.0f, false, 1.0e300) == 0.0f,
               "a huge time step finishes the slide");
    R_ConsoleLayout lay;
    const float bad[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!R_ConsoleBuildLayout(bad[i], 100.0f, 1.0f, &lay) &&
                       !R_ConsoleBuildLayout(100.0f, bad[i], 1.0f, &lay),
                   "a target without a size has no layout");
    Test_Check(!R_ConsoleBuildLayout(100.0f, 100.0f, 1.0f, NULL), "a layout needs somewhere to go");
    const float sizes[][2] = {
        {1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}, {1.0e-30f, 1.0e-30f}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        Test_Check(R_ConsoleBuildLayout(sizes[i][0], sizes[i][1], 1.0f, &lay) &&
                       lay.panel.y0 == 0.0f && lay.panel.y1 == sizes[i][1] * 0.5f &&
                       lay.panel.x1 == sizes[i][0],
                   "the open panel is the top half of the target");
        R_ConsoleText text;
        Test_Check(R_ConsoleTextMetrics(&lay, 8, 8, &text) && text.columns >= 0,
                   "the metrics never go negative");
        Test_Check(R_ConsoleTextMetrics(&lay, INT_MAX, INT_MAX, &text) && text.scale_y >= 0.0f,
                   "a huge cell scales");
        Test_Check(!R_ConsoleTextMetrics(&lay, 0, 8, &text) &&
                       !R_ConsoleTextMetrics(&lay, 8, -1, &text),
                   "no cell has no metrics");
        const R_ConsoleRect divider = R_ConsoleDivider(&lay);
        Test_Check(divider.y1 >= divider.y0 && isfinite(divider.x0) && isfinite(divider.x1),
                   "the divider is finite");
    }
    Test_Check(R_ConsoleBuildLayout(1.0e30f, 1.0f, 1.0f, &lay), "a very wide target has a layout");
    R_ConsoleText text;
    Test_Check(R_ConsoleTextMetrics(&lay, 8, 8, &text) && text.columns == INT_MAX,
               "the column count saturates");
    char out[8] = "keep";
    Test_Check(R_FontMissingGlyphs(99, out, 0) == 0u && strcmp(out, "keep") == 0 &&
                   R_FontMissingGlyphs(99, NULL, 8) == 0u,
               "no room writes nothing");
    Test_Check(R_FontMissingGlyphs(99, out, 1) == 0u && out[0] == '\0', "room for the end only");
    Test_Check(R_FontMissingGlyphs(99, out, sizeof out) == 7u && strcmp(out, "0123456") == 0,
               "the list truncates");
    for (unsigned code = 0; code < 256u; ++code) {
        const bool rom = R_ConsoleGlyphFromRom(code);
        const bool stroke = R_ConsoleStrokeRows(code) != NULL;
        const bool drawn = code >= 0x21u && code <= 0x5fu;
        Test_Check(!(rom && stroke) && (rom || stroke) == drawn,
                   "each console code has exactly one source");
    }
}

/* Draws one frame of the console and returns the vertices past the skin and the divider, four for
 * each glyph. */
static size_t console_glyphs(R_Console *console, double now) {
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK, "the console pass opens");
    Test_Check(R_ConsoleEmit(console, (float)TARGET_W, (float)TARGET_H, now) == MOTECH_OK,
               "the console draws");
    Test_Check(R_HudEnd() == MOTECH_OK, "the console pass ends");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the console frame ends");
    for (size_t p = 0; p < packet.list.pass_count; ++p) {
        const R_Mesh *mesh = &packet.list.passes[p].mesh;
        for (size_t i = 0; i < mesh->vertex_count; ++i)
            Test_Check(fabsf(mesh->vertices[i].position[0]) <= 1.0001f &&
                           fabsf(mesh->vertices[i].position[1]) <= 1.0001f,
                       "the open console stays on the target");
    }
    const size_t total = frame_vertices(&packet);
    R_FramePacketFree(&packet);
    Test_Check(total >= 28u && total % 4u == 0u, "the skin and divider are always there");
    return (total - 28u) / 4u;
}

static void console_frames(void) {
    R_FontClear();
    remember_font(0);
    R_Console *console = R_ConsoleOpen();
    Test_Check(console != NULL, "a console opens");
    Test_Check(R_ConsoleEmit(NULL, 1.0f, 1.0f, 0.0) == MOTECH_ERR_INVALID &&
                   R_ConsoleEmit(console, 0.0f, 1.0f, 0.0) == MOTECH_ERR_INVALID &&
                   R_ConsoleEmit(console, 1.0f, NAN, 0.0) == MOTECH_ERR_INVALID &&
                   R_ConsoleEmit(console, 1.0f, 1.0f, (double)NAN) == MOTECH_ERR_INVALID,
               "hostile emit arguments are refused");
    R_ConsoleSet(false, NULL);
    Test_Check(R_ConsoleEmit(console, 1.0f, 1.0f, 0.0) == MOTECH_OK && !R_ConsoleWanted(),
               "a closed console is idle");
    R_ConsoleSet(true, "");
    Test_Check(R_ConsoleEmit(console, (float)TARGET_W, (float)TARGET_H, 1.0) == MOTECH_ERR_CONTRACT,
               "an open console needs a HUD pass");

    Test_Check(console_glyphs(console, 2.0) == 0u, "empty text draws no glyph");
    const int columns = R_ConsoleColumns();
    Test_Check(columns > 0, "the frame reported its columns");
    R_ConsoleSet(true, NULL);
    Test_Check(console_glyphs(console, 3.0) == 0u, "no text keeps the last text");

    enum { LONG = 1048576 };
    char *text = malloc(LONG + 1);
    Test_Check(text != NULL, "memory for a long text");
    memset(text, 'a', LONG);
    text[LONG] = '\0';
    R_ConsoleSet(true, text);
    const size_t drawn = console_glyphs(console, 4.0);
    Test_Check(drawn + 1u >= (size_t)columns && drawn <= (size_t)columns,
               "an overlong line is cut, not wrapped");

    memset(text, '\n', LONG);
    text[LONG - 1] = 'A';
    R_ConsoleSet(true, text);
    Test_Check(console_glyphs(console, 5.0) == 0u, "text far below the last row is not drawn");

    size_t at = 0;
    for (int row = 0; row < 200; ++row) {
        text[at++] = 'A';
        text[at++] = '\n';
    }
    text[at] = '\0';
    R_ConsoleSet(true, text);
    Test_Check(console_glyphs(console, 6.0) == (size_t)R_CONSOLE_ROWS + 1u,
               "the output rows and the prompt draw");

    at = 0;
    for (int byte = 1; byte < 256; ++byte)
        if (byte != '\n' && (byte < 0x21 || byte > 0x7a || (byte > 0x5f && byte < 'a')))
            text[at++] = (char)byte;
    text[at] = '\0';
    R_ConsoleSet(true, text);
    Test_Check(console_glyphs(console, 7.0) == 0u, "control and high bytes leave blank columns");

    R_ConsoleSet(true, "!\"#$%&'()*+,-./:;<=>?@[\\]^_");
    Test_Check(console_glyphs(console, 8.0) == 27u, "every punctuation stroke draws");

    R_ConsoleSet(true, "ABC 123");
    Test_Check(console_glyphs(console, 9.0) == 6u, "a space has no glyph");
    R_RegistryClear();
    Test_Check(console_glyphs(console, 10.0) == 6u, "the console rebuilds after a registry clear");
    R_FontClear();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "a pass between frames");
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_ConsoleEmit(console, (float)TARGET_W, (float)TARGET_H, 11.0) == MOTECH_OK &&
                   R_HudEnd() == MOTECH_OK,
               "a cold font draws the skin alone");
    Test_Check(frame_close_count() == 24u, "six skin quads and no divider");
    char missing[64];
    Test_Check(R_ConsoleMissingGlyphs(3, missing, sizeof missing) == 36u && R_FontLanguage() == 3,
               "an open console asks for the whole ROM set");
    remember_font(3);
    Test_Check(R_ConsoleMissingGlyphs(3, missing, sizeof missing) == 0u,
               "a warm cache misses nothing");
    Test_Check(console_glyphs(console, 12.0) == 6u, "a language change rebuilds the glyphs");

    /* The clock running backwards does not move the slide, and a closed console slides away. */
    R_ConsoleSet(false, NULL);
    Test_Check(console_glyphs(console, 1.0) == 6u && R_ConsoleWanted(),
               "a backwards clock holds the panel");
    frame_open();
    Test_Check(R_HudBegin(0, &k_full) == MOTECH_OK &&
                   R_ConsoleEmit(console, (float)TARGET_W, (float)TARGET_H, 1.0e12) == MOTECH_OK &&
                   R_HudEnd() == MOTECH_OK,
               "a huge time step closes it");
    Test_Check(frame_close_count() == 0u && !R_ConsoleWanted(), "a closed console draws nothing");
    free(text);
    R_ConsoleClose(console);
    R_ConsoleClose(NULL);
    R_FontClear();
}

int main(void) {
    stress_bind();
    hud_contract();
    hud_churn();
    hud_abandon();
    font_and_glyph_cache();
    font_growth();
    text_layout();
    console_maths();
    console_frames();
    R_PluginShutdown();
    R_RegistryClear();
    puts("renderer overlay stress ok");
    return 0;
}
