/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TEXTMEASURE_H
#define TEXTMEASURE_H

/* One text measure for the menus. Pure C. The font table sits behind a reader so a test can fake it. */

typedef struct {
    int width, height, ascent;
} TextExtent;

/* Inclusive pixel box: first and second are the first and last column, third and fourth the first and last row. */
typedef struct {
    int first, second, third, fourth;
} PixelBox;

typedef enum { ALIGN_LEFT = 0, ALIGN_CENTER = 1, MWUI_ALIGN_RIGHT = 2 } MwuiAlign;
typedef enum { VALIGN_TOP = 0, VALIGN_MIDDLE = 1, VALIGN_BOTTOM = 2 } VAlign;

typedef struct {
    int (*glyph_width)(void *user, int font, unsigned char ch);
    int (*spacing)(void *user, int font);
    int (*line_height)(void *user, int font);
    int (*top_offset)(void *user, int font);
    void *user;
} FontReader;

/* The width is the sum of the glyph widths plus the font's spacing between glyphs. It equals Node_MeasureTextPrefix. */
static inline TextExtent text_extent(const FontReader *font, int id, const unsigned char *text, int length)
{
    TextExtent extent = {0, font->line_height(font->user, id), font->top_offset(font->user, id)};
    int i;
    for (i = 0; i < length; ++i) extent.width += font->glyph_width(font->user, id, text[i]);
    if (length > 0) extent.width += font->spacing(font->user, id) * (length - 1);
    return extent;
}

static inline int rect_width(const PixelBox *area) { return area->second - area->first + 1; }

/* The x of the first glyph. Centering rounds once to the nearest pixel. */
static inline int text_left(const PixelBox *area, int width, MwuiAlign align)
{
    const int room = rect_width(area) - width;
    switch (align) {
    case ALIGN_CENTER: return area->first + (room >= 0 ? (room + 1) / 2 : -((-room) / 2));
    case MWUI_ALIGN_RIGHT: return area->first + room;
    default: return area->first;
    }
}

/* The drawn rectangle of a run in an area. The scales stretch the glyph run as the drawer does. */
static inline PixelBox text_box(const FontReader *font, int id, const unsigned char *text, int length,
                                     float xscale, float yscale, const PixelBox *area, int align, int valign)
{
    const TextExtent extent = text_extent(font, id, text, length);
    const int width = (int)((float)extent.width * xscale);
    const int height = (int)((float)extent.height * yscale);
    PixelBox box;
    box.first = text_left(area, width, (MwuiAlign)align);
    box.second = box.first + width - 1;
    switch (valign) {
    case VALIGN_MIDDLE: box.third = area->third + (area->fourth - area->third + 1 - height + 1) / 2; break;
    case VALIGN_BOTTOM: box.third = area->fourth + 1 - height; break;
    default: box.third = area->third; break;
    }
    box.fourth = box.third + height - 1;
    return box;
}

/* Round a menu text coordinate to the nearest whole menu pixel (floor(value + 0.5)). */
static inline int text_snap_pixel(float value)
{
    const float shifted = value + 0.5f;
    const int truncated = (int)shifted;
    return shifted < (float)truncated ? truncated - 1 : truncated;
}

/* The hover test, on the same box. */
static inline int text_hit(const PixelBox *box, int x, int y)
{
    return x >= box->first && x <= box->second && y >= box->third && y <= box->fourth;
}

#endif
