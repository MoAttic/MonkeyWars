/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_text.c
 * @brief Menu text drawn from a PNG font atlas through the renderer table.
 */
#include "ui_text.h"

#include <string.h>

/**
 * Computes the cell size from the atlas size.
 * @param font the font
 * @param atlas the atlas
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_FontInit(UI_Font *font, const MoTechImage *atlas)
{
    if (!font || !atlas || !atlas->rgba)
        return MOTECH_ERR_INVALID;
    if (atlas->width == 0 || atlas->height == 0 || atlas->width % UI_FONT_COLUMNS != 0 ||
        atlas->height % UI_FONT_ROWS != 0)
        return MOTECH_ERR_FORMAT;
    font->atlas = atlas;
    font->cell_w = atlas->width / UI_FONT_COLUMNS;
    font->cell_h = atlas->height / UI_FONT_ROWS;
    return MOTECH_OK;
}

/**
 * Lays a line of length characters out in a box: fills the left edge, the glyph size and the top the line is drawn
 * with. A line wider than the box is squeezed across and keeps its height.
 * @param font the font
 * @param length the length
 * @param box the box
 * @param align the align
 * @param left the left
 * @param glyph_w the glyph w
 * @param glyph_h the glyph h
 * @param top the top
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextLayout(const UI_Font *font, size_t length, UI_TextBox box, UI_TextAlign align, float *left, float *glyph_w,
                  float *glyph_h, float *top)
{
    if (!font || !font->cell_w || !font->cell_h || length == 0 || !left || !glyph_w || !glyph_h || !top)
        return MOTECH_ERR_INVALID;
    const float box_w = box.x1 - box.x0, box_h = box.y1 - box.y0;
    if (!(box_w > 0.0f) || !(box_h > 0.0f))
        return MOTECH_ERR_INVALID;
    const float h = box_h * UI_TEXT_CAPITAL;
    float w = h * (float)font->cell_w / (float)font->cell_h;
    const float total = w * (float)length;
    if (total > box_w)
        w = box_w / (float)length;
    const float used = w * (float)length;
    *glyph_w = w;
    *glyph_h = h;
    *top = box.y0 + (box_h - h) * 0.5f;
    *left = align == UI_TEXT_CENTRE ? box.x0 + (box_w - used) * 0.5f : align == UI_TEXT_RIGHT ? box.x1 - used : box.x0;
    return MOTECH_OK;
}

/**
 * Emits one draw_quad per character through the renderer table, tinted by the color.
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
    const size_t length = strlen(line);
    if (length == 0)
        return MOTECH_OK;
    for (size_t i = 0; i < length; i++) {
        const unsigned char c = (unsigned char)line[i];
        if (c < UI_FONT_FIRST || c >= UI_FONT_FIRST + UI_FONT_COLUMNS * UI_FONT_ROWS)
            return MOTECH_ERR_FORMAT;
    }
    float left, gw, gh, top;
    const int laid = UI_TextLayout(font, length, box, align, &left, &gw, &gh, &top);
    if (laid != MOTECH_OK)
        return laid;
    for (size_t i = 0; i < length; i++) {
        const unsigned index = (unsigned char)line[i] - UI_FONT_FIRST;
        if (line[i] == ' ')
            continue;
        const MoTechQuad quad = {
            .dst = {left + gw * (float)i, top, gw, gh},
            .src = {(float)((index % UI_FONT_COLUMNS) * font->cell_w), (float)((index / UI_FONT_COLUMNS) * font->cell_h),
                    (float)font->cell_w, (float)font->cell_h},
            .image = font->atlas,
            .color = color,
        };
        const int drawn = renderer->draw_quad(renderer->self, &quad);
        if (drawn != MOTECH_OK)
            return drawn;
    }
    return MOTECH_OK;
}
