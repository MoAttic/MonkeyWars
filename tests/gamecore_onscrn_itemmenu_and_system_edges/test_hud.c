/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The HUD layer and its layout headers at odd target sizes and with hostile numbers. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/HUD_FIT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_ANCHOR.H"
#include "PORT/HUD_COUNTER.H"
#include "test_edges.h"

extern int32_t g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;

static const struct {
    uint32_t w, h;
} k_sizes[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
enum { SIZES = sizeof k_sizes / sizeof k_sizes[0] };

static int close_to(float a, float b) {
    return fabsf(a - b) <= 0.001f * (1.0f + fabsf(b));
}

static void contain_fit(void) {
    HudFitFrame f;
    const uint32_t extremes[] = {1, 3, 1337, 20000, UINT32_MAX};
    const size_t n = sizeof extremes / sizeof extremes[0];
    Test_Check(!Hud_FitContain(0, 1, 1, 1, &f) && !Hud_FitContain(1, 0, 1, 1, &f),
               "an empty target has no frame");
    Test_Check(!Hud_FitContain(1, 1, 0, 1, &f) && !Hud_FitContain(1, 1, 1, 0, &f),
               "an empty picture has no frame");
    Test_Check(!Hud_FitContain(1, 1, 1, 1, NULL), "a missing out is refused");
    for (size_t a = 0; a < n; ++a) {
        for (size_t b = 0; b < n; ++b) {
            for (size_t c = 0; c < n; ++c) {
                const float tw = (float)extremes[a], th = (float)extremes[b];
                Test_Check(Hud_FitContain(extremes[a], extremes[b], extremes[c], 3, &f),
                           "a contain frame solves");
                Test_Check(f.x >= 0 && f.y >= 0 && f.width >= 0 && f.height >= 0 &&
                               f.width <= tw * 1.0001f && f.height <= th * 1.0001f,
                           "the contain frame stays inside the target");
                Test_Check(isfinite(f.x) && isfinite(f.y) && isfinite(f.width) &&
                               isfinite(f.height),
                           "the contain frame is finite");
            }
        }
    }
    Test_Check(Hud_FitSquareWidth(0.0f, 5.0f) == 1.0f && Hud_FitSquareWidth(-2.0f, 5.0f) == 1.0f &&
                   Hud_FitSquareWidth(NAN, 5.0f) == 1.0f,
               "a scale that is not above zero gives a square factor of one");
    Test_Check(Hud_FitSquareWidth(INFINITY, 5.0f) == 0.0f,
               "an infinite horizontal scale gives zero");
}

static void layout_at_sizes(void) {
    for (size_t i = 0; i < SIZES; ++i) {
        const float w = (float)k_sizes[i].w, h = (float)k_sizes[i].h;
        const float square = Hud_FitSquareWidth(w / 480.0f, h / 360.0f);
        for (int views = 1; views <= 4; ++views) {
            const float share = views == 1 ? 1.0f : 0.5f;
            const HudCounterView view = {0, 0, 480 * share, 360 * share, 480, 360, square};
            const HudAmmoMetrics metrics = {10, 32, 8, 6, 4};
            const HudAmmoPlace ammo = Hud_AmmoPlace(&view, &metrics, 120, -46);
            const HudScorePlace score = Hud_ScorePlace(&view, -40, 20);
            const HudScorePlace clock = Hud_ClockPlace(&view, views);
            const HudSpritePlace centre = Hud_CentredSprite(&view, 640, 480, 0, 0, 64, 64, 1);
            const HudSpritePlace corner = Hud_CornerSprite(&view, -32);
            Test_Check(isfinite(ammo.iconX) && isfinite(ammo.numberY) && isfinite(score.x) &&
                           isfinite(clock.y) && isfinite(centre.x) && isfinite(corner.y),
                       "every counter place is finite at odd sizes");
            Test_Check(close_to(ammo.scale, share) && close_to(clock.across, share * square),
                       "the counter scale follows the view share only");
            Test_Check(close_to(clock.x, 240.0f), "the clock stays on the middle column");
            Test_Check(close_to(centre.x + 32.0f * centre.scaleX * square, view.width * 0.5f),
                       "a sprite at the middle is centred");
        }
        Test_Check(Hud_LineLimit(480, 480, square) == 436.0f,
                   "a full screen keeps the cartridge line limit");
        Test_Check(close_to(Hud_LineLimit(480, 240, square) * square, 218.0f),
                   "a panel keeps its share of the line");
    }
    Test_Check(Hud_KillNameLeft(100, 0, 0, 1) == 88.0f,
               "an empty kill name ends beside the counter");
    Test_Check(Hud_CounterLeft(5, -5, 1, 1) == 0.0f, "a negative offset moves a counter left");
}

static void frames_at_sizes(void) {
    for (size_t i = 0; i < SIZES; ++i) {
        const float w = (float)k_sizes[i].w, h = (float)k_sizes[i].h;
        uint32_t tw = 0, th = 0;
        Test_Frame(k_sizes[i].w, k_sizes[i].h);
        Hud_TargetSize(&tw, &th);
        Hud_TargetSize(NULL, NULL);
        Test_Check(tw == k_sizes[i].w && th == k_sizes[i].h, "the frame reports its target size");
        Test_Check(close_to(Hud_TargetX(480), w) && close_to(Hud_TargetY(360), h),
                   "the reference fills the target");
        const float unit = Hud_FitUnit(w / 480.0f, h / 360.0f, 480, 360);
        Test_Check(close_to(Hud_TextAspectScale(), unit / (w / 480.0f)),
                   "the square factor follows the art");
        Test_Check(Hud_PanelWidth() == 480.0f, "the full pass is the reference wide");

        Hud_Fill(-1e30f, -INFINITY, 480, 360, 1, 2, 3, 4);
        Test_Check(g_record.fills == 1 && g_record.fill[0] == 0 && g_record.fill[1] == 0 &&
                       close_to(g_record.fill[2], w) && close_to(g_record.fill[3], h),
                   "a fill past the top left is cut at zero");

        Hud_FitBegin(320, 240);
        const float fw = Hud_TargetX(480) - Hud_TargetX(0), fh = Hud_TargetY(360) - Hud_TargetY(0);
        Test_Check(close_to(fw / fh, 4.0f / 3.0f),
                   "the contain frame keeps the aspect of the picture");
        Test_Check(Hud_TargetX(0) >= -0.01f && Hud_TargetX(480) <= w * 1.001f,
                   "the contain frame is on screen");
        CHECK_FATAL(Hud_FitBegin(320, 240), "a contain frame cannot nest");
        Hud_FitEnd();
        Test_Check(close_to(Hud_TargetX(480), w),
                   "closing the contain frame restores the full scale");
        CHECK_FATAL(Hud_FitEnd(), "a contain frame closes once");
        CHECK_FATAL(Hud_FitBegin(0, 240), "an empty picture has no contain frame");

        Hud_PanelBegin(4, 3, 240, 180, 240, 180);
        Test_Check(Hud_PanelWidth() == 240.0f, "a panel pass is the panel wide");
        Hud_Fill(0, 0, 240, 180, 1, 1, 1, 255);
        Test_Check(close_to(g_record.fill[0], -w * 0.5f) && close_to(g_record.fill[2], 0.0f),
                   "a panel fill is measured from the left edge of the panel");
        Hud_Flush();
        Test_Check(Hud_PanelWidth() == 240.0f, "a flush keeps the open panel");
        Hud_PanelEnd(4);
        Test_FrameEnd();
    }
}

/* A pane taller than its art: a fill and a projected row follow the picture, a gauge fill follows the art, and the art
 * stands on the rows its element names. */
static void tall_panes(void) {
    static const struct {
        uint32_t w, h;
        int views;
        float left, top, width, height;
    } panes[] = {{895, 1732, 1, 0, 0, 480, 360},     {895, 1732, 2, 240, 0, 240, 357},
                 {419, 1999, 4, 240, 178.5f, 240, 178.5f}, {1080, 2340, 4, 0, 178.5f, 240, 178.5f}};
    for (size_t i = 0; i < sizeof panes / sizeof panes[0]; ++i) {
        const float sy = (float)panes[i].h / 360.0f, unit = (float)panes[i].w / 480.0f;
        const float rows = panes[i].height * sy, spare = panes[i].height * (sy - unit);
        const float x = panes[i].left, y = panes[i].top, bottom = panes[i].top + panes[i].height;
        const int anchors[3] = {HUD_ANCHOR_TOP, HUD_ANCHOR_CENTRE, HUD_ANCHOR_BOTTOM};
        Test_Frame(panes[i].w, panes[i].h);
        Hud_PanelBegin(panes[i].views, 0, x, y, panes[i].width, panes[i].height);

        Hud_Fill(x, bottom - 1, x + 10, bottom, 0, 0, 0, 255);
        Test_Check(close_to(g_record.fill[3], rows) && close_to(g_record.fill[1], rows - sy),
                   "a divider on the last row lies on the last row of the picture");
        Hud_Fill(x, floorf(y), x + 10, floorf(bottom), 0, 0, 0, 255);
        Test_Check(g_record.fill[1] <= 0.0f && g_record.fill[3] >= rows - sy,
                   "a wash cut to whole rows still covers the picture");
        Test_Check(close_to(Hud_SceneRow(y + panes[i].height * 0.5f), y + panes[i].height * 0.5f),
                   "the middle row is the same in the picture and in the art");
        for (int a = 0; a < 3; ++a) {
            const float pad = spare * 0.5f * (float)a;
            Hud_AnchorBegin(HUD_ANCHOR_LEFT, anchors[a]);
            Hud_ArtFill(x, y + 10, x + 10, y + 20, 0, 0, 0, 255);
            Test_Check(close_to(g_record.fill[1], pad + 10 * unit) && close_to(g_record.fill[3], pad + 20 * unit),
                       "art stands on the rows its element names");
            const float row = Hud_SceneRow(y + 25);
            const uint8_t marker[4][4] = {{255, 255, 255, 255}};
            Hud_Gradient(x, row, x + 10, row + 1, marker);
            Test_Check(fabsf(g_record.quad[1] - 25 * sy) <= 0.01f, "a projected row lands where the picture has it");
            Hud_AnchorEnd();
        }
        Hud_PanelEnd(panes[i].views);
        Test_FrameEnd();
    }
    Test_Frame(1920, 1080);
    Test_Check(Hud_SceneRow(123.456f) == 123.456f, "a wide view gives a row back to the bit");
    Test_FrameEnd();
}

static void hostile_draws(void) {
    Test_Frame(1337, 777);
    Hud_Fill(10, 10, 10, 20, 1, 1, 1, 255);
    Hud_Fill(10, 10, 5, 20, 1, 1, 1, 255);
    Hud_Fill(10, 10, 20, 20, 1, 1, 1, 0);
    Hud_Fill(10, 10, NAN, 20, 1, 1, 1, 255);
    Hud_Fill(10, 10, 20, NAN, 1, 1, 1, 255);
    Hud_Fill(10, 10, 20, -INFINITY, 1, 1, 1, 255);
    Hud_Fill(1e-45f, 0, 0, 1, 1, 1, 1, 255);
    Test_Check(g_record.fills == 0, "empty, clear and not a number rectangles draw nothing");
    Hud_Fill(0, 0, 1e-45f, 1, 1, 1, 1, 255);
    Test_Check(g_record.fills == 1, "a subnormal wide rectangle is still a rectangle");

    const uint8_t corners[4][4] = {{1, 1, 1, 1}, {2, 2, 2, 2}, {3, 3, 3, 3}, {4, 4, 4, 4}};
    Hud_Gradient(0, 0, 0, 1, corners);
    Hud_Gradient(0, 0, NAN, 1, corners);
    Test_Check(g_record.images == 0, "an empty gradient draws nothing");
    Hud_Gradient(0, 0, 480, 360, corners);
    Test_Check(g_record.images == 1 && g_record.uv[0] == 0.25f && g_record.uv[2] == 0.75f,
               "a gradient samples between texel centres");

    /* Exact sized buffers, so a read past a tile is a sanitizer finding. An odd count of texels
     * ends on half a byte. */
    uint8_t *intensity = malloc(5);
    uint8_t *colour = malloc(18);
    uint8_t *mask = malloc(5);
    Test_Check(intensity && colour && mask, "tile buffers");
    memset(intensity, 0xF0, 5);
    memset(colour, 0xFF, 18);
    memset(mask, 0x0F, 5);
    Test_Reset();
    Hud_Tile(intensity, NULL, 3, 3, 0, 0, 3, 3, 0xffffffffu);
    Hud_Tile(colour, mask, 3, 3, 0, 0, 3, 3, 0xffffffffu);
    Test_Check(g_record.images == 2, "odd sized tiles draw");
    Hud_Tile(NULL, NULL, 3, 3, 0, 0, 3, 3, 0xffffffffu);
    Hud_Tile(intensity, NULL, 0, 3, 0, 0, 3, 3, 0xffffffffu);
    Hud_Tile(intensity, NULL, 3, INT32_MIN, 0, 0, 3, 3, 0xffffffffu);
    Hud_Tile(intensity, NULL, 3, 3, 0, 0, NAN, 3, 0xffffffffu);
    Hud_Tile(intensity, NULL, 3, 3, 0, 0, 3, -1, 0xffffffffu);
    Hud_Tile(intensity, NULL, 3, 3, 0, 0, 3, 3, 0xffffff00u);
    Test_Check(g_record.images == 2, "a tile with no texels, size or alpha draws nothing");

    Test_Reset();
    Hud_FlashTile(intensity, 3, 3, -10, -10, 10, 10, 0, 0, 100, 100, 0xffffffffu);
    Test_Check(g_record.images == 1 && close_to(g_record.uv[0], 1.0f / 3.0f) &&
                   g_record.uv[2] == 1.0f,
               "a flash tile is cropped to its panel with matching coordinates");
    Hud_FlashTile(intensity, 3, 3, 200, 200, 1, 1, 0, 0, 100, 100, 0xffffffffu);
    Hud_FlashTile(intensity, 3, 3, 0, 0, 1, 1, 0, 0, 100, 100, 0);
    Test_Check(g_record.images == 1, "a flash tile outside its panel or clear draws nothing");
    CHECK_FATAL(Hud_FlashTile(NULL, 3, 3, 0, 0, 1, 1, 0, 0, 1, 1, 1),
                "a flash tile needs coverage");
    CHECK_FATAL(Hud_FlashTile(intensity, -3, 3, 0, 0, 1, 1, 0, 0, 1, 1, 1),
                "a flash tile needs a width");
    CHECK_FATAL(Hud_FlashTile(intensity, 3, 3, 0, 0, NAN, 1, 0, 0, 1, 1, 1),
                "a flash tile needs a scale");
    CHECK_FATAL(Hud_Image(NULL, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0), "an image needs texels");
    CHECK_FATAL(Hud_Image(colour, 1, 1, 0, 0, NAN, 1, 0, 0, 1, 1, 0), "an image needs an area");

    static const int columns[] = {HUD_ANCHOR_CENTRE, HUD_ANCHOR_LEFT, HUD_ANCHOR_RIGHT};
    static const int rows[] = {HUD_ANCHOR_CENTRE, HUD_ANCHOR_TOP, HUD_ANCHOR_BOTTOM};
    for (int i = 0; i < 9; ++i) {
        Hud_AnchorBegin(columns[i / 3], rows[i % 3]);
        CHECK_FATAL(Hud_AnchorBegin(HUD_ANCHOR_LEFT, HUD_ANCHOR_TOP), "an element cannot nest");
        CHECK_FATAL(Hud_Flush(), "a pass cannot close inside an element");
        Hud_AnchorEnd();
    }
    CHECK_FATAL(Hud_AnchorEnd(), "an element closes once");
    CHECK_FATAL(Hud_AnchorBegin(INT32_MIN, HUD_ANCHOR_TOP), "an unknown column is fatal");
    CHECK_FATAL(Hud_AnchorBegin(HUD_ANCHOR_TOP, HUD_ANCHOR_TOP), "a row edge is no column");
    CHECK_FATAL(Hud_AnchorBegin(HUD_ANCHOR_LEFT, HUD_ANCHOR_RIGHT), "a column edge is no row");
    CHECK_FATAL(Hud_AnchorBegin(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM + 1), "one past the last edge is fatal");
    Hud_PanelBegin(1, 7, 0, 0, 1, 1);
    Hud_PanelBegin(INT32_MIN, 7, 0, 0, 1, 1);
    Hud_PanelEnd(0);
    Test_Check(Hud_PanelWidth() == 480.0f, "one view or fewer opens no panel");
    free(intensity);
    free(colour);
    free(mask);
    Test_FrameEnd();
}

static void image_decode(void) {
    /* A row of each layout is rounded up to 8 bytes. */
    static const struct {
        int type, width, height, stride;
        size_t bytes;
    } k_layouts[] = {{4, 1, 1, 1, 8},  {4, 17, 3, 17, 48}, {8, 1, 2, 1, 16},
                     {8, 9, 3, 9, 48}, {16, 1, 1, 1, 8},   {16, 5, 3, 5, 48}};
    uint8_t *palette = malloc(512);
    Test_Check(palette != NULL, "palette");
    memset(palette, 0xFF, 512);
    for (size_t i = 0; i < sizeof k_layouts / sizeof k_layouts[0]; ++i) {
        for (int swizzled = 0; swizzled < 2; ++swizzled) {
            uint8_t *pixels = malloc(k_layouts[i].bytes);
            Test_Check(pixels != NULL, "pixels");
            memset(pixels, 0xFF, k_layouts[i].bytes);
            uint8_t *out =
                Hud_ImageDecode(pixels, palette, k_layouts[i].type, k_layouts[i].width,
                                k_layouts[i].height, k_layouts[i].stride, true, swizzled != 0);
            const size_t last = (size_t)k_layouts[i].width * (size_t)k_layouts[i].height * 4u - 1u;
            Test_Check(out[0] == 255 && out[last] == 255,
                       "an all ones image decodes to opaque white");
            free(out);
            free(pixels);
        }
    }
    const uint8_t clear[8] = {0xFF, 0xFE};
    uint8_t *out = Hud_ImageDecode(clear, NULL, 16, 1, 1, 1, true, false);
    Test_Check(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0,
               "a clear texel keeps no colour");
    free(out);
    CHECK_FATAL(Hud_ImageDecode(NULL, palette, 16, 1, 1, 1, false, false), "no pixels is fatal");
    CHECK_FATAL(Hud_ImageDecode(clear, NULL, 4, 1, 1, 1, false, false),
                "a palette type needs a palette");
    CHECK_FATAL(Hud_ImageDecode(clear, palette, 32, 1, 1, 1, false, false),
                "an unknown pixel type is fatal");
    CHECK_FATAL(Hud_ImageDecode(clear, palette, 16, 0, 1, 1, false, false),
                "a zero width is fatal");
    CHECK_FATAL(Hud_ImageDecode(clear, palette, 16, 1, -1, 1, false, false),
                "a negative height is fatal");
    CHECK_FATAL(Hud_ImageDecode(clear, palette, 16, 4, 1, 3, false, false),
                "a stride below the width is fatal");
    free(palette);
}

extern int g_unseenFrames; /* how often the HUD marked a frame that no picture shows */

static void unseen_frames(void) {
    const int before = g_unseenFrames;
    Test_Frame(640, 480);
    Hud_FrameDiscard();
    Test_Check(g_unseenFrames == before, "a frame that a picture shows is not marked");
    Hud_FramesUnseen(true);
    Test_Frame(640, 480);
    Test_Frame(640, 480);
    Test_Check(g_unseenFrames == before + 2, "every frame of an unseen tick is marked");
    Hud_FramesUnseen(false);
    Test_Frame(640, 480);
    Test_Check(g_unseenFrames == before + 2, "and the one after them is not");
    Hud_FrameDiscard();
}

extern int g_presentedFrames; /* how often the renderer finished a frame */

/* A tick marked unseen is followed by one that builds no frame, as in a mode switch, and the render comes next. */
static void unseen_frame_at_the_render(void) {
    const int before = g_presentedFrames;
    Hud_FramesUnseen(true);
    Test_Frame(640, 480);
    Hud_FrameClose();
    Hud_FramesUnseen(false); /* the later tick is the one a picture shows, and it opens nothing */
    Test_Check(!Hud_FramePublish(1, 0.5), "an unseen frame is not published");
    Test_Check(g_presentedFrames == before && !Hud_FrameIsOpen(), "it is dropped and nothing is presented");
    Test_Frame(640, 480);
    Hud_FrameClose();
    Test_Check(Hud_FramePublish(2, 0.5) && g_presentedFrames == before + 1, "the next built frame is published");
}

static void frame_states(void) {
    CHECK_FATAL(Hud_FramePublish(0, NAN), "a not a number alpha is fatal");
    CHECK_FATAL(Hud_FramePublish(0, -0.001), "a negative alpha is fatal");
    CHECK_FATAL(Hud_FramePublish(0, INFINITY), "an infinite alpha is fatal");
    CHECK_FATAL(Hud_FramePublish(UINT64_MAX, 0.5), "no frame is open to publish");
    CHECK_FATAL(Hud_FrameDiscard(), "no frame is open to discard");
    CHECK_FATAL(Hud_FrameClose(), "no frame is open to close");
    CHECK_FATAL(Hud_PanelWidth(), "no pass is open to measure");
    g_targetWidth = 0;
    g_targetHeight = 1;
    CHECK_FATAL(Hud_FrameOpen(), "a zero wide target is refused");
    g_targetWidth = 1;
    g_hudReferenceViewportWidth = -480;
    CHECK_FATAL(Hud_FrameOpen(), "a negative reference viewport is refused");

    Test_Frame(419, 1999);
    Test_Check(!Hud_FrameReplay(), "nothing replays while a frame is open");
    Hud_FrameOpen();
    Test_Check(Hud_FrameIsOpen(), "opening over an open frame drops it and opens again");
    Test_FrameEnd();
    Test_Check(Hud_FrameReplay() && Hud_FrameIsOpen(),
               "a discarded frame can be replayed at the same size");
    Hud_Flush();
    Test_FrameEnd();
    g_targetWidth = 420;
    Test_Check(!Hud_FrameReplay(), "a changed target refuses the replay");
}

void Test_Hud(void) {
    contain_fit();
    layout_at_sizes();
    frame_states();
    unseen_frames();
    unseen_frame_at_the_render();
    frames_at_sizes();
    tall_panes();
    hostile_draws();
    Test_Frame(1337, 777);
    image_decode();
    Test_FrameEnd();
}
