/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console overlay: its layout on odd targets, its slide at several frame rates, and the frames
 * it draws with a scrollback longer than the panel, a prompt row and a line wider than the panel.
 */
#include "det.h"
#include "renderer/r_console.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

static const uint32_t k_sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const int k_rates[] = {37, 60, 144, 984};

enum { SIZE_COUNT = 4, RATE_COUNT = 4, LINES = 30, LINE_CHARS = 4 };

static void digest_rect(Det_Digest *d, const R_ConsoleRect *r) {
    const float values[4] = {r->x0, r->y0, r->x1, r->y1};
    Det_Floats(d, values, 4);
}

static void layout_checks(Det_Digest *d, int variant) {
    static const float progress[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, -1.0f, 2.0f, NAN};
    for (size_t s = 0; s < SIZE_COUNT; ++s) {
        const float w = (float)k_sizes[s][0], h = (float)k_sizes[s][1] + (float)variant;
        for (size_t p = 0; p < sizeof progress / sizeof *progress; ++p) {
            R_ConsoleLayout lay;
            memset(&lay, Det_Poison(), sizeof lay);
            Test_Check(R_ConsoleBuildLayout(w, h, progress[p], &lay), "a real target has a layout");
            Test_Check(lay.panel.x0 == 0.0f && lay.panel.x1 == w && lay.panel.y1 >= 0.0f &&
                           lay.panel.y1 <= h * 0.5f,
                       "the panel spans the width and stays in the top half");
            const R_ConsoleRect *rects[] = {&lay.panel, &lay.left,     &lay.right, &lay.body,
                                            &lay.lip,   &lay.hairline, &lay.grip,  &lay.text};
            for (size_t r = 0; r < sizeof rects / sizeof *rects; ++r)
                digest_rect(d, rects[r]);
            Det_F32(d, lay.edge);
            Det_F32(d, lay.lip_height);
            Det_F32(d, lay.row_height);
            const R_ConsoleRect divider = R_ConsoleDivider(&lay);
            digest_rect(d, &divider);
            R_ConsoleText text;
            memset(&text, Det_Poison(), sizeof text);
            Test_Check(R_ConsoleTextMetrics(&lay, 8 + variant, 10, &text), "a cell has metrics");
            const float values[] = {text.advance, text.glyph_h, text.scale_x, text.scale_y,
                                    text.x0,      text.x1,      text.y_inset};
            Det_Floats(d, values, sizeof values / sizeof *values);
            Det_U64(d, (uint64_t)text.columns);
            Test_Check(!R_ConsoleTextMetrics(&lay, 0, 10, &text), "no cell has no metrics");
        }
    }
    R_ConsoleLayout lay;
    Test_Check(!R_ConsoleBuildLayout(0.0f, 1.0f, 1.0f, &lay) &&
                   !R_ConsoleBuildLayout(1.0f, NAN, 1.0f, &lay) &&
                   !R_ConsoleBuildLayout(INFINITY, 1.0f, 1.0f, &lay),
               "an empty or unbounded target has no layout");
}

static void step_checks(Det_Digest *d, int variant) {
    for (size_t r = 0; r < RATE_COUNT; ++r) {
        const double dt = 1.0 / (double)(k_rates[r] + variant);
        const int least = (int)ceil(R_ConsoleSlideSeconds() / dt - 1e-3);
        for (int open = 1; open >= 0; --open) {
            float progress = open ? 0.0f : 1.0f;
            const float end = open ? 1.0f : 0.0f;
            int steps = 0;
            while (progress != end && steps <= least + 1) {
                const float next = R_ConsoleStep(progress, open != 0, dt);
                Test_Check(open ? next > progress : next < progress, "the slide moves one way");
                progress = next;
                ++steps;
                Det_F32(d, progress);
                Det_F32(d, R_ConsoleEase(progress));
            }
            Test_Check(progress == end && steps >= least,
                       "the slide takes its seconds at every rate");
        }
    }
    Test_Check(R_ConsoleStep(0.5f, true, 0.0) == 0.5f && R_ConsoleStep(0.5f, true, NAN) == 0.5f &&
                   R_ConsoleStep(0.5f, false, 1.0e300) == 0.0f &&
                   R_ConsoleStep(NAN, true, -1.0) == 0.0f,
               "no time holds the slide and a long time ends it");
}

static void glyph_table_checks(Det_Digest *d) {
    for (unsigned code = 0; code < 128; ++code) {
        const uint8_t *rows = R_ConsoleStrokeRows(code);
        Det_U64(d, R_ConsoleGlyphFromRom(code));
        Det_U64(d, rows != NULL);
        if (rows)
            Det_Bytes(d, rows, R_CONSOLE_STROKE_ROWS);
    }
}

/* One frame with the console in it. Returns the vertices drawn. */
static size_t console_frame(Det_Digest *d, R_Console *console, uint32_t w, uint32_t h, double now) {
    const R_Viewport view = {0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f, true};
    R_FramePacket packet;
    memset(&packet, 0, sizeof packet);
    Test_Check(R_FrameBegin(w, h) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK,
               "the console frame opens");
    Test_Check(R_ConsoleEmit(console, (float)w, (float)h, now) == MOTECH_OK, "the console draws");
    Test_Check(R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK,
               "the console frame ends");
    Det_Packet(d, &packet);
    size_t vertices = 0;
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        if (packet.list.passes[i].has_mesh)
            vertices += packet.list.passes[i].mesh.vertex_count;
    R_FramePacketFree(&packet);
    return vertices;
}

static void scrollback_frames(Det_Digest *d, int variant) {
    char text[LINES * (LINE_CHARS + 1) + 256];
    size_t at = 0;
    for (int line = 0; line < LINES; ++line) {
        for (int i = 0; i < LINE_CHARS; ++i)
            text[at++] = (char)('a' + (line + i + variant) % 26);
        text[at++] = '\n';
    }
    text[at - 1] = '\0';

    R_Console *console = R_ConsoleOpen();
    Test_Check(console != NULL, "a console opens");
    char missing[64];
    memset(missing, Det_Poison(), sizeof missing);
    R_ConsoleSet(true, text);
    const size_t lacking = R_ConsoleMissingGlyphs(0, missing, sizeof missing);
    Test_Check(lacking == 36 && R_FontMissingGlyphs(0, missing, 1) == 0,
               "a cold cache lacks digits and capitals");
    Det_U64(d, R_ConsoleMissingGlyphs(0, missing, sizeof missing));
    Det_Bytes(d, missing, lacking + 1);
    Test_Check(console_frame(d, console, 640, 480, 1.0) == 0,
               "the first frame has not slid in yet");
    Test_Check(console_frame(d, console, 640, 480, 2.0) == 24u,
               "a cold cache shows the skin alone");

    Det_RememberRomGlyphs(0, 8, 10);
    Test_Check(R_ConsoleMissingGlyphs(0, missing, sizeof missing) == 0, "the cache is whole");
    for (size_t s = 0; s < SIZE_COUNT; ++s) {
        const size_t vertices =
            console_frame(d, console, k_sizes[s][0], k_sizes[s][1], 3.0 + (double)s);
        /* The skin, the divider, and the characters of the output rows and the prompt. Later lines
         * are not drawn. */
        Test_Check(vertices == (((size_t)R_CONSOLE_ROWS + 1u) * LINE_CHARS + 7u) * 4u,
                   "the panel holds its rows");
        Det_U64(d, (uint64_t)R_ConsoleColumns());
    }

    /* Punctuation from strokes, bytes outside the range and a line wider than the panel. */
    char wide[200];
    memset(wide, 'W', sizeof wide);
    wide[sizeof wide - 1] = '\0';
    static const char marks[] = "> !?/:_=(){}\t\x01\xC3\xA9\n";
    memcpy(wide, marks, sizeof marks - 1);
    wide[18 + variant] = '#';
    R_ConsoleSet(true, wide);
    Test_Check(console_frame(d, console, 640, 480, 8.0) > 28u, "the wide line draws");
    Test_Check(R_ConsoleColumns() > 0 && R_ConsoleColumns() < 180,
               "the wide line is clipped to the columns");
    R_ConsoleSet(true, "");
    Test_Check(console_frame(d, console, 640, 480, 9.0) == 28u,
               "an empty console keeps the skin and divider");

    Test_Check(R_ConsoleEmit(NULL, 1.0f, 1.0f, 0.0) == MOTECH_ERR_INVALID &&
                   R_ConsoleEmit(console, 0.0f, 1.0f, 0.0) == MOTECH_ERR_INVALID &&
                   R_ConsoleEmit(console, 1.0f, 1.0f, NAN) == MOTECH_ERR_INVALID,
               "bad arguments are refused");

    /* Close and reopen at each frame rate, drawing every frame of the slide. */
    R_ConsoleSet(true, "]MAP 1");
    double now = 9.0;
    for (size_t r = 0; r < RATE_COUNT; ++r) {
        const double dt = 1.0 / (double)(k_rates[r] + variant);
        for (int open = 0; open <= 1; ++open) {
            R_ConsoleSet(open != 0, NULL);
            const int frames = (int)ceil(R_ConsoleSlideSeconds() / dt) + 2;
            const int stride = frames / 8 + 1;
            for (int f = 0; f < frames; ++f) {
                now += dt;
                if (f % stride == 0 || f == frames - 1) {
                    (void)console_frame(d, console, 320, 240, now);
                } else {
                    const R_Viewport view = {0.0f, 0.0f, 320.0f, 240.0f, 0.0f, 1.0f, true};
                    R_FramePacket packet;
                    memset(&packet, 0, sizeof packet);
                    Test_Check(R_FrameBegin(320, 240) == MOTECH_OK &&
                                   R_HudBegin(0, &view) == MOTECH_OK &&
                                   R_ConsoleEmit(console, 320.0f, 240.0f, now) == MOTECH_OK &&
                                   R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK,
                               "a frame of the slide draws");
                    R_FramePacketFree(&packet);
                }
            }
            Det_U64(d, R_ConsoleWanted());
            Test_Check(R_ConsoleWanted() == (open != 0), "the slide ends where it was sent");
        }
    }
    R_ConsoleClose(console);
}

void Det_ConsoleScenario(Det_Digest *d, int variant) {
    layout_checks(d, variant);
    step_checks(d, variant);
    glyph_table_checks(d);
    Det_PlatformBind();
    scrollback_frames(d, variant);
    /* A cleared registry and font cache give the console new textures. */
    R_RegistryClear();
    R_FontClear();
    scrollback_frames(d, variant);
    R_PluginShutdown();
    R_RegistryClear();
    R_FontClear();
}
