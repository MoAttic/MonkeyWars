/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The HUD of one to four players on odd targets: split text takes one scale for both axes, a tile
 * keeps square pixels, and the contain frame stays inside the target. */
#include "../test_text.h"
#include "COMMON/HUD_FIT.H"
#include "COMMON/HUD_REFERENCE.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "det.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

/* The panel of a player: the whole target, halves stacked, or quarters. */
static R_Viewport panel(uint32_t w, uint32_t h, int players, int player) {
    const float width = players > 2 ? (float)w * 0.5f : (float)w;
    const float height = players > 1 ? (float)h * 0.5f : (float)h;
    const int column = player % 2, row = player / 2;
    const float x = players > 2 ? (float)column * width : 0.0f;
    const float y = players > 2 ? (float)row * height : (float)player * height;
    return (R_Viewport){x, y, width, height, 0.0f, 1.0f, true};
}

static void fit_checks(Det_Digest *d, uint32_t w, uint32_t h) {
    HudFitFrame frame;
    memset(&frame, Det_Poison(), sizeof frame);
    Test_Check(Hud_FitContain(w, h, HUD_REF_W, HUD_REF_H, &frame), "the target has a frame");
    Test_Check(frame.x >= 0.0f && frame.y >= 0.0f &&
                   frame.x + frame.width <= (float)w * 1.000001f &&
                   frame.y + frame.height <= (float)h * 1.000001f,
               "the frame stays inside the target");
    float sx, sy;
    Hud_FitScale(&frame, HUD_REF_W, HUD_REF_H, &sx, &sy);
    Test_Check(fabsf(Hud_FitSquareWidth(sx, sy) - 1.0f) < 1e-4f,
               "the contain frame has square pixels");
    const float values[] = {frame.x, frame.y, frame.width, frame.height, sx, sy};
    Det_Floats(d, values, sizeof values / sizeof *values);
}

static void split_frame(Det_Digest *d, uint32_t w, uint32_t h, int players, int variant) {
    R_FramePacket packet;
    memset(&packet, 0, sizeof packet);
    Test_Check(R_FrameBegin(w, h) == MOTECH_OK, "the frame opens");
    for (int player = 0; player < players; ++player) {
        const R_Viewport view = panel(w, h, players, player);
        const float sx = view.width / (float)HUD_REF_W, sy = view.height / (float)HUD_REF_H;
        const float uniform = SplitText_Uniform(sx, sy);
        Test_Check(uniform <= sx && uniform <= sy && (uniform == sx || uniform == sy),
                   "text takes the narrow axis");
        const float square = Hud_FitSquareWidth(sx, sy);
        const float tile_w = 13.0f * square * sx, tile_h = 16.0f * sy;
        Test_Check(fabsf(tile_w / tile_h - 13.0f / 16.0f) < 1e-4f,
                   "a tile keeps its authored pixel aspect");
        Det_F32(d, uniform);
        Det_F32(d, square);

        const uint8_t color[4] = {200, (uint8_t)(10 * player), (uint8_t)variant, 255};
        const uint8_t black[4] = {0, 0, 0, 128};
        char text[32];
        Test_Text(text, sizeof text, "AT ALT %d%d0", player + 1, variant);
        Test_Check(R_HudBegin(player, &view) == MOTECH_OK, "the panel opens");
        Test_Check(R_HudFill(4.0f * sx, 4.0f * sy, 4.0f * sx + tile_w, 4.0f * sy + tile_h, color) ==
                       MOTECH_OK,
                   "a tile draws");
        Test_Check(R_HudText(text, 8.0f * sx, 24.0f * sy, uniform, color) == MOTECH_OK &&
                       R_HudText(text, 8.0f * sx, 40.0f * sy, uniform, black) == MOTECH_OK,
                   "text draws");
        Test_Check(R_HudTextXY("", 0.0f, 0.0f, 1.0f, 1.0f, color) == MOTECH_OK,
                   "empty text draws nothing");
        Test_Check(R_HudText("A\nB", 0.0f, 0.0f, 1.0f, color) == MOTECH_ERR_NOT_FOUND,
                   "a newline is refused");
        Test_Check(R_HudDepthClear() == MOTECH_OK, "the depth clears");
        const R_Quad quad = {view.width - tile_w,
                             view.height - tile_h,
                             view.width,
                             view.height,
                             0.0f,
                             0.0f,
                             1.0f,
                             1.0f};
        const uint8_t rgba[4] = {255, 0, 0, 255};
        const R_TextureHandle texture = R_RegisterTexture(1, 1, rgba);
        Test_Check(R_HudImage(texture, &quad, color, R_BLEND_ALPHA) == MOTECH_OK, "an image draws");
        Test_Check(R_HudEnd() == MOTECH_OK, "the panel closes");
    }
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    /* Each panel is a pass of quads, a depth clear and a pass after it. */
    Test_Check(packet.list.pass_count == (size_t)players * 3u, "every panel keeps its own passes");
    Det_Packet(d, &packet);
    R_FramePacketFree(&packet);
}

void Det_HudScenario(Det_Digest *d, int variant) {
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    Det_PlatformBind();
    for (int cycle = 0; cycle < 2; ++cycle) {
        Det_RememberRomGlyphs(0, 8 + variant, 10);
        R_FontLanguageSet(0);
        for (size_t s = 0; s < sizeof sizes / sizeof *sizes; ++s) {
            fit_checks(d, sizes[s][0], sizes[s][1]);
            for (int players = 1; players <= 4; ++players)
                split_frame(d, sizes[s][0], sizes[s][1], players, variant);
        }
        R_RegistryClear();
        R_FontClear();
    }
    R_PluginShutdown();
}
