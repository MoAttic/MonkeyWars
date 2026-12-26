/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_text.c
 * @brief Menu text drawn from the archive font banks through the renderer table, one glyph at a time.
 */
#include "ui_text.h"

#include <math.h>
#include <string.h>

/**
 * Says whether a character is in the atlas.
 * @param c the character
 * @return true when the atlas holds it
 */
static bool in_atlas(unsigned char c)
{
    return c >= UI_FONT_FIRST && c < UI_FONT_FIRST + UI_FONT_COUNT;
}

/**
 * The glyph a character draws. The archive lettering has one case: only some lowercase slots hold ink, at widths of their
 * own, so both cases of a letter are the capital's glyph.
 * @param c a character of the atlas
 * @return the glyph index
 */
static unsigned glyph_of(unsigned char c)
{
    return (c >= 'a' && c <= 'z' ? (unsigned)(c - 'a' + 'A') : (unsigned)c) - UI_FONT_FIRST;
}

/**
 * Sums a line in archive pixels by the archive rule: the signed glyph widths plus the letter spacing once between each
 * pair of characters, no pair kerning. A negative spacing can sum below zero: that width is zero.
 * @param font the font
 * @param line the line
 * @param width receives the width, never negative; nothing is written on failure
 * @return false for a character outside the atlas
 */
static bool archive_width(const UI_Font *font, const char *line, float *width)
{
    int64_t total = 0;
    size_t count = 0;
    for (; line[count]; count++) {
        if (!in_atlas((unsigned char)line[count]))
            return false;
        total += font->metrics.widths[glyph_of((unsigned char)line[count])];
    }
    if (count > 1)
        total += (int64_t)font->metrics.letter_spacing * (int64_t)(count - 1);
    *width = total > 0 ? (float)total : 0.0f;
    return true;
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
    if (first->width == 0 || first->height == 0 || first->width % UI_FONT_COLUMNS != 0 ||
        first->height % UI_FONT_ROWS != 0)
        return MOTECH_ERR_FORMAT;
    for (int16_t b = 1; b < metrics->bank_count; b++)
        if (banks[b]->width != first->width || banks[b]->height != first->height)
            return MOTECH_ERR_FORMAT;
    const uint32_t cell_w = first->width / UI_FONT_COLUMNS;
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        if (metrics->widths[i] > (int)cell_w)
            return MOTECH_ERR_FORMAT;
    /* Built aside: the banks and the metrics may be the font's own, bound again. */
    UI_Font bound = {.metrics = *metrics, .cell_w = cell_w, .cell_h = first->height / UI_FONT_ROWS};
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
    if (!font || font->metrics.line_height <= 0 || !line || !(glyph_h > 0.0f) || !isfinite(glyph_h))
        return -1.0f;
    float width = 0.0f;
    if (!archive_width(font, line, &width))
        return -1.0f;
    return width * glyph_h / (float)font->metrics.line_height;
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
int UI_TextLayout(const UI_Font *font, const char *line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                  float *glyph_h, float *top)
{
    if (!font || !font->cell_w || !font->cell_h || font->metrics.line_height <= 0 || !line || line[0] == '\0' || !left ||
        !scale || !glyph_h || !top || (unsigned)align > (unsigned)UI_TEXT_RIGHT)
        return MOTECH_ERR_INVALID;
    const float box_w = box.x1 - box.x0, box_h = box.y1 - box.y0;
    if (!(box_w > 0.0f) || !(box_h > 0.0f) || !isfinite(box_w) || !isfinite(box_h) || !isfinite(box.x0) ||
        !isfinite(box.y0))
        return MOTECH_ERR_INVALID;
    float archive = 0.0f;
    if (!archive_width(font, line, &archive))
        return MOTECH_ERR_FORMAT;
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
 * Counts the pixel rows to leave off the foot of a glyph quad. The renderer blends each pixel from the texels around it, so
 * the last rows of a quad larger than its cell would read the glyph in the next row of the atlas. The archive inks no last
 * row or last column of a cell, so nothing of a glyph is lost and no other side can read a neighbour.
 * @param height the height the whole cell has on the target, in whole pixels
 * @param cell_h the height of the cell in texels
 * @return the rows, 0 for a cell drawn at its own size or smaller, always fewer than height
 */
static float foot_rows(float height, float cell_h)
{
    return fmaxf(ceilf(height / (2.0f * cell_h) - 0.5f), 0.0f);
}

/**
 * Emits the glyphs of a line from a style bank through the renderer table, one draw_quad per inked character.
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
    if (!font || !renderer || !renderer->draw_quad || !line)
        return MOTECH_ERR_INVALID;
    if (line[0] == '\0')
        return MOTECH_OK;
    const int bank = bank_of(font, style);
    if (bank < 0)
        return MOTECH_ERR_INVALID;
    float left, scale, gh, top;
    const int laid = UI_TextLayout(font, line, box, align, &left, &scale, &gh, &top);
    if (laid != MOTECH_OK)
        return laid;
    float pen = 0.0f;
    for (size_t i = 0; line[i]; i++) {
        const unsigned index = glyph_of((unsigned char)line[i]);
        const float ink = (float)font->metrics.widths[index];
        if (line[i] != ' ' && ink > 0.0f) {
            const float src_x = (float)((index % UI_FONT_COLUMNS) * font->cell_w);
            const unsigned row = index / UI_FONT_COLUMNS;
            const float src_y = (float)(row * font->cell_h);
            const float base = (float)font->metrics.baselines[index];
            const float x0 = roundf(left + pen * scale);
            const float x1 = roundf(left + (pen + ink) * scale);
            const float y0 = roundf(top + base * scale);
            const float cell_h = (float)font->cell_h;
            const float height = roundf(top + (base + cell_h) * scale) - y0, foot = foot_rows(height, cell_h);
            /* The picture and its place lose the same share, so every pixel that is left reads what it read before. */
            const float share = foot > 0.0f ? foot / height : 0.0f;
            const MoTechQuad quad = {
                .dst = {x0, y0, x1 - x0, height - foot},
                .src = {src_x, src_y, ink, cell_h - cell_h * share},
                .image = font->banks[bank],
                .color = color,
            };
            const int drawn = renderer->draw_quad(renderer->self, &quad);
            if (drawn != MOTECH_OK)
                return drawn;
        }
        pen += (float)font->metrics.widths[index] + (float)font->metrics.letter_spacing;
    }
    return MOTECH_OK;
}

/**
 * Emits one draw_quad per inked character from the normal bank, tinted by the color.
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
    if (!font || !renderer || !line || !(box.x1 > box.x0) || !(box.y1 > box.y0))
        return MOTECH_ERR_INVALID;
    char buffer[UI_TEXT_CLIP_MAX];
    size_t length = strlen(line);
    size_t first = 0;
    if (length >= sizeof buffer) {
        first = keep_tail ? length - (sizeof buffer - 1) : 0;
        length = sizeof buffer - 1;
    }
    for (size_t i = 0; i < length; i++)
        buffer[i] = in_atlas((unsigned char)line[first + i]) ? line[first + i] : '?';
    buffer[length] = '\0';
    char *start = buffer;
    int status = MOTECH_OK;
    while (length > 0) {
        float left, scale, glyph_h, top;
        status = UI_TextLayout(font, start, box, align, &left, &scale, &glyph_h, &top);
        if (status != MOTECH_ERR_FULL)
            break;
        if (keep_tail)
            start++;
        else
            buffer[length - 1] = '\0';
        length--;
    }
    if (length == 0)
        return MOTECH_OK;
    if (status != MOTECH_OK)
        return status;
    return UI_TextEmit(font, renderer, start, box, align, color);
}
