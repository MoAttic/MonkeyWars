/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A pane of glass. See ui_glass.h. */
#include "ui/ui_glass.h"

#include <math.h>

#include "motech/status.h"

/** Under this height in pixels a band is no line any more: the pane takes the mean of its two parts. */
static const float k_least_pitch = 3.0f;
/** The steps of the shade from the top of a pane to its foot, fine enough that none shows. */
enum { SHADE_STEPS = 48, SIDE_STEPS = 12 };

/** One pane as it is drawn. */
typedef struct Pane {
    const MoTechRendererApi *r;
    const MwuiGlass *look;
    MwuiRect box;
    float pitch; /* of a band, in pixels */
    float edge;  /* the pixels the pane clears over */
    float dip;
} Pane;

/**
 * Draws a flat color over a rectangle.
 * @param r The renderer.
 * @param x0 The left edge.
 * @param y0 The upper edge.
 * @param x1 The right edge.
 * @param y1 The lower edge.
 * @param color The color.
 * @return A MoTechStatus.
 */
static int flat(const MoTechRendererApi *r, float x0, float y0, float x1, float y1, MoTechColor color)
{
    if (color.a == 0 || !(x1 > x0) || !(y1 > y0))
        return MOTECH_OK;
    const MoTechQuad quad = {.dst = {x0, y0, x1 - x0, y1 - y0}, .color = color};
    return r->draw_quad(r->self, &quad);
}

/**
 * Reads a table of the look between the middles of its steps.
 * @param table The table, top to foot.
 * @param t The place in the pane, 0 at the top and 1 at the foot.
 * @return The value.
 */
static float look_at(const float table[MWUI_GLASS_STEPS], float t)
{
    const float at = fminf(fmaxf(t * (float)MWUI_GLASS_STEPS - 0.5f, 0.0f), (float)(MWUI_GLASS_STEPS - 1));
    const int low = (int)at;
    if (low >= MWUI_GLASS_STEPS - 1)
        return table[MWUI_GLASS_STEPS - 1];
    return table[low] + (table[low + 1] - table[low]) * (at - (float)low);
}

/**
 * Gives the dark pixels between the top of the window and a height.
 * @param pane The pane.
 * @param y The height.
 * @return The pixels.
 */
static float dark_above(const Pane *pane, float y)
{
    const float bands = floorf(y / pane->pitch), inside = y - bands * pane->pitch;
    return bands * pane->pitch * pane->look->dark + fmaxf(0.0f, inside - (1.0f - pane->look->dark) * pane->pitch);
}

/**
 * Gives the share of a pixel row that the dark part of its band covers.
 * @param pane The pane.
 * @param y The upper edge of the row.
 * @return The share.
 */
static float dark_of(const Pane *pane, float y)
{
    if (pane->pitch < k_least_pitch)
        return pane->look->dark;
    const float share = dark_above(pane, y + 1.0f) - dark_above(pane, y);
    if (share < 0.01f)
        return 0.0f;
    return share > 0.99f ? 1.0f : share;
}

/**
 * Gives the share of the glass at a pixel, counted from an edge of the pane.
 * @param pane The pane.
 * @param from_edge Whole pixels between the pixel and the edge.
 * @return The share, 1 past the edge the look clears over.
 */
static float edge_share(const Pane *pane, float from_edge)
{
    return fminf((from_edge + 0.5f) / pane->edge, 1.0f);
}

/**
 * Rounds a color channel.
 * @param value The channel, of 255.
 * @return The nearest whole one inside 0 to 255.
 */
static uint8_t channel(float value)
{
    return (uint8_t)lroundf(fminf(fmaxf(value, 0.0f), 255.0f));
}

/**
 * Gives the one color and alpha that leave the look's share of the stone and add its light.
 * @param pane The pane.
 * @param t The place in the pane, 0 at the top and 1 at the foot.
 * @param dark The share of the dark part of the band.
 * @param share The share of the glass, below 1 at the edge of the pane.
 * @return The color.
 */
static MoTechColor color_at(const Pane *pane, float t, float dark, float share)
{
    const MwuiGlass *look = pane->look;
    /* The dark part is drawn again over the words, so it is drawn lighter here by as much. */
    const float over = 1.0f - look->over * dark;
    const float keep = fminf((look_at(look->keep, t) + look_at(look->more, t) * pane->dip) / over, 0.99f);
    const float warm = (1.0f - (1.0f - look_at(look->warm_left, t)) * pane->dip) * (1.0f - dark);
    const float cover = 1.0f - keep;
    float light[3];
    for (int i = 0; i < 3; ++i)
        light[i] = (look->light[i] * warm + look->dim[i] * dark) / over / cover;
    return (MoTechColor){channel(light[0]), channel(light[1]), channel(light[2]), channel(255.0f * cover * share)};
}

/** The pixel rows and columns of a pane: the box, and the inner part past the edges it clears over. */
typedef struct Rows {
    int y0, y1, first, last, side;
} Rows;

/**
 * Gives the end of the run of rows that look like one row: the same share of dark, both past the edges of the pane, and no
 * longer than a step of the shade.
 * @param pane The pane.
 * @param rows Its rows.
 * @param y The first row.
 * @return The end of the run.
 */
static int run_end(const Pane *pane, const Rows *rows, int y)
{
    int end = y + 1;
    if (y < rows->first || y >= rows->last)
        return end;
    const float dark = dark_of(pane, (float)y);
    const int step = (rows->y1 - rows->y0) / SHADE_STEPS, longest = step > 1 ? step : 1;
    while (end < rows->last && end - y < longest && dark_of(pane, (float)end) == dark)
        ++end;
    return end;
}

/**
 * Fills a pane for drawing.
 * @param r The renderer.
 * @param look The look.
 * @param box The box.
 * @param scale The window pixels of one design unit.
 * @param dip The depth of the static.
 * @return The pane.
 */
static Pane pane_of(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale, float dip)
{
    return (Pane){.r = r, .look = look, .box = box, .pitch = look->pitch * scale,
                  .edge = fmaxf(look->edge * scale, 1.0f), .dip = dip};
}

/**
 * Counts the rows of a pane. An edge clears over whole pixels, never more than half of the shorter side.
 * @param pane The pane.
 * @return The rows.
 */
static Rows rows_of(const Pane *pane)
{
    const MwuiRect b = pane->box;
    const int side = (int)(fminf(ceilf(pane->edge - 0.5f), floorf(fminf(b.x1 - b.x0, b.y1 - b.y0) * 0.5f)));
    return (Rows){(int)b.y0, (int)b.y1, (int)b.y0 + side, (int)b.y1 - side, side};
}

/**
 * Draws the two sides of a pane, a few columns of pixels that are too narrow to show a band.
 * @param pane The pane.
 * @param rows Its rows.
 * @return A MoTechStatus.
 */
static int draw_sides(const Pane *pane, const Rows *rows)
{
    const MwuiRect b = pane->box;
    int status = MOTECH_OK;
    for (int step = 0; step < SIDE_STEPS; ++step) {
        /* whole pixel rows, so the steps meet without a gap */
        const int from = rows->first + (rows->last - rows->first) * step / SIDE_STEPS;
        const int to = rows->first + (rows->last - rows->first) * (step + 1) / SIDE_STEPS;
        const float y0 = (float)from, y1 = (float)to;
        const float t = ((y0 + y1) * 0.5f - b.y0) / (b.y1 - b.y0);
        for (int i = 0; status == MOTECH_OK && i < rows->side; ++i) {
            const MoTechColor color = color_at(pane, t, pane->look->dark, edge_share(pane, (float)i));
            status = flat(pane->r, b.x0 + (float)i, y0, b.x0 + (float)i + 1.0f, y1, color);
            if (status == MOTECH_OK)
                status = flat(pane->r, b.x1 - (float)i - 1.0f, y0, b.x1 - (float)i, y1, color);
        }
    }
    return status;
}

/**
 * Draws a pane in one pass from its top row to its foot, then its two sides.
 * @param r The renderer.
 * @param look The look.
 * @param box The pane.
 * @param scale The window pixels of one design unit.
 * @param dip The depth of the static.
 * @return A MoTechStatus.
 */
int UI_GlassDraw(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale, float dip)
{
    const Pane pane = pane_of(r, look, box, scale, dip);
    const float height = box.y1 - box.y0;
    if (!(box.x1 - box.x0 > 2.0f) || !(height > 2.0f))
        return flat(r, box.x0, box.y0, box.x1, box.y1, color_at(&pane, 0.5f, look->dark, 1.0f));
    const Rows rows = rows_of(&pane);
    int status = MOTECH_OK;
    for (int y = rows.y0, end; status == MOTECH_OK && y < rows.y1; y = end) {
        end = run_end(&pane, &rows, y);
        const bool inner = y >= rows.first && y < rows.last;
        const int from_edge = y - rows.y0 < rows.y1 - 1 - y ? y - rows.y0 : rows.y1 - 1 - y;
        const float inset = inner ? (float)rows.side : 0.0f;
        const float t = ((float)(y + end) * 0.5f - box.y0) / height;
        status = flat(r, box.x0 + inset, (float)y, box.x1 - inset, (float)end,
                      color_at(&pane, t, dark_of(&pane, (float)y), inner ? 1.0f : edge_share(&pane, (float)from_edge)));
    }
    return status == MOTECH_OK ? draw_sides(&pane, &rows) : status;
}

int UI_GlassCut(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale, float across, float down)
{
    MwuiGlass own = *look;
    own.over = 0.0f; /* its bands are not drawn again over any words */
    const MwuiRect at = {floorf(box.x0 + 0.5f), floorf(box.y0 + 0.5f), floorf(box.x1 + 0.5f), floorf(box.y1 + 0.5f)};
    const Pane pane = pane_of(r, &own, at, scale, 0.0f);
    const float height = at.y1 - at.y0;
    if (!(at.x1 - at.x0 > 2.0f) || !(height > 2.0f))
        return flat(r, at.x0, at.y0, at.x1, at.y1, color_at(&pane, 0.5f, own.dark, 1.0f));
    const int cut = (int)(fminf(ceilf(down), floorf(height * 0.5f)));
    const Rows rows = {(int)at.y0, (int)at.y1, (int)at.y0 + cut, (int)at.y1 - cut, 0};
    int status = MOTECH_OK;
    for (int y = rows.y0, end; status == MOTECH_OK && y < rows.y1; y = end) {
        end = run_end(&pane, &rows, y);
        const float from_edge = (float)(y - rows.y0 < rows.y1 - 1 - y ? y - rows.y0 : rows.y1 - 1 - y) + 0.5f;
        const bool sloped = y < rows.first || y >= rows.last;
        const float inset = sloped ? floorf(across * fmaxf(1.0f - from_edge / down, 0.0f) + 0.5f) : 0.0f;
        const float t = ((float)(y + end) * 0.5f - at.y0) / height;
        status = flat(r, at.x0 + inset, (float)y, at.x1 - inset, (float)end, color_at(&pane, t, dark_of(&pane, (float)y), 1.0f));
    }
    return status;
}

/**
 * Draws the rising band of a pane, one row of pixels at a time, clipped to the pane as it now stands.
 * @param r The renderer.
 * @param rest The pane at rest, whose foot and height the band's way is measured from.
 * @param now The pane as it is drawn.
 * @param picture_h The height of the picture in pixels.
 * @param rise How far the band's upper half strength point stands above the foot of the resting pane, in percent of the picture height.
 * @return A MoTechStatus.
 */
int UI_GlassBand(const MoTechRendererApi *r, MwuiRect rest, MwuiRect now, float picture_h, float rise)
{
    const float unit = picture_h / 100.0f, top = rest.y1 - rise * unit, soft = 0.5f * MENU_BAND_EDGE * unit;
    const int first = (int)(fmaxf(floorf(top - soft), now.y0));
    const int last = (int)(fminf(ceilf(top + MENU_BAND_HEIGHT * unit + soft), now.y1));
    int status = MOTECH_OK;
    for (int y = first; status == MOTECH_OK && y < last; ++y) {
        const float strength = menu_band_strength(((float)y + 0.5f - top) / unit);
        /* A blend of this colour at this alpha adds 4, 3 and 0 to the glass's base, 61, 49 and 26. */
        const MoTechColor color = {255, 195, 26, channel(5.0f * strength)};
        status = flat(r, now.x0, (float)y, now.x1, (float)y + 1.0f, color);
    }
    return status;
}

/**
 * Draws the dark bands over the words.
 * @param r The renderer.
 * @param look The look.
 * @param box The pane.
 * @param scale The window pixels of one design unit.
 * @return A MoTechStatus.
 */
int UI_GlassOver(const MoTechRendererApi *r, const MwuiGlass *look, MwuiRect box, float scale)
{
    const Pane pane = pane_of(r, look, box, scale, 0.0f);
    if (!(box.x1 - box.x0 > 2.0f) || !(box.y1 - box.y0 > 2.0f))
        return MOTECH_OK;
    const Rows rows = rows_of(&pane);
    int status = MOTECH_OK;
    for (int y = rows.first, end; status == MOTECH_OK && y < rows.last; y = end) {
        end = run_end(&pane, &rows, y);
        const MoTechColor color = {0, 0, 0, channel(255.0f * look->over * dark_of(&pane, (float)y))};
        status = flat(r, box.x0 + (float)rows.side, (float)y, box.x1 - (float)rows.side, (float)end, color);
    }
    return status;
}
