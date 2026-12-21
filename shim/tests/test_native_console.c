/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The drop down console overlay (render/native_console.h): the half screen 9 slice on 4:3, 16:9 and 21:9, the slide open and
 * closed, and the draws it hands the present. */
#include "render/native_console.h"
#include "render/native_font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static int near(float a, float b) { return fabsf(a - b) < 0.01f; }

static void geometry(float w, float h, const char *name) {
    char what[96];
    N64cConsoleLayout open, shut, mid;
    snprintf(what, sizeof what, "%s: the layout is made", name);
    check(n64c_native_console_layout(w, h, 1.0f, &open), what);
    n64c_native_console_layout(w, h, 0.0f, &shut);
    n64c_native_console_layout(w, h, 0.5f, &mid);

    snprintf(what, sizeof what, "%s: open, the panel is the full width and half the height", name);
    check(near(open.panel.x0, 0.0f) && near(open.panel.x1, w) && near(open.panel.y0, 0.0f) &&
              near(open.panel.y1, h * 0.5f),
          what);

    const float scale = h / 720.0f;
    snprintf(what, sizeof what, "%s: no top bar, the edges, fill and lip are flush at the top", name);
    check(near(open.left.y0, 0.0f) && near(open.right.y0, 0.0f) && near(open.body.y0, 0.0f) &&
              near(open.text.y0, 0.0f),
          what);

    snprintf(what, sizeof what, "%s: the edges are 14 px at 720p and scale with the height", name);
    check(near(open.edge, 14.0f * scale) && near(open.left.x1 - open.left.x0, 14.0f * scale) &&
              near(open.right.x1 - open.right.x0, 14.0f * scale) && near(open.left.x0, 0.0f) && near(open.right.x1, w),
          what);

    snprintf(what, sizeof what, "%s: the fill, the edges and the lip tile the panel with no gap", name);
    check(near(open.left.x1, open.body.x0) && near(open.body.x1, open.right.x0) && near(open.body.y1, open.lip.y0) &&
              near(open.left.y1, open.lip.y0) && near(open.right.y1, open.lip.y0) && near(open.lip.y1, open.panel.y1) &&
              near(open.lip.x0, 0.0f) && near(open.lip.x1, w),
          what);

    snprintf(what, sizeof what, "%s: the lip is 15 px at 720p, flush at the bottom edge", name);
    check(near(open.lip_height, 15.0f * scale) && near(open.lip.y1 - open.lip.y0, 15.0f * scale) &&
              near(open.lip.y1, h * 0.5f),
          what);

    snprintf(what, sizeof what, "%s: the hairline tops the lip and the grip bar is 40 by 3 px at 720p, centred in it", name);
    check(near(open.hairline.y0, open.lip.y0) && open.hairline.y1 - open.hairline.y0 >= 1.0f &&
              near(open.hairline.x0, 0.0f) && near(open.hairline.x1, w) &&
              near(open.grip.x1 - open.grip.x0, 40.0f * scale) && near(open.grip.y1 - open.grip.y0, 3.0f * scale) &&
              near((open.grip.x0 + open.grip.x1) * 0.5f, w * 0.5f) && open.grip.y0 >= open.hairline.y1 &&
              open.grip.y1 <= open.lip.y1,
          what);

    snprintf(what, sizeof what, "%s: the text lies between the edges above the lip and holds the rows and the prompt", name);
    check(open.text.x0 >= open.edge && open.text.x1 <= w - open.edge && near(open.text.y1, open.lip.y0) &&
              near((open.text.y1 - open.text.y0) / open.row_height, (float)(N64C_CONSOLE_ROWS + 1)),
          what);

    snprintf(what, sizeof what, "%s: closed, the panel is above the target", name);
    check(shut.panel.y1 <= 0.001f, what);

    snprintf(what, sizeof what, "%s: half way, the panel is partly down and keeps its size", name);
    check(mid.panel.y1 > 0.0f && mid.panel.y1 < open.panel.y1 && near(mid.panel.y1 - mid.panel.y0, h * 0.5f), what);
}

static int draws;

static bool sink(void *user, R_NativeDraw *draw) {
    (void)user;
    ++draws;
    R_NativeDrawFree(draw);
    return true;
}

static bool refusing_sink(void *user, R_NativeDraw *draw) {
    (void)user;
    R_NativeDrawFree(draw);
    return false;
}

/* Rows of text sit apart, centred, and a row holds enough columns. */
static void text_layout(float w, float h, const char *name) {
    char what[96];
    N64cConsoleLayout lay;
    N64cConsoleText text;
    n64c_native_console_layout(w, h, 1.0f, &lay);
    /* A ROM cell as wide as it is tall, and a very wide one as seen live. */
    const int cells[2][2] = {{24, 24}, {45, 24}};
    for (int i = 0; i < 2; ++i) {
        snprintf(what, sizeof what, "%s: metrics for cell %d", name, i);
        check(n64c_native_console_text_metrics(&lay, cells[i][0], cells[i][1], &text), what);
        snprintf(what, sizeof what, "%s: a glyph is shorter than its row and at most 0.70 of it", name);
        check(text.glyph_h < lay.row_height && text.glyph_h <= 0.70f * lay.row_height, what);
        snprintf(what, sizeof what, "%s: rows are centred with clear space above and below", name);
        check(text.y_inset > 0.0f && near(text.y_inset * 2.0f + text.glyph_h, lay.row_height), what);
        snprintf(what, sizeof what, "%s: consecutive rows leave a gap between glyphs", name);
        check(text.y_inset * 2.0f >= 0.25f * lay.row_height, what);
        snprintf(what, sizeof what, "%s: the column pitch is 0.60 to 0.72 of the row", name);
        check(text.advance >= 0.60f * lay.row_height - 0.001f && text.advance <= 0.72f * lay.row_height + 0.001f, what);
        snprintf(what, sizeof what, "%s: a ROM glyph never outgrows its column", name);
        check((float)cells[i][0] * text.scale_x <= text.advance && (float)cells[i][1] * text.scale_y <= text.glyph_h + 0.01f,
              what);
        snprintf(what, sizeof what, "%s: padded inside the rails, with at least 60 columns", name);
        check(text.x0 > lay.text.x0 && text.x1 < lay.text.x1 && text.columns >= 60 &&
                  (float)text.columns * text.advance <= text.x1 - text.x0 + 0.01f,
              what);
    }
    const N64cConsoleRect rule = n64c_native_console_divider(&lay);
    check(rule.y1 - rule.y0 > 0.0f && rule.y1 - rule.y0 < 0.2f * lay.row_height &&
              rule.y0 > lay.text.y0 + (float)(N64C_CONSOLE_ROWS - 1) * lay.row_height + text.glyph_h &&
              rule.y1 < lay.text.y0 + (float)N64C_CONSOLE_ROWS * lay.row_height + text.y_inset,
          "a thin divider sits between the last output row and the prompt row");
    check(rule.x0 >= text.x0 - 0.01f && rule.x1 <= text.x1 + 0.01f, "the divider stays inside the text margins");
    check(text.x0 - lay.text.x0 >= 0.5f * lay.row_height, "the text keeps a clear left margin inside the rail");
    check(!n64c_native_console_text_metrics(&lay, 0, 24, &text) && !n64c_native_console_text_metrics(NULL, 24, 24, &text),
          "no cell or no layout gives no metrics");
}

/* Punctuation never comes from a ROM slot, and each stroke picture is the right one. */
static void punctuation(void) {
    for (unsigned code = 0x21; code <= 0x5f; ++code) {
        const int rom = n64c_native_console_glyph_from_rom(code);
        const int alnum = (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z');
        const uint8_t *rows = n64c_native_console_stroke_rows(code);
        check(rom == alnum, "only digits and capitals are read from the ROM font");
        check(rom ? rows == NULL : rows != NULL, "every other character has strokes and no ROM slot");
        if (rows) {
            int ink = 0;
            for (int r = 0; r < N64C_CONSOLE_STROKE_ROWS; ++r) {
                check((rows[r] & ~0x1f) == 0, "strokes stay inside five columns");
                ink |= rows[r];
            }
            check(ink != 0, "a stroke glyph draws something");
        }
    }
    const char *marks = "/_:=()><";
    for (const char *a = marks; *a; ++a) {
        check(!n64c_native_console_glyph_from_rom((unsigned char)*a), "the garbled marks are never read from the ROM");
        for (const char *b = a + 1; *b; ++b)
            check(memcmp(n64c_native_console_stroke_rows((unsigned char)*a),
                         n64c_native_console_stroke_rows((unsigned char)*b), N64C_CONSOLE_STROKE_ROWS) != 0,
                  "each mark has its own picture");
    }
    const uint8_t *under = n64c_native_console_stroke_rows('_');
    int only_bottom = under[N64C_CONSOLE_STROKE_ROWS - 1] == 0x1f;
    for (int r = 0; r < N64C_CONSOLE_STROKE_ROWS - 1; ++r)
        only_bottom = only_bottom && under[r] == 0;
    check(only_bottom, "'_' is a single bottom line, never '(R)'");
    const uint8_t *slash = n64c_native_console_stroke_rows('/');
    int diagonal = 1;
    for (int r = 1; r < N64C_CONSOLE_STROKE_ROWS - 1; ++r)
        diagonal = diagonal && slash[r] == (1u << (r - 1));
    check(diagonal, "'/' is one stroke leaning right, never '*'");
    const uint8_t *colon = n64c_native_console_stroke_rows(':');
    const uint8_t *equals = n64c_native_console_stroke_rows('=');
    check(colon[1] == 0x0c && colon[2] == 0x0c && colon[4] == 0x0c && colon[5] == 0x0c && colon[3] == 0 && colon[0] == 0,
          "':' is two dots");
    check(equals[2] == 0x1f && equals[4] == 0x1f && equals[3] == 0 && equals[0] == 0 && equals[6] == 0,
          "'=' is two bars, never '#'");
    for (int r = 0; r < N64C_CONSOLE_STROKE_ROWS; ++r) {
        uint8_t mirrored = 0;
        for (int c = 0; c < N64C_CONSOLE_STROKE_COLS; ++c)
            if (n64c_native_console_stroke_rows('(')[r] & (1u << c))
                mirrored |= (uint8_t)(1u << (N64C_CONSOLE_STROKE_COLS - 1 - c));
        check(mirrored == n64c_native_console_stroke_rows(')')[r], "'(' is the mirror of ')', never ')' itself");
        mirrored = 0;
        for (int c = 0; c < N64C_CONSOLE_STROKE_COLS; ++c)
            if (n64c_native_console_stroke_rows('<')[r] & (1u << c))
                mirrored |= (uint8_t)(1u << (N64C_CONSOLE_STROKE_COLS - 1 - c));
        check(mirrored == n64c_native_console_stroke_rows('>')[r], "'>' is the mirror of '<', never '\"'");
    }
    check(n64c_native_console_stroke_rows('(')[3] == 0x08 && n64c_native_console_stroke_rows('>')[3] == 0x01,
          "'(' opens to the right and '>' points right");
}

int main(void) {
    text_layout(1920.0f, 1080.0f, "16:9");
    text_layout(1024.0f, 768.0f, "4:3");
    text_layout(2560.0f, 1080.0f, "21:9");
    punctuation();
    geometry(1024.0f, 768.0f, "4:3");
    geometry(1920.0f, 1080.0f, "16:9");
    geometry(2560.0f, 1080.0f, "21:9");

    N64cConsoleLayout wide, normal;
    n64c_native_console_layout(1920.0f, 1080.0f, 1.0f, &normal);
    n64c_native_console_layout(2560.0f, 1080.0f, 1.0f, &wide);
    check(near(wide.edge, normal.edge) && near(wide.row_height, normal.row_height) &&
              near(wide.grip.x1 - wide.grip.x0, normal.grip.x1 - normal.grip.x0) && near(normal.edge, 21.0f) &&
              near(normal.lip_height, 22.5f),
          "the edges, lip and grip depend on the height alone (21 px edges at 1080p), so the aspect only widens the panel");
    check(!n64c_native_console_layout(0.0f, 1080.0f, 1.0f, &wide) &&
              !n64c_native_console_layout(1920.0f, 0.0f, 1.0f, &wide) &&
              !n64c_native_console_layout(1920.0f, 1080.0f, 1.0f, NULL),
          "a target with no size or no result is refused");

    /* The slide. */
    const double slide = n64c_native_console_slide_seconds();
    check(slide > 0.0, "a slide takes time");
    check(n64c_native_console_step(0.0f, true, slide * 0.5) == 0.5f, "open moves up at a steady rate");
    check(n64c_native_console_step(0.0f, true, slide * 10.0) == 1.0f, "and stops at fully open");
    check(n64c_native_console_step(1.0f, false, slide * 0.25) == 0.75f, "closed moves down");
    check(n64c_native_console_step(0.25f, false, slide * 10.0) == 0.0f, "and stops at closed");
    check(n64c_native_console_ease(0.0f) == 0.0f && n64c_native_console_ease(1.0f) == 1.0f &&
              near(n64c_native_console_ease(0.5f), 0.5f) && n64c_native_console_ease(0.25f) < 0.25f &&
              n64c_native_console_ease(-3.0f) == 0.0f && n64c_native_console_ease(3.0f) == 1.0f,
          "the ease runs 0 to 1 and slows at the ends");

    /* The font cache: the console asks for what it lacks only while it is wanted. */
    char missing[96];
    check(!n64c_native_console_wanted() && n64c_native_console_missing_glyphs(0, missing, sizeof missing) == 0,
          "a closed console asks for no glyphs");
    check(native_font_missing_glyphs(0, missing, sizeof missing) == 36 && missing[0] == '0' && missing[35] == 'Z' &&
              native_font_missing_glyphs(0, missing, 1) == 0 && native_font_missing_glyphs(0, NULL, 8) == 0,
          "a page asks what the cache lacks with no console open: the digits and capitals, and nothing for no room");
    n64c_native_console_set(true, "AB\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n]A_");
    check(n64c_native_console_wanted(), "an open console is wanted");
    const size_t lacking = n64c_native_console_missing_glyphs(0, missing, sizeof missing);
    check(lacking == 36 && missing[0] == '0' && missing[lacking - 1] == 'Z' && !strchr(missing, '_') &&
              !strchr(missing, '/'),
          "an empty font cache lacks the digits and capitals, the only ROM glyphs the console reads");
    const uint8_t texels[8] = {0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f};
    for (unsigned code = 0x21; code <= 0x5f; ++code)
        n64c_native_font_remember(0, code, texels, 4, 4);
    check(n64c_native_console_missing_glyphs(0, missing, sizeof missing) == 0 &&
              native_font_missing_glyphs(0, missing, sizeof missing) == 0 &&
              native_font_missing_glyphs(1, missing, sizeof missing) == lacking,
          "a whole cache lacks none, and the page's scan reads the same cache per language");
    check(n64c_native_console_missing_glyphs(1, missing, sizeof missing) == lacking, "the cache is per language");
    n64c_native_console_missing_glyphs(0, missing, sizeof missing);

    /* The draws. */
    N64cNativeConsole *console = n64c_native_console_open();
    check(console != NULL, "the console opens");
    check(!n64c_native_console_emit(NULL, 100.0f, 100.0f, 0.0, sink, NULL) &&
              !n64c_native_console_emit(console, 100.0f, 100.0f, 0.0, NULL, NULL),
          "no console or no sink is refused");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, 0.0, sink, NULL) && draws == 0,
          "the first frame of an open console has not slid in yet");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 0.75, sink, NULL), "a sliding frame is drawn");
    const int sliding = draws;
    check(sliding >= 6, "a frame draws the fill, both edges, the lip, its hairline and the grip bar");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 4.0, sink, NULL), "the open frame is drawn");
    check(draws == 6 + 1 + 4, "six skin draws, the divider, and one text draw for each of A, B, ] and the caret");
    check(n64c_native_console_columns() > 0 && n64c_native_console_columns() < 200, "the row width is reported");
    check(!n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 5.0, refusing_sink, NULL),
          "a sink that refuses fails the frame");

    n64c_native_console_set(false, NULL);
    check(n64c_native_console_wanted(), "a closing console is still wanted while it slides away");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 5.5, sink, NULL) && draws > 5,
          "it keeps its text while it slides away");
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 20.0, sink, NULL), "the last frame of the slide");
    draws = 0;
    check(n64c_native_console_emit(console, 1920.0f, 1080.0f, slide * 21.0, sink, NULL) && draws == 0 &&
              !n64c_native_console_wanted(),
          "closed and slid away it draws nothing and is no longer wanted");
    n64c_native_console_close(console);

    if (failures)
        return EXIT_FAILURE;
    puts("native console ok");
    return EXIT_SUCCESS;
}
