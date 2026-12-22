/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_text.c
 * @brief Menu text drawn from a PNG font atlas through the renderer table, one proportional glyph at a time.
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
 * Optical kerning factor for a glyph pair. The atlas already trims each glyph to its inked columns, so narrow glyphs
 * (I, i, !, .) and wide glyphs (M, m) keep their natural inked width without double scaling.
 * @param c the glyph
 * @param next the next character, or 0 at the end of the line
 * @return the factor of the advance
 */
static float pair_factor(char c, char next)
{
    switch (c) {
    case 'A':
    case 'a':
        return next == 'T' || next == 't' ? 0.8f : 1.0f;
    case 'L':
    case 'l':
        return next == 'T' || next == 't' ? 0.7f : 1.0f;
    default:
        return 1.0f;
    }
}

/**
 * The advance of a glyph in atlas pixels.
 * @param font the font
 * @param c the glyph, which is in the atlas
 * @param next the next character
 * @return the advance
 */
static float advance_of(const UI_Font *font, char c, char next)
{
    if (c == ' ')
        return font->space;
    return ((float)font->widths[(unsigned char)c - UI_FONT_FIRST] + font->tracking) * pair_factor(c, next);
}

/**
 * Sums a line in atlas pixels.
 * @param font the font
 * @param line the line
 * @return the width, or a negative value for a character outside the atlas
 */
static float atlas_width(const UI_Font *font, const char *line)
{
    float total = 0.0f;
    for (size_t i = 0; line[i]; i++) {
        if (!in_atlas((unsigned char)line[i]))
            return -1.0f;
        total += advance_of(font, line[i], line[i + 1]);
    }
    return total;
}

/**
 * Binds a font to an atlas and its glyph widths.
 * @param font the font
 * @param atlas the atlas
 * @param widths the inked columns of each character
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_FontInit(UI_Font *font, const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT])
{
    if (!font || !atlas || !atlas->rgba || !widths)
        return MOTECH_ERR_INVALID;
    if (atlas->width == 0 || atlas->height == 0 || atlas->width % UI_FONT_COLUMNS != 0 ||
        atlas->height % UI_FONT_ROWS != 0)
        return MOTECH_ERR_FORMAT;
    const uint32_t cell_w = atlas->width / UI_FONT_COLUMNS;
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        if (widths[i] > cell_w)
            return MOTECH_ERR_FORMAT;
    font->atlas = atlas;
    font->cell_w = cell_w;
    font->cell_h = atlas->height / UI_FONT_ROWS;
    memcpy(font->widths, widths, UI_FONT_COUNT);
    font->tracking = UI_FONT_TRACKING;
    font->space = UI_FONT_SPACE;
    return MOTECH_OK;
}

/**
 * Sets the spacing of a bound font.
 * @param font the font
 * @param tracking the gap after every glyph, in atlas pixels
 * @param space the advance of a space, in atlas pixels
 * @return MOTECH_OK or MOTECH_ERR_INVALID
 */
int UI_FontSetSpacing(UI_Font *font, float tracking, float space)
{
    if (!font || !(tracking >= 0.0f) || !(space > 0.0f))
        return MOTECH_ERR_INVALID;
    font->tracking = tracking;
    font->space = space;
    return MOTECH_OK;
}

/**
 * Measures a line for a glyph height.
 * @param font the font
 * @param line the line
 * @param glyph_h the glyph height in target pixels
 * @return the width in target pixels, or a negative value when the line cannot be measured
 */
float UI_TextMeasure(const UI_Font *font, const char *line, float glyph_h)
{
    if (!font || !font->cell_h || !line || !(glyph_h > 0.0f))
        return -1.0f;
    const float width = atlas_width(font, line);
    return width < 0.0f ? -1.0f : width * glyph_h / (float)font->cell_h;
}

/**
 * Lays a line out in a box: fills the left edge, the scale, the glyph height and the top the line is drawn with.
 * @param font the font
 * @param line the line
 * @param box the box
 * @param align the align
 * @param left the left
 * @param scale the scale
 * @param glyph_h the glyph h
 * @param top the top
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextLayout(const UI_Font *font, const char *line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                  float *glyph_h, float *top)
{
    if (!font || !font->cell_w || !font->cell_h || !line || line[0] == '\0' || !left || !scale || !glyph_h || !top)
        return MOTECH_ERR_INVALID;
    const float box_w = box.x1 - box.x0, box_h = box.y1 - box.y0;
    if (!(box_w > 0.0f) || !(box_h > 0.0f))
        return MOTECH_ERR_INVALID;
    const float atlas = atlas_width(font, line);
    if (atlas < 0.0f)
        return MOTECH_ERR_FORMAT;
    float s = box_h * UI_TEXT_CAPITAL / (float)font->cell_h;
    if (atlas * s > box_w)
        s = box_w / atlas;
    const float used = atlas * s;
    const float h = s * (float)font->cell_h;
    *scale = s;
    *glyph_h = h;
    *top = roundf(box.y0 + (box_h - h) * 0.5f);
    *left = roundf(align == UI_TEXT_CENTRE ? box.x0 + (box_w - used) * 0.5f
                   : align == UI_TEXT_RIGHT ? box.x1 - used
                                            : box.x0);
    return MOTECH_OK;
}

/**
 * Emits one draw_quad per inked character through the renderer table, tinted by the color.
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
    if (!font || !renderer || !renderer->draw_quad || !line)
        return MOTECH_ERR_INVALID;
    if (line[0] == '\0')
        return MOTECH_OK;
    float left, scale, gh, top;
    const int laid = UI_TextLayout(font, line, box, align, &left, &scale, &gh, &top);
    if (laid != MOTECH_OK)
        return laid;
    float pen = 0.0f;
    for (size_t i = 0; line[i]; i++) {
        const unsigned index = (unsigned char)line[i] - UI_FONT_FIRST;
        const float ink = (float)font->widths[index];
        if (line[i] != ' ' && ink > 0.0f) {
            const MoTechQuad quad = {
                .dst = {roundf(left + pen * scale), top, ink * scale, gh},
                .src = {(float)((index % UI_FONT_COLUMNS) * font->cell_w), (float)((index / UI_FONT_COLUMNS) * font->cell_h),
                        ink, (float)font->cell_h},
                .image = font->atlas,
                .color = color,
            };
            const int drawn = renderer->draw_quad(renderer->self, &quad);
            if (drawn != MOTECH_OK)
                return drawn;
        }
        pen += advance_of(font, line[i], line[i + 1]);
    }
    return MOTECH_OK;
}
