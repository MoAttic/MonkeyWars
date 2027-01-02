/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the in-match HUD pass (renderer/r_hud.h) on a fake platform: the pass contract, the pass order around
 * a depth clear, and fractional glyph advances for the digits of a number at every scale.
 */
#include "renderer/r_font.h"
#include "renderer/r_glyph.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/** The HUD view of the test frame, a viewport that does not start at the origin. */
static const R_Viewport k_view = {10.0f, 20.0f, 320.0f, 180.0f, 0.0f, 1.0f, true};

/**
 * Fake platform: reports a fixed render size.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return Always true.
 */
static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = 640;
    *height = 360;
    return true;
}

/**
 * Fake platform: sets the render size.
 * @param width Requested width.
 * @param height Requested height.
 * @return Always true.
 */
static bool fake_set_render_size(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    return true;
}

/**
 * Fake platform: accepts a texture upload.
 * @param resources Texture table.
 * @param keep Textures kept.
 * @return Always true.
 */
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

/**
 * Fake platform: accepts a valid list.
 * @param commands List drawn.
 * @return True when the list is valid.
 */
static bool fake_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

/**
 * Fake platform: accepts a present.
 * @return Always true.
 */
static bool fake_present(void) {
    return true;
}

/**
 * Fake platform: no readback.
 * @param rgb Unused.
 * @param width Unused.
 * @param height Unused.
 * @return Always false.
 */
static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

/**
 * Fake platform: frees nothing.
 * @param rgb Unused.
 */
static void fake_free_capture(unsigned char *rgb) {
    (void)rgb;
}

/**
 * Remembers an eight by two glyph for each digit so text of digits can be laid out.
 */
static void remember_digits(void) {
    static const uint8_t texels[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    for (unsigned code = '0'; code <= '9'; ++code)
        R_FontRemember(0, code, texels, 8, 2);
}

/**
 * Checks that digits of one number sit one fractional advance apart and keep one width at every scale.
 */
static void layout_checks(void) {
    static const float scales[] = {0.7f, 0.8333f, 1.0f, 1.1f, 1.3333f};
    static const char *const numbers[] = {"0123456789", "9876543210", "100", "5050"};
    for (size_t s = 0; s < sizeof scales / sizeof scales[0]; ++s)
        for (size_t n = 0; n < sizeof numbers / sizeof numbers[0]; ++n) {
            MoTechGlyphPlace places[16];
            size_t count = 0;
            const float x = 17.37f, y = 4.11f;
            Test_Check(R_FontLayout(0, numbers[n], x, y, scales[s], places, 16, &count) == MOTECH_OK &&
                           count == strlen(numbers[n]),
                       "a glyph for every digit");
            for (size_t i = 0; i < count; ++i) {
                Test_Check(fabsf(places[i].x - (x + (float)i * R_GlyphAdvance(8, scales[s]))) < 1e-3f,
                           "the digit sits at the exact fractional pen");
                Test_Check(fabsf(places[i].w - 8.0f * scales[s]) < 1e-4f, "every digit keeps the cell width");
            }
        }
    size_t count = 0;
    MoTechGlyphPlace one[1];
    Test_Check(R_FontLayout(0, "Z", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_NOT_FOUND,
               "a glyph the game never drew is refused");
    Test_Check(R_FontLayout(0, "\xC3\x28", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_INVALID,
               "bad UTF-8 is refused");
    Test_Check(R_FontLayout(0, "12", 0.0f, 0.0f, 1.0f, one, 1, &count) == MOTECH_ERR_INVALID,
               "too small a capacity is refused");
    Test_Check(R_FontLayout(0, "1 2", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_OK && count == 2,
               "a space draws nothing and moves the pen");
    static const uint8_t texels[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    const char *const word = "EXPANSION";
    for (size_t i = 0; word[i]; ++i)
        R_FontRemember(0, (unsigned char)word[i], texels, 8, 2);
    R_FontRemember(0, 'L', texels, 8, 2);
    R_FontRemember(0, 'T', texels, 8, 2);
    MoTechGlyphPlace places[16];
    const float cell = R_GlyphAdvance(8, 1.0f);
    Test_Check(R_FontLayout(0, "IO", 0.0f, 0.0f, 1.0f, places, 16, &count) == MOTECH_OK && count == 2 &&
                   fabsf(places[1].x - 0.5f * cell) < 1e-4f && fabsf(places[0].w - cell) < 1e-4f,
               "narrow I advances half a cell while keeping its glyph width");
    Test_Check(R_FontLayout(0, "ALT", 0.0f, 0.0f, 1.0f, places, 16, &count) == MOTECH_OK && count == 3 &&
                   fabsf(places[1].x - cell) < 1e-4f && fabsf(places[2].x - 1.7f * cell) < 1e-4f,
               "L before T tightens to 0.7 cell advance");
    Test_Check(R_FontLayout(0, "AT", 0.0f, 0.0f, 1.0f, places, 16, &count) == MOTECH_OK && count == 2 &&
                   fabsf(places[1].x - 0.8f * cell) < 1e-4f,
               "A before T tightens to 0.8 cell advance");
    /* Asymmetric X/Y scale keeps independent width and height, and cell width controls pen advance. */
    Test_Check(R_FontLayoutXY(0, "AT", 10.0f, 20.0f, 0.8f, 0.5f, places, 16, &count) == MOTECH_OK && count == 2 &&
                   fabsf(places[0].w - 8.0f * 0.8f) < 1e-4f && fabsf(places[0].h - 2.0f * 0.5f) < 1e-4f &&
                   fabsf(places[1].x - (10.0f + 0.8f * 8.0f * 0.8f)) < 1e-4f,
               "asymmetric XY scale keeps independent width and height");
    Test_Check(R_FontLayoutXY(0, "AT", 0.0f, 0.0f, 0.8f, 0.0f, places, 16, &count) == MOTECH_ERR_INVALID,
               "non-positive scale_y is refused");
    R_FontRememberCell(1, 'H', texels, 8, 2, 6);
    R_FontRememberCell(1, 'O', texels, 8, 2, 6);
    Test_Check(R_FontLayoutXY(1, "HO", 0.0f, 0.0f, 1.0f, 0.5f, places, 16, &count) == MOTECH_OK && count == 2 &&
                   fabsf(places[0].w - 8.0f) < 1e-4f && fabsf(places[0].h - 1.0f) < 1e-4f &&
                   fabsf(places[1].x - 6.0f) < 1e-4f,
               "remembered cell width drives pen advance independently of tile width");
}

/**
 * Runs the pass checks: contract refusals, pass order around a depth clear, and the exact text quads.
 */
static void pass_checks(void) {
    const uint8_t red[4] = {255, 0, 0, 255};
    Test_Check(R_HudFill(0, 0, 1, 1, red) == MOTECH_ERR_CONTRACT, "a fill outside a pass is refused");
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT, "end outside a pass is refused");
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK, "a frame begins");
    Test_Check(R_HudBegin(-1, &k_view) == MOTECH_ERR_INVALID, "a negative player is refused");
    Test_Check(R_HudBegin(0, NULL) == MOTECH_ERR_INVALID, "no view is refused");
    Test_Check(R_HudBegin(0, &k_view) == MOTECH_OK, "a pass opens");
    Test_Check(R_HudBegin(1, &k_view) == MOTECH_ERR_CONTRACT, "a second open is refused");
    Test_Check(R_HudFill(0, 0, 100, 50, red) == MOTECH_OK, "a fill");
    R_FontLanguageSet(0);
    const float scale = 0.8333f;
    Test_Check(R_HudText("1234", 5.37f, 6.0f, scale, red) == MOTECH_OK, "digit text");
    Test_Check(R_HudText("12Z", 5.0f, 6.0f, scale, red) == MOTECH_ERR_NOT_FOUND, "text with a missing glyph is refused");
    Test_Check(R_HudDepthClear() == MOTECH_OK, "a depth clear");
    Test_Check(R_HudFill(0, 0, 10, 10, red) == MOTECH_OK, "a fill after the clear");
    Test_Check(R_HudEnd() == MOTECH_OK, "the pass ends");

    R_FramePacket packet;
    memset(&packet, 0, sizeof packet);
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Test_Check(packet.list.pass_count == 3, "a fill and text pass, a depth clear pass, and the pass after it");
    if (packet.list.pass_count == 3) {
        const R_Pass *first = &packet.list.passes[0];
        Test_Check(first->has_mesh && first->mesh.vertex_count == 4 + 4 * 4, "one fill quad and four digit quads");
        Test_Check(first->viewport.x == k_view.x && first->viewport.width == k_view.width, "the pass takes the view");
        Test_Check(first->scissor.enabled && first->scissor.width == 320, "the view clips the pass");
        for (size_t i = 0; first->has_mesh && first->mesh.vertex_count >= 20 && i < 4; ++i) {
            const R_Vertex *v = &first->mesh.vertices[4 + i * 4];
            const float left = (v[0].position[0] + 1.0f) * 0.5f * k_view.width;
            const float right = (v[1].position[0] + 1.0f) * 0.5f * k_view.width;
            Test_Check(fabsf(left - (5.37f + (float)i * 8.0f * scale)) < 5e-3f, "the quad starts at the exact pen");
            Test_Check(fabsf((right - left) - 8.0f * scale) < 5e-3f, "the quad keeps the cell width");
        }
        const R_Pass *clear = &packet.list.passes[1];
        Test_Check(!clear->has_mesh && ((unsigned)clear->clear_flags & (unsigned)R_CLEAR_DEPTH) != 0u, "the second pass clears depth only");
        Test_Check(packet.list.passes[2].has_mesh && packet.list.passes[2].mesh.vertex_count == 4,
                   "the last pass is the fill after the clear");
    }
    R_FramePacketFree(&packet);

    const R_Viewport repeat_view = {0.0f, 0.0f, 640.0f, 360.0f, 0.0f, 1.0f, true};
    const uint8_t repeat_rgba[4] = {10, 20, 30, 255};
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK, "the repeat player 0 frame opens");
    Test_Check(R_HudBegin(0, &repeat_view) == MOTECH_OK &&
                   R_HudFill(0.0f, 0.0f, 10.0f, 10.0f, repeat_rgba) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "first player 0 HUD segment closes");
    Test_Check(R_HudBegin(0, &repeat_view) == MOTECH_OK &&
                   R_HudFill(20.0f, 20.0f, 30.0f, 30.0f, repeat_rgba) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "second player 0 HUD segment in the same frame keeps the first alive");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1 &&
                   packet.list.passes[0].mesh.batch_count == 1 && packet.list.passes[0].mesh.vertex_count == 8,
               "both player 0 HUD segments survive to frame end, joined into one batch");
    R_FramePacketFree(&packet);

    /* Distinct textures drawn across separate HUD passes must keep their global registry handles. */
    static const uint8_t red_px[4] = {255, 0, 0, 255};
    static const uint8_t green_px[4] = {0, 255, 0, 255};
    static const uint8_t blue_px[4] = {0, 0, 255, 255};
    const R_TextureHandle t_red = R_RegisterTexture(1, 1, red_px);
    const R_TextureHandle t_green = R_RegisterTexture(1, 1, green_px);
    const R_TextureHandle t_blue = R_RegisterTexture(1, 1, blue_px);
    const R_Quad q = {0.0f, 0.0f, 16.0f, 16.0f, 0.0f, 0.0f, 1.0f, 1.0f};
    const uint8_t white[4] = {255, 255, 255, 255};
    Test_Check(t_red != R_TEXTURE_NONE && t_green != R_TEXTURE_NONE && t_blue != R_TEXTURE_NONE &&
                   t_red != t_blue && t_green != t_blue,
               "three distinct HUD test textures register");
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK, "multi-texture HUD frame opens");
    Test_Check(R_HudBegin(0, &repeat_view) == MOTECH_OK &&
                   R_HudImage(t_red, &q, white, R_BLEND_ALPHA) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "first pass draws red");
    Test_Check(R_HudBegin(0, &repeat_view) == MOTECH_OK &&
                   R_HudImage(t_blue, &q, white, R_BLEND_ALPHA) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "second pass draws blue");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1 &&
                   packet.list.passes[0].mesh.batch_count == 2,
               "two textures make two batches of one pass");
    if (packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count == 2) {
        const R_Mesh *mesh = &packet.list.passes[0].mesh;
        const uint32_t i0 = mesh->materials[0].texture_index;
        const uint32_t i1 = mesh->materials[1].texture_index;
        Test_Check(i0 == t_red && i0 < mesh->texture_count && mesh->textures[i0].rgba8[0] == 255 &&
                       mesh->textures[i0].rgba8[2] == 0,
                   "the first batch indexes the red texture globally");
        Test_Check(i1 == t_blue && i1 < mesh->texture_count && mesh->textures[i1].rgba8[0] == 0 &&
                       mesh->textures[i1].rgba8[2] == 255,
                   "the second batch indexes the blue texture globally");
    }
    R_FramePacketFree(&packet);

    /* A whole picture and a texture of the same handle differ in their filter, so they are two draw states. */
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK, "the picture frame opens");
    Test_Check(R_HudBegin(0, &repeat_view) == MOTECH_OK &&
                   R_HudImage(t_red, &q, white, R_BLEND_ALPHA) == MOTECH_OK &&
                   R_HudPicture(t_red, &q, white) == MOTECH_OK && R_HudPicture(t_red, &q, white) == MOTECH_OK &&
                   R_HudPicture(R_TEXTURE_NONE, &q, white) == MOTECH_ERR_INVALID && R_HudEnd() == MOTECH_OK,
               "an image and two pictures of one texture draw, a picture with no texture is refused");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1 &&
                   packet.list.passes[0].mesh.batch_count == 2 && packet.list.passes[0].draw_state_count == 2,
               "the two pictures join and stay apart from the image");
    if (packet.list.pass_count == 1 && packet.list.passes[0].draw_state_count == 2) {
        const R_Pass *pass = &packet.list.passes[0];
        Test_Check(pass->draw_states[0].sampler.filter == R_FILTER_LINEAR &&
                       pass->draw_states[1].sampler.filter == R_FILTER_PICTURE &&
                       R_ValidateDrawState(&pass->draw_states[1]),
                   "the image takes the player's filter and the picture its own");
    }
    R_FramePacketFree(&packet);
}

/**
 * Huge, odd and tall views: a quad over the whole view reaches both clip corners exactly, and input that would leave the
 * range of a float is refused with nothing drawn.
 */
static void size_and_refusal_checks(void) {
    static const float sizes[][2] = {{20000.0f, 10984.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}};
    const uint8_t red[4] = {255, 0, 0, 255};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const R_Viewport view = {0.0f, 0.0f, sizes[i][0], sizes[i][1], 0.0f, 1.0f, true};
        R_FramePacket packet = {0};
        Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK, "the view opens");
        Test_Check(R_HudFill(0.0f, 0.0f, sizes[i][0], sizes[i][1], red) == MOTECH_OK, "a fill of the whole view");
        Test_Check(R_HudFill(NAN, 0.0f, 1.0f, 1.0f, red) == MOTECH_ERR_INVALID, "a NaN edge is refused");
        Test_Check(R_HudText("12", 0.0f, 0.0f, 3.0e38f, red) == MOTECH_ERR_INVALID,
                   "a scale that overflows a float is refused");
        Test_Check(R_HudText("12", INFINITY, 0.0f, 1.0f, red) == MOTECH_ERR_INVALID, "an infinite origin is refused");
        Test_Check(R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK, "the view closes");
        Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.vertex_count == 4,
                   "only the fill was drawn");
        const R_Vertex *v = packet.list.passes[0].mesh.vertices;
        Test_Check(v[0].position[0] == -1.0f && v[0].position[1] == 1.0f && v[2].position[0] == 1.0f &&
                       v[2].position[1] == -1.0f,
                   "the fill reaches both corners of clip space");
        R_FramePacketFree(&packet);
    }
    const R_Viewport tiny = {0.0f, 0.0f, 1.0e-40f, 1.0f, 0.0f, 1.0f, true};
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &tiny) == MOTECH_OK, "a sliver view opens");
    Test_Check(R_HudFill(0.0f, 0.0f, 10.0f, 10.0f, red) == MOTECH_ERR_INVALID,
               "a quad past the range of the view is refused");
    R_FramePacket packet = {0};
    Test_Check(R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 0,
               "an empty pass draws nothing");
    R_FramePacketFree(&packet);
}

/**
 * Binds the fake platform and runs every HUD check.
 * @return 0 when every check passed.
 */
int main(void) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    remember_digits();
    layout_checks();
    pass_checks();
    size_and_refusal_checks();
    R_PluginShutdown();
    puts("hud text ok");
    return 0;
}
