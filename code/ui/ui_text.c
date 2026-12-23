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
 * Pair kerning factor of the cartridge (Menu_GetGlyphAdvance): A before T takes 0.8 of its advance and L before T 0.7. The
 * other factors of the cartridge (I 0.5, M 1.2, the dot and the bang 0.4) are the inked widths the atlas already trims to.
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
        return UI_FONT_SPACE;
    return ((float)font->widths[(unsigned char)c - UI_FONT_FIRST] + UI_FONT_TRACKING) * pair_factor(c, next);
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
 * Mixes two colors channel by channel.
 * @param a the color at 0
 * @param b the color at 1
 * @param t the share of b, 0 to 1
 * @return the mix
 */
MoTechColor UI_TextColorMix(MoTechColor a, MoTechColor b, float t)
{
    return (MoTechColor){(uint8_t)lroundf((float)a.r + ((float)b.r - (float)a.r) * t),
                         (uint8_t)lroundf((float)a.g + ((float)b.g - (float)a.g) * t),
                         (uint8_t)lroundf((float)a.b + ((float)b.b - (float)a.b) * t),
                         (uint8_t)lroundf((float)a.a + ((float)b.a - (float)a.a) * t)};
}

/**
 * The number of bands a glyph of a height is cut into for its gradient: one a target pixel up to UI_TEXT_BANDS_MAX, and one
 * for a flat color.
 * @param gh the glyph height in target pixels
 * @param flat true when the two colors are the same
 * @return the bands, at least 1
 */
static unsigned bands_of(float gh, bool flat)
{
    if (flat)
        return 1u;
    const long pixels = lroundf(gh);
    if (pixels < 2)
        return 1u;
    return pixels > (long)UI_TEXT_BANDS_MAX ? UI_TEXT_BANDS_MAX : (unsigned)pixels;
}

/**
 * Emits the glyphs of a line through the renderer table with a vertical color gradient from the top color to the bottom
 * color, one draw_quad per inked character and band.
 * @param font the font
 * @param renderer the renderer
 * @param line the line
 * @param box the box
 * @param align the align
 * @param top_color the color at the top of the glyph
 * @param bottom_color the color at the bottom of the glyph
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_TextEmitGradient(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                        UI_TextAlign align, MoTechColor top_color, MoTechColor bottom_color)
{
    if (!font || !renderer || !renderer->draw_quad || !line)
        return MOTECH_ERR_INVALID;
    if (line[0] == '\0')
        return MOTECH_OK;
    float left, scale, gh, top;
    const int laid = UI_TextLayout(font, line, box, align, &left, &scale, &gh, &top);
    if (laid != MOTECH_OK)
        return laid;
    const bool flat = top_color.r == bottom_color.r && top_color.g == bottom_color.g && top_color.b == bottom_color.b &&
                      top_color.a == bottom_color.a;
    const unsigned bands = bands_of(gh, flat);
    float pen = 0.0f;
    for (size_t i = 0; line[i]; i++) {
        const unsigned index = (unsigned char)line[i] - UI_FONT_FIRST;
        const float ink = (float)font->widths[index];
        if (line[i] != ' ' && ink > 0.0f) {
            const float src_x = (float)((index % UI_FONT_COLUMNS) * font->cell_w);
            const float src_y = (float)((index / UI_FONT_COLUMNS) * font->cell_h);
            const float x = roundf(left + pen * scale);
            for (unsigned b = 0; b < bands; b++) {
                const float y0 = roundf(top + gh * (float)b / (float)bands);
                const float y1 = b + 1u == bands ? top + gh : roundf(top + gh * (float)(b + 1u) / (float)bands);
                const float s0 = roundf((float)font->cell_h * (float)b / (float)bands);
                const float s1 = roundf((float)font->cell_h * (float)(b + 1u) / (float)bands);
                const float mid = ((float)b + 0.5f) / (float)bands;
                const MoTechQuad quad = {
                    .dst = {x, y0, ink * scale, y1 - y0},
                    .src = {src_x, src_y + s0, ink, s1 - s0},
                    .image = font->atlas,
                    .color = bands == 1u ? top_color : UI_TextColorMix(top_color, bottom_color, mid),
                };
                const int drawn = renderer->draw_quad(renderer->self, &quad);
                if (drawn != MOTECH_OK)
                    return drawn;
            }
        }
        pen += advance_of(font, line[i], line[i + 1]);
    }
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
    return UI_TextEmitGradient(font, renderer, line, box, align, color, color);
}
