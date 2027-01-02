/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEXT_H
#define UI_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/render.h"
#include "motech/status.h"
#include "renderer/r_glyph_atlas.h"

/**
 * @module Menu text over the archive font of the menu resource.
 *
 * A font is one atlas per style bank, each a grid of 16 columns and 6 rows that holds the characters 32 to 127 row by
 * row, every cell the same size with a clear gutter of UI_FONT_GUTTER texels on each side, every glyph left aligned at the
 * top of its cell. The packs hold plain grids, and the assets add the gutters as they load one. The metrics file holds the
 * archive record: 96 signed glyph widths, 96 signed baseline offsets, then the letter spacing, the line height, the
 * vertical offset and the bank count. A line is measured by the archive rule, the sum of its glyph widths plus the letter
 * spacing times one less than its glyphs, with no pair kerning.
 *
 * A line is UTF-8 and always draws: qcommon/com_letters.h gives what the font has for each of its letters, in the end a question
 * mark. The font has the characters of ASCII. The lettering has one case, so a small letter measures and draws as its capital. A
 * font of the cartridges eu-x and de has the accented capitals in the cells of the small letters, which it shows by an À that
 * rises above its A.
 */

/** The columns of the atlas grid. */
constexpr unsigned UI_FONT_COLUMNS = 16;
/** The rows of the atlas grid. */
constexpr unsigned UI_FONT_ROWS = 6;
/** The clear texels on each side of a cell: no filtered glyph shows a part of the next cell. */
constexpr unsigned UI_FONT_GUTTER = R_GLYPH_GUTTER;
/** The first character of the atlas. */
constexpr unsigned UI_FONT_FIRST = 32;
/** The characters of the atlas, which is the glyph count of the metrics file. */
constexpr unsigned UI_FONT_COUNT = 96;
/** The most style banks a font holds. */
constexpr unsigned UI_FONT_BANKS_MAX = 16;
/** The bytes of a metrics file: widths, baseline offsets, then four little endian 16 bit values. */
constexpr size_t UI_FONT_METRICS_BYTES = UI_FONT_COUNT * 2 + 4 * 2;

/** Which bank of the font a line draws from: the number of the bank. The thin font holds more banks than the menu font. */
typedef enum UI_FontStyle {
    UI_FONT_STYLE_NORMAL = 0,
    UI_FONT_STYLE_HIGHLIGHT = 1,
    UI_FONT_STYLE_THIN_GOLD = 5,  /* the gold words of a bay */
    UI_FONT_STYLE_THIN_WHITE = 6, /* the white name under a page */
    UI_FONT_STYLE_LAST = 15       /* the last bank a font may hold, UI_FONT_BANKS_MAX less one */
} UI_FontStyle;

/** The first bank of the thin font, which holds the white words on the strap of a console. */
enum { UI_FONT_STYLE_THIN_STRAP = 0 };

/**
 * The archive record of a font.
 * @behavior Holds what the 32 byte font record and the 96 glyph records of the archive say.
 * @invariant bank_count is at least 1 and at most UI_FONT_BANKS_MAX and line_height is above 0.
 */
typedef struct UI_FontMetrics {
    int8_t widths[UI_FONT_COUNT];
    int8_t baselines[UI_FONT_COUNT];
    int16_t letter_spacing;
    int16_t line_height;
    int16_t vertical_offset;
    int16_t bank_count;
} UI_FontMetrics;

/**
 * A box a line is laid out in.
 * @behavior Holds the left, top, right and bottom edge in target pixels.
 * @invariant A usable box has x1 above x0 and y1 above y0.
 */
typedef struct UI_TextBox {
    float x0, y0, x1, y1;
} UI_TextBox;

/** Where a line sits across its box. */
typedef enum UI_TextAlign { UI_TEXT_LEFT = 0, UI_TEXT_CENTRE, UI_TEXT_RIGHT } UI_TextAlign;

/**
 * A font over borrowed bank atlases.
 * @behavior Knows the cell size of the grid and the archive metrics of every glyph.
 * @invariant The atlases outlive the font, share one size and are a whole number of cells with their gutters. No glyph is
 *            wider than a cell, whose size does not count its gutter.
 */
typedef struct UI_Font {
    const MoTechImage *banks[UI_FONT_BANKS_MAX];
    UI_FontMetrics metrics;
    uint32_t cell_w;
    uint32_t cell_h;
    uint32_t accents; /* the accented capitals it has, one bit for each slot of com_letters.h from COM_SLOT_FIRST on */
} UI_Font;

/**
 * Reads a metrics file.
 * @behavior Decodes the bytes of a data/ui_menu_font.bin style file into the record.
 * @invariant Returns MOTECH_ERR_FORMAT for a size other than UI_FONT_METRICS_BYTES, a bank count outside 1 to
 *            UI_FONT_BANKS_MAX or a line height that is not above 0. Nothing is written on failure.
 */
int UI_FontMetricsDecode(const uint8_t *bytes, size_t size, UI_FontMetrics *out);

/**
 * Binds a font to its bank atlases and its metrics.
 * @behavior Computes the cell size from the size of the atlas and its gutters and copies the metrics.
 * @invariant Returns MOTECH_ERR_INVALID for a missing atlas, MOTECH_ERR_FORMAT for atlases that differ in size, are not a
 *            whole number of cells with their gutters, a glyph wider than its cell, or metrics that break their invariant.
 */
int UI_FontInit(UI_Font *font, const MoTechImage *const banks[], const UI_FontMetrics *metrics);

/**
 * Tells whether a font has a cell for a letter. It is a Com_FontHas.
 * @param font A bound UI_Font, or nullptr while no font is bound.
 * @param letter The code point.
 * @return True for ASCII from the space on, and for an accented letter the font has a picture of.
 */
bool UI_FontHas(const void *font, uint32_t letter);

/**
 * The width of a line.
 * @behavior Sums the signed glyph widths of the line plus the letter spacing times one less than the glyph count,
 *           scaled from archive pixels to a line whose glyph box is glyph_h target pixels tall: the scale is glyph_h over
 *           the line height.
 * @invariant Returns a negative value for a missing font and a glyph height that is not above zero. An empty line is 0.
 */
float UI_TextMeasure(const UI_Font *font, const char *line, float glyph_h);

/**
 * Where a line lands.
 * @behavior The box height is the glyph box, lineHeight tall at the scale, so the scale is the box height over the line
 *           height. The line is centred in the box by the archive rule, top = mid - verticalOffset * scale - lineHeight *
 *           0.5 * scale, and each glyph draws at top + its baseline offset * scale. Left and top are whole target pixels.
 * @invariant Returns MOTECH_ERR_INVALID for an empty box, an empty line or a font with no cells and MOTECH_ERR_FULL for a line
 *            wider than the box. A line is never squeezed.
 */
int UI_TextLayout(const UI_Font *font, const char *line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                  float *glyph_h, float *top);

/**
 * How far a centred line has to move right for its ink, not its advances, to stand in the middle.
 * @behavior Reads the clear columns of the glyphs from the atlas of the style's bank, at a glyph box glyph_h target pixels
 *           tall. Writes a negative value for a line to move left and 0 for a line with no ink.
 * @invariant Returns MOTECH_ERR_INVALID for a missing font, line or place for the shift, a glyph height that is not above zero
 *            or a style whose bank the font does not hold. Nothing is written then.
 */
int UI_TextInkShift(const UI_Font *font, const char *line, UI_FontStyle style, float glyph_h, float *shift);

/**
 * Draws a line from the normal bank.
 * @behavior Calls UI_TextEmitStyle with UI_FONT_STYLE_NORMAL.
 * @invariant As UI_TextEmitStyle.
 */
int UI_TextEmit(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                UI_TextAlign align, MoTechColor color);

/**
 * Draws a line from a style bank.
 * @behavior Emits one draw_quad per inked glyph through the renderer table, tinted by the one color, each glyph at
 *           its baseline offset and each edge at a whole target pixel. The style is the number of the bank.
 * @invariant Returns MOTECH_ERR_FULL for a line that does not fit its box and MOTECH_ERR_INVALID for a style whose bank the font
 *            does not hold. Nothing is drawn then.
 */
int UI_TextEmitStyle(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                     UI_TextAlign align, UI_FontStyle style, MoTechColor color);

/** One more than the letters UI_TextEmitClipped draws of a line. */
constexpr size_t UI_TEXT_CLIP_MAX = 256;

/**
 * Draws a line cut to fit its box, for a log or a status caption whose words the game does not control.
 * @behavior Drops whole letters from the end of the line, or from its start when keep_tail is set, until the line fits the box,
 *           and draws what is left from the normal bank. A line of UI_TEXT_CLIP_MAX letters or more keeps its first or, with
 *           keep_tail, its last UI_TEXT_CLIP_MAX - 1.
 * @invariant Returns MOTECH_ERR_INVALID for a missing font, renderer or line or an unusable box. A line of which nothing
 *            fits draws nothing and is MOTECH_OK. A menu row never calls this: it fails with MOTECH_ERR_FULL instead.
 */
int UI_TextEmitClipped(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                       UI_TextAlign align, MoTechColor color, bool keep_tail);

#endif
