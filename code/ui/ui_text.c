/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_text.c
 * @brief Menu text drawn from the archive font banks through the renderer table, one glyph at a time.
 */
#include "ui_text.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#include "motech/text_run.h"
#include "qcommon/com_letters.h"

/** A line, or the part of one that is drawn. */
typedef struct Line {
    const char *bytes;
    size_t size;
} Line;

/* The cells of the lines read before. The accents of a font are all of it that a cell depends on, so fonts share their lines. */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static MoTechTextCache g_lines;

/**
 * Finds the accented capitals of the cartridges eu-x and de in the cells of the small letters. A font has them when its À starts
 * above its A. The American font has no accent there.
 * @param metrics the archive record
 * @return one bit for each slot with a picture, none for a font without them
 */
static uint32_t accents_of(const UI_FontMetrics *metrics)
{
    static constexpr unsigned PLAIN = 'A' - UI_FONT_FIRST, GRAVE = 'f' - UI_FONT_FIRST;
    if (metrics->widths[GRAVE] <= 0 || metrics->baselines[GRAVE] >= metrics->baselines[PLAIN])
        return 0;
    uint32_t accents = 0;
    for (unsigned slot = COM_SLOT_FIRST; slot <= COM_SLOT_U_GRAVE; slot++)
        if (metrics->widths[slot - UI_FONT_FIRST] > 0)
            accents |= 1U << (slot - COM_SLOT_FIRST);
    return accents;
}

/**
 * Finds the cell of a letter.
 * @param font the font
 * @param letter the letter
 * @return the cell, or UI_FONT_COUNT for a letter the font has no picture for
 */
static unsigned cell_of(const UI_Font *font, uint32_t letter)
{
    if (letter >= 'a' && letter <= 'z')
        return letter - 'a' + 'A' - UI_FONT_FIRST;
    if (letter < UI_FONT_FIRST + UI_FONT_COUNT)
        return letter < UI_FONT_FIRST ? UI_FONT_COUNT : letter - UI_FONT_FIRST;
    const unsigned slot = letter == COM_U_GRAVE ? COM_SLOT_U_GRAVE : Com_SlotOf(letter);
    const bool accented = slot != 0 && font && (font->accents >> (slot - COM_SLOT_FIRST) & 1U);
    return accented ? slot - UI_FONT_FIRST : UI_FONT_COUNT;
}

bool UI_FontHas(const void *font, uint32_t letter)
{
    return cell_of(font, letter) != UI_FONT_COUNT;
}

/** The cell of a space, which draws nothing. */
constexpr uint8_t BLANK_CELL = ' ' - UI_FONT_FIRST;

/**
 * Reads a line into the cell of each letter, one byte each (MoTechTextMakeFn).
 * @param context the font
 * @param cells receives the cells
 * @param line the line
 * @return MOTECH_OK or MOTECH_ERR_NOMEM
 */
static int cells_make(void *context, MoTechTextRun *cells, const MoTechTextKey *line)
{
    static_assert(UI_FONT_COUNT <= UINT8_MAX, "a cell fits a byte");
    const UI_Font *const font = context;
    Com_Letters letters = Com_LettersOf(line->text, line->size, UI_FontHas, font);
    for (uint32_t letter = 0; Com_LettersTake(&letters, &letter);) {
        const uint8_t cell = (uint8_t)cell_of(font, letter);
        if (motech_text_run_push(cells, &cell, sizeof cell) != MOTECH_OK)
            return MOTECH_ERR_NOMEM;
    }
    return MOTECH_OK;
}

/**
 * Gives the cells of a line. The caller holds g_lock until it is done with them.
 * @param font the font
 * @param line the line
 * @return the run, whose items are one byte a letter
 */
static const MoTechTextRun *cells_of(const UI_Font *font, Line line)
{
    const MoTechTextKey key = {.tag = font->accents, .text = line.bytes, .size = line.size};
    return motech_text_cache_read(&g_lines, &key, cells_make, (void *)(uintptr_t)font);
}

/**
 * Sums a line in archive pixels by the archive rule: the signed glyph widths plus the letter spacing once between each
 * pair of glyphs, no pair kerning. A negative spacing can sum below zero: that width is zero.
 * @param font the font
 * @param line the line
 * @param width receives the width, never negative
 * @return MOTECH_OK or MOTECH_ERR_NOMEM
 */
static int archive_width(const UI_Font *font, Line line, float *width)
{
    int64_t total = 0;
    pthread_mutex_lock(&g_lock);
    const MoTechTextRun *const run = cells_of(font, line);
    const uint8_t *const cells = run->items;
    for (size_t i = 0; i < run->count; i++)
        total += font->metrics.widths[cells[i]];
    if (run->count > 1)
        total += (int64_t)font->metrics.letter_spacing * (int64_t)(run->count - 1);
    const int status = run->status;
    pthread_mutex_unlock(&g_lock);
    *width = total > 0 ? (float)total : 0.0f;
    return status;
}

/**
 * Reads one little endian signed 16 bit value.
 * @param p the two bytes
 * @return the value
 */
static int16_t get_i16(const uint8_t *p)
{
    return (int16_t)(uint16_t)((unsigned)p[0] | (unsigned)p[1] << 8u);
}

/**
 * Says whether a record keeps its invariant.
 * @param metrics the record
 * @return true when the bank count and the line height are usable
 */
static bool metrics_usable(const UI_FontMetrics *metrics)
{
    return metrics->bank_count >= 1 && metrics->bank_count <= (int16_t)UI_FONT_BANKS_MAX && metrics->line_height > 0;
}

/**
 * Reads a metrics file.
 * @param bytes the file
 * @param size its length
 * @param out receives the record
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_FontMetricsDecode(const uint8_t *bytes, size_t size, UI_FontMetrics *out)
{
    if (!bytes || !out)
        return MOTECH_ERR_INVALID;
    if (size != UI_FONT_METRICS_BYTES)
        return MOTECH_ERR_FORMAT;
    UI_FontMetrics m;
    memcpy(m.widths, bytes, UI_FONT_COUNT);
    memcpy(m.baselines, bytes + UI_FONT_COUNT, UI_FONT_COUNT);
    const uint8_t *tail = bytes + (size_t)UI_FONT_COUNT * 2u;
    m.letter_spacing = get_i16(tail);
    m.line_height = get_i16(tail + 2);
    m.vertical_offset = get_i16(tail + 4);
    m.bank_count = get_i16(tail + 6);
    if (!metrics_usable(&m))
        return MOTECH_ERR_FORMAT;
    *out = m;
    return MOTECH_OK;
}

/**
 * Reads the size of a cell from an atlas with gutters.
 * @param atlas the atlas
 * @param cell_w receives the width of a cell without its gutter
 * @param cell_h receives the height of a cell without its gutter
 * @return false for an atlas that is not a whole number of cells or whose cells are gutters alone
 */
static bool cell_size(const MoTechImage *atlas, uint32_t *cell_w, uint32_t *cell_h)
{
    if (atlas->width % UI_FONT_COLUMNS != 0 || atlas->height % UI_FONT_ROWS != 0)
        return false;
    const uint32_t pitch_w = atlas->width / UI_FONT_COLUMNS, pitch_h = atlas->height / UI_FONT_ROWS;
    if (pitch_w <= 2u * UI_FONT_GUTTER || pitch_h <= 2u * UI_FONT_GUTTER)
        return false;
    *cell_w = pitch_w - 2u * UI_FONT_GUTTER;
    *cell_h = pitch_h - 2u * UI_FONT_GUTTER;
    return true;
}

/**
 * Binds a font to its bank atlases and its metrics.
 * @param font the font
 * @param banks the atlases, one per bank
 * @param metrics the archive record
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_FontInit(UI_Font *font, const MoTechImage *const banks[], const UI_FontMetrics *metrics)
{
    if (!font || !banks || !metrics)
        return MOTECH_ERR_INVALID;
    if (!metrics_usable(metrics))
        return MOTECH_ERR_FORMAT;
    for (int16_t b = 0; b < metrics->bank_count; b++)
        if (!banks[b] || !banks[b]->rgba)
            return MOTECH_ERR_INVALID;
    const MoTechImage *first = banks[0];
    uint32_t cell_w = 0, cell_h = 0;
    if (!cell_size(first, &cell_w, &cell_h))
        return MOTECH_ERR_FORMAT;
    for (int16_t b = 1; b < metrics->bank_count; b++)
        if (banks[b]->width != first->width || banks[b]->height != first->height)
            return MOTECH_ERR_FORMAT;
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        if (metrics->widths[i] > (int)cell_w)
            return MOTECH_ERR_FORMAT;
    /* Built aside: the banks and the metrics may be the font's own, bound again. */
    UI_Font bound = {.metrics = *metrics, .cell_w = cell_w, .cell_h = cell_h, .accents = accents_of(metrics)};
    for (int16_t b = 0; b < metrics->bank_count; b++)
        bound.banks[b] = banks[b];
    *font = bound;
    return MOTECH_OK;
}

/**
 * Measures a line for a glyph box height.
 * @param font the font
 * @param line the line
 * @param glyph_h the glyph box height in target pixels, the line height at the row's scale
 * @return the width in target pixels, or a negative value when the line cannot be measured
 */
float UI_TextMeasure(const UI_Font *font, const char *line, float glyph_h)
{
    const bool bound = font && font->metrics.line_height > 0;
    const bool sized = glyph_h > 0.0f && isfinite(glyph_h);
    if (!bound || !line || !sized)
        return -1.0f;
    float width;
    if (archive_width(font, (Line){line, strlen(line)}, &width) != MOTECH_OK)
        return -1.0f;
    return width * glyph_h / (float)font->metrics.line_height;
}

/**
 * Says whether a font can lay a line out.
 * @param font the font, may be nullptr
 * @return true for a font bound to cells with a line height
 */
static bool font_laid(const UI_Font *font)
{
    if (!font)
        return false;
    return font->cell_w && font->cell_h && font->metrics.line_height > 0;
}

/**
 * Says whether every place a layout is written to is given.
 * @param left the left
 * @param scale the scale
 * @param glyph_h the glyph box height
 * @param top the top
 * @return true when none is nullptr
 */
static bool layout_wanted(const float *left, const float *scale, const float *glyph_h, const float *top)
{
    const bool placed = left && top;
    const bool sized = scale && glyph_h;
    return placed && sized;
}

/**
 * Says whether a box holds text.
 * @param box the box
 * @param box_w its width
 * @param box_h its height
 * @return true for a finite box of a positive size
 */
static bool box_usable(UI_TextBox box, float box_w, float box_h)
{
    const bool positive = box_w > 0.0f && box_h > 0.0f;
    const bool finite_size = isfinite(box_w) && isfinite(box_h);
    const bool finite_origin = isfinite(box.x0) && isfinite(box.y0);
    return positive && finite_size && finite_origin;
}

/**
 * Lays a line out in a box: fills the left edge, the scale, the glyph box height and the top the line is drawn with.
 * @param font the font
 * @param line the line
 * @param box the box
 * @param align the align
 * @param left the left
 * @param scale the scale
 * @param glyph_h the glyph box height
 * @param top the top
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int line_layout(const UI_Font *font, Line line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                       float *glyph_h, float *top)
{
    if (!font_laid(font) || line.size == 0 || (unsigned)align > (unsigned)UI_TEXT_RIGHT)
        return MOTECH_ERR_INVALID;
    const float box_w = box.x1 - box.x0, box_h = box.y1 - box.y0;
    if (!box_usable(box, box_w, box_h))
        return MOTECH_ERR_INVALID;
    float archive;
    const int summed = archive_width(font, line, &archive);
    if (summed != MOTECH_OK)
        return summed;
    const float lh = (float)font->metrics.line_height;
    const float s = box_h / lh;
    const float used = archive * s;
    if (used > box_w + 0.001f)
        return MOTECH_ERR_FULL;
    const float mid = box.y0 + box_h * 0.5f;
    *scale = s;
    *glyph_h = box_h;
    *top = roundf(mid - (float)font->metrics.vertical_offset * s - lh * 0.5f * s);
    float start;
    if (align == UI_TEXT_CENTRE)
        start = box.x0 + (box_w - used) * 0.5f;
    else
        start = align == UI_TEXT_RIGHT ? box.x1 - used : box.x0;
    *left = roundf(start);
    return MOTECH_OK;
}

/**
 * Lays out a whole line.
 * @param font the font
 * @param line the line
 * @param box the box
 * @param align the align
 * @param left the left
 * @param scale the scale
 * @param glyph_h the glyph box height
 * @param top the top
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextLayout(const UI_Font *font, const char *line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                  float *glyph_h, float *top)
{
    if (!line || !layout_wanted(left, scale, glyph_h, top))
        return MOTECH_ERR_INVALID;
    return line_layout(font, (Line){line, strlen(line)}, box, align, left, scale, glyph_h, top);
}

/**
 * Picks the bank a style draws from. A style is the number of its bank.
 * @param font the font
 * @param style the style
 * @return the bank index, or a negative value when the font has no bank for the style
 */
static int bank_of(const UI_Font *font, UI_FontStyle style)
{
    const int bank = (int)style;
    return bank >= 0 && bank < font->metrics.bank_count ? bank : -1;
}

/**
 * Finds the first texel of a cell in an atlas with gutters.
 * @param font the font
 * @param index the cell
 * @param x receives the column
 * @param y receives the row
 */
static void cell_origin(const UI_Font *font, unsigned index, uint32_t *x, uint32_t *y)
{
    *x = index % UI_FONT_COLUMNS * (font->cell_w + 2u * UI_FONT_GUTTER) + UI_FONT_GUTTER;
    *y = index / UI_FONT_COLUMNS * (font->cell_h + 2u * UI_FONT_GUTTER) + UI_FONT_GUTTER;
}

/**
 * Says whether a column of the drawn part of a glyph holds any ink.
 * @param font the font
 * @param atlas the bank
 * @param index the cell
 * @param column the column of the cell
 * @return true when a texel of it is not clear
 */
static bool column_inked(const UI_Font *font, const MoTechImage *atlas, unsigned index, unsigned column)
{
    uint32_t x, y;
    cell_origin(font, index, &x, &y);
    for (uint32_t row = 0; row < font->cell_h; row++)
        if (atlas->rgba[4u * ((size_t)(y + row) * atlas->width + x + column) + 3u])
            return true;
    return false;
}

int UI_TextInkShift(const UI_Font *font, const char *line, UI_FontStyle style, float glyph_h, float *shift)
{
    const bool sized = glyph_h > 0.0f && isfinite(glyph_h);
    const bool given = line && shift;
    const bool usable = font_laid(font) && sized;
    if (!given || !usable || bank_of(font, style) < 0)
        return MOTECH_ERR_INVALID;
    const MoTechImage *atlas = font->banks[bank_of(font, style)];
    const Line whole = {line, strlen(line)};
    float archive;
    const int summed = archive_width(font, whole, &archive);
    if (summed != MOTECH_OK)
        return summed;
    float pen = 0.0f, first = INFINITY, last = -INFINITY;
    pthread_mutex_lock(&g_lock);
    const MoTechTextRun *const run = cells_of(font, whole);
    const uint8_t *const cells = run->items;
    for (size_t i = 0; i < run->count; i++) {
        const unsigned index = cells[i];
        const int wide = index == BLANK_CELL ? 0 : font->metrics.widths[index];
        for (int column = 0; column < wide; column++) {
            if (!column_inked(font, atlas, index, (unsigned)column))
                continue;
            first = fminf(first, pen + (float)column);
            last = fmaxf(last, pen + (float)column + 1.0f);
        }
        pen += (float)font->metrics.widths[index] + (float)font->metrics.letter_spacing;
    }
    const int status = run->status;
    pthread_mutex_unlock(&g_lock);
    if (status != MOTECH_OK)
        return status;
    const float off = last > first ? archive - first - last : 0.0f;
    *shift = 0.5f * off * glyph_h / (float)font->metrics.line_height;
    return MOTECH_OK;
}

/**
 * Emits the glyphs of a line from a style bank through the renderer table, one draw_quad per inked glyph. A quad shows
 * its whole cell, whose gutter keeps the filter off the next one. The renderer draws no text of this module in draw_quad.
 * @param font the font
 * @param renderer the renderer
 * @param line the line
 * @param box the box
 * @param align the align
 * @param style the style bank
 * @param color the one tint
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int line_emit(const UI_Font *font, const MoTechRendererApi *renderer, Line line, UI_TextBox box, UI_TextAlign align,
                     UI_FontStyle style, MoTechColor color)
{
    const int bank = bank_of(font, style);
    if (bank < 0)
        return MOTECH_ERR_INVALID;
    float left, scale, gh, top;
    const int laid = line_layout(font, line, box, align, &left, &scale, &gh, &top);
    if (laid != MOTECH_OK)
        return laid;
    float pen = 0.0f;
    pthread_mutex_lock(&g_lock);
    const MoTechTextRun *const run = cells_of(font, line);
    const uint8_t *const cells = run->items;
    int drawn = run->status;
    for (size_t i = 0; drawn == MOTECH_OK && i < run->count; i++) {
        const unsigned index = cells[i];
        const float ink = (float)font->metrics.widths[index];
        if (index != BLANK_CELL && ink > 0.0f) {
            uint32_t cell_x, cell_y;
            cell_origin(font, index, &cell_x, &cell_y);
            const float src_x = (float)cell_x, src_y = (float)cell_y;
            const float base = (float)font->metrics.baselines[index];
            const float x0 = roundf(left + pen * scale);
            const float x1 = roundf(left + (pen + ink) * scale);
            const float y0 = roundf(top + base * scale);
            const float cell_h = (float)font->cell_h;
            const MoTechQuad quad = {
                .dst = {x0, y0, x1 - x0, roundf(top + (base + cell_h) * scale) - y0},
                .src = {src_x, src_y, ink, cell_h},
                .image = font->banks[bank],
                .color = color,
            };
            drawn = renderer->draw_quad(renderer->self, &quad);
        }
        pen += (float)font->metrics.widths[index] + (float)font->metrics.letter_spacing;
    }
    pthread_mutex_unlock(&g_lock);
    return drawn;
}

/**
 * Draws a whole line from a style bank. An empty line draws nothing.
 * @param font the font
 * @param renderer the renderer
 * @param line the line
 * @param box the box
 * @param align the align
 * @param style the style bank
 * @param color the one tint
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextEmitStyle(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                     UI_TextAlign align, UI_FontStyle style, MoTechColor color)
{
    const bool drawing = renderer && renderer->draw_quad;
    if (!font || !drawing || !line)
        return MOTECH_ERR_INVALID;
    return line[0] == '\0' ? MOTECH_OK : line_emit(font, renderer, (Line){line, strlen(line)}, box, align, style, color);
}

/**
 * Emits one draw_quad per inked glyph from the normal bank, tinted by the color.
 * @param font the font
 * @param renderer the renderer
 * @param line the line
 * @param box the box
 * @param align the align
 * @param color the color
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextEmit(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                UI_TextAlign align, MoTechColor color)
{
    return UI_TextEmitStyle(font, renderer, line, box, align, UI_FONT_STYLE_NORMAL, color);
}

/**
 * Draws a line cut to fit its box.
 * @param font the font
 * @param renderer the renderer
 * @param line the line
 * @param box the box
 * @param align the align
 * @param color the color
 * @param keep_tail whether the end of the line stays and its start is cut
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextEmitClipped(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                       UI_TextAlign align, MoTechColor color, bool keep_tail)
{
    const bool given = font && renderer && line;
    const bool boxed = box.x1 > box.x0 && box.y1 > box.y0;
    if (!given || !boxed || !renderer->draw_quad)
        return MOTECH_ERR_INVALID;
    /* Where each letter starts, of the last ones when the line has more. */
    constexpr size_t MOST = UI_TEXT_CLIP_MAX - 1;
    size_t starts[MOST] = {0}, count = 0, end = 0;
    const size_t size = strlen(line);
    const size_t wanted = keep_tail ? SIZE_MAX : MOST; /* the tail is known once the whole line is read */
    while (end < size && count < wanted) {
        starts[count++ % MOST] = end;
        (void)Com_LetterNext(line, size, &end);
    }
    size_t first = count > MOST ? count - MOST : 0;
    while (first < count) {
        const size_t start = starts[first % MOST];
        const Line shown = {line + start, end - start};
        float left, scale, glyph_h, top;
        const int status = line_layout(font, shown, box, align, &left, &scale, &glyph_h, &top);
        if (status == MOTECH_OK)
            return line_emit(font, renderer, shown, box, align, UI_FONT_STYLE_NORMAL, color);
        if (status != MOTECH_ERR_FULL)
            return status;
        if (keep_tail)
            ++first;
        else
            end = starts[--count % MOST];
    }
    return MOTECH_OK;
}
