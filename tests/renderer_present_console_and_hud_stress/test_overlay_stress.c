/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile inputs for the 2D overlay units: HUD pass open, close, abandon and reset churn,
 * the font cache and the glyph textures over a registry clear, and hostile UTF-8.
 */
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
    MoTechGlyphPlace *places = malloc((size_t)LONG * sizeof *places);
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

static void missing_glyphs(void) {
    R_FontClear();
    char out[64] = "keep";
    Test_Check(R_FontMissingGlyphs(99, out, 0) == 0u && strcmp(out, "keep") == 0 &&
                   R_FontMissingGlyphs(99, NULL, 8) == 0u,
               "no room writes nothing");
    Test_Check(R_FontMissingGlyphs(99, out, 1) == 0u && out[0] == '\0', "room for the end only");
    Test_Check(R_FontMissingGlyphs(99, out, 8) == 7u && strcmp(out, "0123456") == 0,
               "the list truncates");
    Test_Check(R_FontMissingGlyphs(99, out, sizeof out) == 36u &&
                   strcmp(out, "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ") == 0,
               "a cold cache lacks every digit and capital");
    remember_font(99);
    Test_Check(R_FontMissingGlyphs(99, out, sizeof out) == 0u && out[0] == '\0',
               "a warm cache lacks none");
    Test_Check(R_FontMissingGlyphs(98, out, sizeof out) == 36u, "the cache is per language");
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
    missing_glyphs();
    R_PluginShutdown();
    R_RegistryClear();
    puts("renderer overlay stress ok");
    return 0;
}
