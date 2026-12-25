/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The drop down console overlay (renderer/r_console.h): the half screen 9 slice on 4:3, 16:9 and 21:9, the slide open and
 * closed, and the draws it hands the present. */
#include "renderer/r_console.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static int near(float a, float b) { return fabsf(a - b) < 0.01f; }

static void geometry(float w, float h, const char *name) {
    char what[96];
    R_ConsoleLayout open, shut, mid;
    (void)snprintf(what, sizeof what, "%s: the layout is made", name);
    check(R_ConsoleBuildLayout(w, h, 1.0f, &open), what);
    R_ConsoleBuildLayout(w, h, 0.0f, &shut);
    R_ConsoleBuildLayout(w, h, 0.5f, &mid);

    (void)snprintf(what, sizeof what, "%s: open, the panel is the full width and half the height", name);
    check(near(open.panel.x0, 0.0f) && near(open.panel.x1, w) && near(open.panel.y0, 0.0f) &&
              near(open.panel.y1, h * 0.5f),
          what);

    const float scale = h / 720.0f;
    (void)snprintf(what, sizeof what, "%s: no top bar, the edges, fill and lip are flush at the top", name);
    check(near(open.left.y0, 0.0f) && near(open.right.y0, 0.0f) && near(open.body.y0, 0.0f) &&
              near(open.text.y0, 0.0f),
          what);

    (void)snprintf(what, sizeof what, "%s: the edges are 14 px at 720p and scale with the height", name);
    check(near(open.edge, 14.0f * scale) && near(open.left.x1 - open.left.x0, 14.0f * scale) &&
              near(open.right.x1 - open.right.x0, 14.0f * scale) && near(open.left.x0, 0.0f) && near(open.right.x1, w),
          what);

    (void)snprintf(what, sizeof what, "%s: the fill, the edges and the lip tile the panel with no gap", name);
    check(near(open.left.x1, open.body.x0) && near(open.body.x1, open.right.x0) && near(open.body.y1, open.lip.y0) &&
              near(open.left.y1, open.lip.y0) && near(open.right.y1, open.lip.y0) && near(open.lip.y1, open.panel.y1) &&
              near(open.lip.x0, 0.0f) && near(open.lip.x1, w),
          what);

    (void)snprintf(what, sizeof what, "%s: the lip is 15 px at 720p, flush at the bottom edge", name);
    check(near(open.lip_height, 15.0f * scale) && near(open.lip.y1 - open.lip.y0, 15.0f * scale) &&
              near(open.lip.y1, h * 0.5f),
          what);

    (void)snprintf(what, sizeof what, "%s: the hairline tops the lip and the grip bar is 40 by 3 px at 720p, centred in it", name);
    check(near(open.hairline.y0, open.lip.y0) && open.hairline.y1 - open.hairline.y0 >= 1.0f &&
              near(open.hairline.x0, 0.0f) && near(open.hairline.x1, w) &&
              near(open.grip.x1 - open.grip.x0, 40.0f * scale) && near(open.grip.y1 - open.grip.y0, 3.0f * scale) &&
              near((open.grip.x0 + open.grip.x1) * 0.5f, w * 0.5f) && open.grip.y0 >= open.hairline.y1 &&
              open.grip.y1 <= open.lip.y1,
          what);

    (void)snprintf(what, sizeof what, "%s: the text lies between the edges above the lip and holds the rows and the prompt", name);
    check(open.text.x0 >= open.edge && open.text.x1 <= w - open.edge && near(open.text.y1, open.lip.y0) &&
              near((open.text.y1 - open.text.y0) / open.row_height, (float)(R_CONSOLE_ROWS + 1)),
          what);

    (void)snprintf(what, sizeof what, "%s: closed, the panel is above the target", name);
    check(shut.panel.y1 <= 0.001f, what);

    (void)snprintf(what, sizeof what, "%s: half way, the panel is partly down and keeps its size", name);
    check(mid.panel.y1 > 0.0f && mid.panel.y1 < open.panel.y1 && near(mid.panel.y1 - mid.panel.y0, h * 0.5f), what);
}

/** Quads of the last frame, counted over the passes of its packet. */
static int draws;

/** Fake platform call: a fixed render size. */
static bool fake_render_target_size(uint32_t *w, uint32_t *h) {
    *w = 1920;
    *h = 1080;
    return true;
}

/** Fake platform call: accepts a render size. */
static bool fake_set_render_size(uint32_t w, uint32_t h) {
    (void)w;
    (void)h;
    return true;
}

/** Fake platform call: accepts a texture upload. */
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

/** Fake platform call: accepts a valid list. */
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }

/** Fake platform call: accepts a present. */
static bool fake_present(void) { return true; }

/** Fake platform call: no readback. */
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) {
    (void)rgb;
    (void)w;
    (void)h;
    return false;
}

/** Fake platform call: frees nothing. */
static void fake_free_capture(unsigned char *rgb) { (void)rgb; }

/**
 * Emits the console into one frame through a HUD pass over the whole target and counts the quads it drew into draws.
 * @param console Console to draw.
 * @param now Wall clock seconds.
 * @return The status of R_ConsoleEmit.
 */
static int emit_frame(R_Console *console, double now) {
    const R_Viewport whole = {0.0f, 0.0f, 1920.0f, 1080.0f, 0.0f, 1.0f, true};
    R_FramePacket packet;
    memset(&packet, 0, sizeof packet);
    check(R_FrameBegin(1920, 1080) == MOTECH_OK && R_HudBegin(0, &whole) == MOTECH_OK, "the frame and HUD pass open");
    const int status = R_ConsoleEmit(console, 1920.0f, 1080.0f, now);
    check(R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK, "the pass and frame close");
    draws = 0;
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        draws += (int)(packet.list.passes[i].mesh.index_count / 6);
    R_FramePacketFree(&packet);
    return status;
}

/* Rows of text sit apart, centred, and a row holds enough columns. */
static void text_layout(float w, float h, const char *name) {
    char what[96];
    R_ConsoleLayout lay;
    R_ConsoleText text;
    R_ConsoleBuildLayout(w, h, 1.0f, &lay);
    /* A ROM cell as wide as it is tall, and a very wide one as seen live. */
    const int cells[2][2] = {{24, 24}, {45, 24}};
    for (int i = 0; i < 2; ++i) {
        (void)snprintf(what, sizeof what, "%s: metrics for cell %d", name, i);
        check(R_ConsoleTextMetrics(&lay, cells[i][0], cells[i][1], &text), what);
        (void)snprintf(what, sizeof what, "%s: a glyph is shorter than its row and at most 0.70 of it", name);
        check(text.glyph_h < lay.row_height && text.glyph_h <= 0.70f * lay.row_height, what);
        (void)snprintf(what, sizeof what, "%s: rows are centred with clear space above and below", name);
        check(text.y_inset > 0.0f && near(text.y_inset * 2.0f + text.glyph_h, lay.row_height), what);
        (void)snprintf(what, sizeof what, "%s: consecutive rows leave a gap between glyphs", name);
        check(text.y_inset * 2.0f >= 0.25f * lay.row_height, what);
        (void)snprintf(what, sizeof what, "%s: the column pitch is 0.60 to 0.72 of the row", name);
        check(text.advance >= 0.60f * lay.row_height - 0.001f && text.advance <= 0.72f * lay.row_height + 0.001f, what);
        (void)snprintf(what, sizeof what, "%s: a ROM glyph never outgrows its column", name);
        check((float)cells[i][0] * text.scale_x <= text.advance && (float)cells[i][1] * text.scale_y <= text.glyph_h + 0.01f,
              what);
        (void)snprintf(what, sizeof what, "%s: padded inside the rails, with at least 60 columns", name);
        check(text.x0 > lay.text.x0 && text.x1 < lay.text.x1 && text.columns >= 60 &&
                  (float)text.columns * text.advance <= text.x1 - text.x0 + 0.01f,
              what);
    }
    const R_ConsoleRect rule = R_ConsoleDivider(&lay);
    check(rule.y1 - rule.y0 > 0.0f && rule.y1 - rule.y0 < 0.2f * lay.row_height &&
              rule.y0 > lay.text.y0 + (float)(R_CONSOLE_ROWS - 1) * lay.row_height + text.glyph_h &&
              rule.y1 < lay.text.y0 + (float)R_CONSOLE_ROWS * lay.row_height + text.y_inset,
          "a thin divider sits between the last output row and the prompt row");
    check(rule.x0 >= text.x0 - 0.01f && rule.x1 <= text.x1 + 0.01f, "the divider stays inside the text margins");
    check(text.x0 - lay.text.x0 >= 0.5f * lay.row_height, "the text keeps a clear left margin inside the rail");
    check(!R_ConsoleTextMetrics(&lay, 0, 24, &text) && !R_ConsoleTextMetrics(NULL, 24, 24, &text),
          "no cell or no layout gives no metrics");
}

/* Punctuation never comes from a ROM slot, and each stroke picture is the right one. */
static void punctuation(void) {
    for (unsigned code = 0x21; code <= 0x5f; ++code) {
        const int rom = R_ConsoleGlyphFromRom(code);
        const int alnum = (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z');
        const uint8_t *rows = R_ConsoleStrokeRows(code);
        check(rom == alnum, "only digits and capitals are read from the ROM font");
        check(rom ? rows == NULL : rows != NULL, "every other character has strokes and no ROM slot");
        if (rows) {
            unsigned ink = 0;
            for (int r = 0; r < R_CONSOLE_STROKE_ROWS; ++r) {
                check(((unsigned)rows[r] & ~0x1fu) == 0, "strokes stay inside five columns");
                ink |= (unsigned)rows[r];
            }
            check(ink != 0, "a stroke glyph draws something");
        }
    }
    const char *marks = "/_:=()><";
    for (const char *a = marks; *a; ++a) {
        check(!R_ConsoleGlyphFromRom((unsigned char)*a), "the garbled marks are never read from the ROM");
        for (const char *b = a + 1; *b; ++b)
            check(memcmp(R_ConsoleStrokeRows((unsigned char)*a),
                         R_ConsoleStrokeRows((unsigned char)*b), R_CONSOLE_STROKE_ROWS) != 0,
                  "each mark has its own picture");
    }
    const uint8_t *under = R_ConsoleStrokeRows('_');
    int only_bottom = under[R_CONSOLE_STROKE_ROWS - 1] == 0x1f;
    for (int r = 0; r < R_CONSOLE_STROKE_ROWS - 1; ++r)
        only_bottom = only_bottom && under[r] == 0;
    check(only_bottom, "'_' is a single bottom line, never '(R)'");
    const uint8_t *slash = R_ConsoleStrokeRows('/');
    int diagonal = 1;
    for (int r = 1; r < R_CONSOLE_STROKE_ROWS - 1; ++r)
        diagonal = diagonal && slash[r] == (1u << (unsigned)(r - 1));
    check(diagonal, "'/' is one stroke leaning right, never '*'");
    const uint8_t *colon = R_ConsoleStrokeRows(':');
    const uint8_t *equals = R_ConsoleStrokeRows('=');
    check(colon[1] == 0x0c && colon[2] == 0x0c && colon[4] == 0x0c && colon[5] == 0x0c && colon[3] == 0 && colon[0] == 0,
          "':' is two dots");
    check(equals[2] == 0x1f && equals[4] == 0x1f && equals[3] == 0 && equals[0] == 0 && equals[6] == 0,
          "'=' is two bars, never '#'");
    for (int r = 0; r < R_CONSOLE_STROKE_ROWS; ++r) {
        uint8_t mirrored = 0;
        for (int c = 0; c < R_CONSOLE_STROKE_COLS; ++c)
            if ((unsigned)R_ConsoleStrokeRows('(')[r] & (1u << (unsigned)c))
                mirrored = (uint8_t)((unsigned)mirrored | (1u << (unsigned)(R_CONSOLE_STROKE_COLS - 1 - c)));
        check(mirrored == R_ConsoleStrokeRows(')')[r], "'(' is the mirror of ')', never ')' itself");
        mirrored = 0;
        for (int c = 0; c < R_CONSOLE_STROKE_COLS; ++c)
            if ((unsigned)R_ConsoleStrokeRows('<')[r] & (1u << (unsigned)c))
                mirrored = (uint8_t)((unsigned)mirrored | (1u << (unsigned)(R_CONSOLE_STROKE_COLS - 1 - c)));
        check(mirrored == R_ConsoleStrokeRows('>')[r], "'>' is the mirror of '<', never '\"'");
    }
    check(R_ConsoleStrokeRows('(')[3] == 0x08 && R_ConsoleStrokeRows('>')[3] == 0x01,
          "'(' opens to the right and '>' points right");
}

/* Huge, odd and tall targets keep the same shape, the slide takes the same time at 37 Hz and 984 Hz, and input that is
 * not finite never moves it. */
static void odd_sizes_rates_and_refusals(void) {
    geometry(20000.0f, 10984.0f, "20000x10984");
    geometry(1337.0f, 777.0f, "1337x777");
    geometry(419.0f, 1999.0f, "419x1999");

    const int rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const double dt = 1.0 / rates[r];
        const int want = (int)ceil(R_ConsoleSlideSeconds() / dt);
        float progress = 0.0f;
        int steps = 0;
        while (progress < 1.0f && steps < 1000) {
            progress = R_ConsoleStep(progress, true, dt);
            ++steps;
        }
        check(steps == want, "the slide takes the same time at any rate");
    }

    check(R_ConsoleStep(0.5f, true, NAN) == 0.5f && R_ConsoleStep(0.5f, false, INFINITY) == 0.5f &&
              R_ConsoleStep(0.5f, true, -1.0) == 0.5f && R_ConsoleStep(NAN, true, 0.0) == 0.0f &&
              R_ConsoleStep(0.0f, true, 1.0e300) == 1.0f && R_ConsoleEase(NAN) == 0.0f,
          "a time or position that is not finite never poisons the slide");
    R_ConsoleLayout lay;
    check(!R_ConsoleBuildLayout(NAN, 100.0f, 1.0f, &lay) && !R_ConsoleBuildLayout(100.0f, INFINITY, 1.0f, &lay),
          "a target that is not finite is refused");
    R_ConsoleText text;
    check(R_ConsoleBuildLayout(1.0e30f, 100.0f, 1.0f, &lay) && R_ConsoleTextMetrics(&lay, 8, 8, &text) &&
              text.columns == INT_MAX,
          "a boundless row holds no more columns than an int counts");
    R_Console *console = R_ConsoleOpen();
    check(R_ConsoleEmit(console, 640.0f, 480.0f, NAN) == MOTECH_ERR_INVALID &&
              R_ConsoleEmit(console, INFINITY, 480.0f, 0.0) == MOTECH_ERR_INVALID,
          "a clock or a target that is not finite is refused");
    R_ConsoleClose(console);
}

int main(void) {
    odd_sizes_rates_and_refusals();
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    text_layout(1920.0f, 1080.0f, "16:9");
    text_layout(1024.0f, 768.0f, "4:3");
    text_layout(2560.0f, 1080.0f, "21:9");
    punctuation();
    geometry(1024.0f, 768.0f, "4:3");
    geometry(1920.0f, 1080.0f, "16:9");
    geometry(2560.0f, 1080.0f, "21:9");

    R_ConsoleLayout wide, normal;
    R_ConsoleBuildLayout(1920.0f, 1080.0f, 1.0f, &normal);
    R_ConsoleBuildLayout(2560.0f, 1080.0f, 1.0f, &wide);
    check(near(wide.edge, normal.edge) && near(wide.row_height, normal.row_height) &&
              near(wide.grip.x1 - wide.grip.x0, normal.grip.x1 - normal.grip.x0) && near(normal.edge, 21.0f) &&
              near(normal.lip_height, 22.5f),
          "the edges, lip and grip depend on the height alone (21 px edges at 1080p), so the aspect only widens the panel");
    check(!R_ConsoleBuildLayout(0.0f, 1080.0f, 1.0f, &wide) &&
              !R_ConsoleBuildLayout(1920.0f, 0.0f, 1.0f, &wide) &&
              !R_ConsoleBuildLayout(1920.0f, 1080.0f, 1.0f, NULL),
          "a target with no size or no result is refused");

    /* The slide. */
    const double slide = R_ConsoleSlideSeconds();
    check(slide > 0.0, "a slide takes time");
    check(R_ConsoleStep(0.0f, true, slide * 0.5) == 0.5f, "open moves up at a steady rate");
    check(R_ConsoleStep(0.0f, true, slide * 10.0) == 1.0f, "and stops at fully open");
    check(R_ConsoleStep(1.0f, false, slide * 0.25) == 0.75f, "closed moves down");
    check(R_ConsoleStep(0.25f, false, slide * 10.0) == 0.0f, "and stops at closed");
    check(R_ConsoleEase(0.0f) == 0.0f && R_ConsoleEase(1.0f) == 1.0f &&
              near(R_ConsoleEase(0.5f), 0.5f) && R_ConsoleEase(0.25f) < 0.25f &&
              R_ConsoleEase(-3.0f) == 0.0f && R_ConsoleEase(3.0f) == 1.0f,
          "the ease runs 0 to 1 and slows at the ends");

    /* The font cache: the console asks for what it lacks only while it is wanted. */
    char missing[96];
    check(!R_ConsoleWanted() && R_ConsoleMissingGlyphs(0, missing, sizeof missing) == 0,
          "a closed console asks for no glyphs");
    check(R_FontMissingGlyphs(0, missing, sizeof missing) == 36 && missing[0] == '0' && missing[35] == 'Z' &&
              R_FontMissingGlyphs(0, missing, 1) == 0 && R_FontMissingGlyphs(0, NULL, 8) == 0,
          "a page asks what the cache lacks with no console open: the digits and capitals, and nothing for no room");
    R_ConsoleSet(true, "AB\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n]A_");
    check(R_ConsoleWanted(), "an open console is wanted");
    const size_t lacking = R_ConsoleMissingGlyphs(0, missing, sizeof missing);
    check(lacking == 36 && missing[0] == '0' && missing[lacking - 1] == 'Z' && !strchr(missing, '_') &&
              !strchr(missing, '/'),
          "an empty font cache lacks the digits and capitals, the only ROM glyphs the console reads");
    const uint8_t texels[8] = {0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f};
    for (unsigned code = 0x21; code <= 0x5f; ++code)
        R_FontRemember(0, code, texels, 4, 4);
    check(R_ConsoleMissingGlyphs(0, missing, sizeof missing) == 0 &&
              R_FontMissingGlyphs(0, missing, sizeof missing) == 0 &&
              R_FontMissingGlyphs(1, missing, sizeof missing) == lacking,
          "a whole cache lacks none, and the page's scan reads the same cache per language");
    check(R_ConsoleMissingGlyphs(1, missing, sizeof missing) == lacking, "the cache is per language");
    R_ConsoleMissingGlyphs(0, missing, sizeof missing);

    /* The draws. */
    R_Console *console = R_ConsoleOpen();
    check(console != NULL, "the console opens");
    check(R_ConsoleEmit(NULL, 100.0f, 100.0f, 0.0) == MOTECH_ERR_INVALID &&
              R_ConsoleEmit(console, 0.0f, 100.0f, 0.0) == MOTECH_ERR_INVALID,
          "no console or an empty target is refused");
    check(emit_frame(console, 0.0) == MOTECH_OK && draws == 0, "the first frame of an open console has not slid in yet");
    check(emit_frame(console, slide * 0.75) == MOTECH_OK, "a sliding frame is drawn");
    const int sliding = draws;
    check(sliding >= 6, "a frame draws the fill, both edges, the lip, its hairline and the grip bar");
    check(emit_frame(console, slide * 4.0) == MOTECH_OK, "the open frame is drawn");
    check(draws == 6 + 1 + 5, "six skin quads, the divider, and one quad for each of A, B, ], A and the caret");
    check(R_ConsoleColumns() > 0 && R_ConsoleColumns() < 200, "the row width is reported");

    R_ConsoleSet(false, NULL);
    check(R_ConsoleWanted(), "a closing console is still wanted while it slides away");
    check(emit_frame(console, slide * 4.5) == MOTECH_OK && draws > 6, "it keeps its text while it slides away");
    check(emit_frame(console, slide * 20.0) == MOTECH_OK, "the last frame of the slide");
    check(emit_frame(console, slide * 21.0) == MOTECH_OK && draws == 0 && !R_ConsoleWanted(),
          "closed and slid away it draws nothing and is no longer wanted");
    R_ConsoleClose(console);
    R_PluginShutdown();

    if (failures)
        return EXIT_FAILURE;
    puts("native console ok");
    return EXIT_SUCCESS;
}
