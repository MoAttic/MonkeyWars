/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_glass.c
 * @brief A pane of glass blended over an even stone, at every size from 240 to 4320 lines: each pixel is drawn once, the shade
 *        and the light are the ones measured on the original, the bands stand still and static works on top and foot apart.
 */
#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"
#include "ui_glass.h"

enum { MAX_LINES = 4320, STONE = 100 };

/** The middle column and the left edge of a window, blended as the renderer blends. */
typedef struct Canvas {
    float middle[MAX_LINES][3], edge[MAX_LINES][3];
    int drawn[MAX_LINES], edge_drawn[MAX_LINES];
    float x, edge_x;
    int quads, fail_at;
    bool whole;
} Canvas;

static Canvas canvas;

/**
 * Lays a color over a pixel.
 * @param pixel The pixel.
 * @param c The color with its alpha.
 */
static void blend(float pixel[3], MoTechColor c)
{
    const float a = (float)c.a / 255.0f;
    const float over[3] = {(float)c.r, (float)c.g, (float)c.b};
    for (int i = 0; i < 3; ++i)
        pixel[i] = pixel[i] * (1.0f - a) + over[i] * a;
}

/**
 * Draws a quad on the canvas, as the renderer does.
 * @param self The canvas.
 * @param q The quad.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for the quad the canvas refuses.
 */
static int draw(void *self, const MoTechQuad *q)
{
    Canvas *to = self;
    if (to->quads++ == to->fail_at)
        return MOTECH_ERR_INVALID;
    to->whole = to->whole && q->dst.x == floorf(q->dst.x) && q->dst.y == floorf(q->dst.y) && q->dst.w == floorf(q->dst.w) &&
                q->dst.h == floorf(q->dst.h) && q->dst.w > 0.0f && q->dst.h > 0.0f && !q->image;
    for (int y = (int)q->dst.y; y < (int)(q->dst.y + q->dst.h) && y < MAX_LINES; ++y) {
        if (q->dst.x <= to->x && to->x < q->dst.x + q->dst.w) {
            blend(to->middle[y], q->color);
            ++to->drawn[y];
        }
        if (q->dst.x <= to->edge_x && to->edge_x < q->dst.x + q->dst.w) {
            blend(to->edge[y], q->color);
            ++to->edge_drawn[y];
        }
    }
    return MOTECH_OK;
}

static const MoTechRendererApi api = {.self = &canvas, .draw_quad = draw};

/**
 * Clears the canvas to an even stone and stands its two columns in a pane.
 * @param box The pane.
 */
static void clear(MwuiRect box)
{
    memset(&canvas, 0, sizeof canvas);
    canvas.x = floorf((box.x0 + box.x1) * 0.5f);
    canvas.edge_x = box.x0;
    canvas.fail_at = -1;
    canvas.whole = true;
    for (int y = 0; y < MAX_LINES; ++y)
        for (int i = 0; i < 3; ++i)
            canvas.middle[y][i] = canvas.edge[y][i] = (float)STONE;
}

/**
 * Gives the mean of one channel over a part of the pane.
 * @param box The pane.
 * @param channel The channel, 0 to 2.
 * @param from The upper end, a share of the height of the pane.
 * @param to The lower end, the same.
 * @return The mean.
 */
static float mean(MwuiRect box, int channel, float from, float to)
{
    const float h = box.y1 - box.y0;
    const int a = (int)(box.y0 + h * from), b = (int)(box.y0 + h * to);
    float sum = 0.0f;
    for (int y = a; y < b; ++y)
        sum += canvas.middle[y][channel];
    return sum / (float)(b - a);
}

/**
 * Gives the main menu's place in a window.
 * @param lines The height of the window.
 * @return The pane.
 */
static MwuiRect menu_box(int lines)
{
    const float scale = (float)lines / 240.0f;
    return (MwuiRect){floorf(126.0f * scale), floorf(52.0f * scale), floorf(300.0f * scale), floorf(188.0f * scale)};
}

/**
 * Checks a pane at one size: whole pixels, each drawn once, its shade, its light, its bands and its edge.
 * @param look The look.
 * @param lines The height of the window.
 */
static void check_size(const MwuiGlass *look, int lines)
{
    const float scale = (float)lines / 240.0f;
    const MwuiRect box = menu_box(lines);
    clear(box);
    Test_Check(UI_GlassDraw(&api, look, box, scale, 0.0f) == MOTECH_OK && canvas.whole, "a pane draws whole pixels");
    int wrong = 0;
    for (int y = 0; y < lines; ++y) {
        const int inside = (float)y >= box.y0 && (float)y < box.y1;
        wrong += canvas.drawn[y] != inside || canvas.edge_drawn[y] != inside;
    }
    Test_Check(wrong == 0, "every row of the pane is drawn once and none past it");
    Test_Check(canvas.quads < 700, "a pane is a few hundred quads at every size");
    Test_Check(UI_GlassOver(&api, look, box, scale) == MOTECH_OK, "the dark bands draw over the words");
    for (int i = 1; i < MWUI_GLASS_STEPS - 1; ++i) {
        const float t = ((float)i + 0.5f) / (float)MWUI_GLASS_STEPS, half = 0.06f;
        const float red = look->keep[i] * (float)STONE + (look->light[0] * (1.0f - look->dark) + look->dim[0] * look->dark);
        Test_Check(fabsf(mean(box, 0, t - half, t + half) - red) < 4.0f, "the pane keeps the stone and adds the light of the look");
    }
    Test_Check(mean(box, 0, 0.02f, 0.15f) + 15.0f < mean(box, 0, 0.85f, 0.98f), "the pane is dark at the top and clears to the foot");
    if (lines >= 480) {
        /* count the bands over the middle half: 91.5 in the height of the window, each a rise from dark to light */
        const int a = lines / 4, b = lines * 3 / 4;
        int rises = 0;
        bool lit = false;
        for (int y = a; y < b; ++y) {
            const float light = canvas.middle[y][0] - canvas.middle[y][2];
            if (light > 20.0f && !lit) {
                ++rises;
                lit = true;
            } else if (light < 8.0f) {
                lit = false;
            }
        }
        Test_Check(rises >= 45 && rises <= 47, "91.5 bands stand in the height of the window");
        Test_Check(fabsf(canvas.edge[lines / 2][0] - (float)STONE) < fabsf(mean(box, 0, 0.45f, 0.55f) - (float)STONE),
                   "the pane clears at its edge");
    }
}

/**
 * Checks that a pane that folds keeps the bands where the window has them.
 * @param look The look.
 */
static void check_bands_stand(const MwuiGlass *look)
{
    const MwuiRect box = menu_box(1080);
    MwuiRect folded = box;
    folded.y0 += 100.0f;
    folded.y1 -= 100.0f;
    static float open[1080];
    clear(box);
    Test_Check(UI_GlassDraw(&api, look, box, 4.5f, 0.0f) == MOTECH_OK, "a pane draws");
    for (int y = 0; y < 1080; ++y)
        open[y] = canvas.middle[y][0] - canvas.middle[y][2];
    clear(folded);
    Test_Check(UI_GlassDraw(&api, look, folded, 4.5f, 0.0f) == MOTECH_OK, "a folded pane draws");
    int moved = 0;
    for (int y = (int)folded.y0 + 4; y < (int)folded.y1 - 4; ++y)
        moved += fabsf(open[y] - (canvas.middle[y][0] - canvas.middle[y][2])) > 6.0f;
    Test_Check(moved == 0, "a band stays where it is while the pane folds");
}

/**
 * Gives how far apart the bright and the dark rows stand over a few bands at the middle of the pane, and their mean.
 * @param box The pane.
 * @param light Receives the mean of red.
 * @return The spread of red.
 */
static float spread_at_middle(MwuiRect box, float *light)
{
    const int from = (int)((box.y0 + box.y1) * 0.5f);
    float low = 255.0f, high = 0.0f, sum = 0.0f;
    for (int y = from; y < from + 24; ++y) {
        low = fminf(low, canvas.middle[y][0]);
        high = fmaxf(high, canvas.middle[y][0]);
        sum += canvas.middle[y][0];
    }
    *light = sum / 24.0f;
    return high - low;
}

/**
 * Checks the peak of a pulse of static: the pane darkens and about 0.4 of the contrast of its bands is left.
 * @param look The look.
 */
static void check_static(const MwuiGlass *look)
{
    const MwuiRect box = menu_box(1080);
    float spread[2], light[2];
    for (int dip = 0; dip < 2; ++dip) {
        clear(box);
        Test_Check(UI_GlassDraw(&api, look, box, 4.5f, (float)dip) == MOTECH_OK, "a pane draws in static");
        spread[dip] = spread_at_middle(box, &light[dip]);
    }
    Test_Check(light[1] < light[0] - 0.1f * (float)STONE, "the pane gets darker");
    Test_Check(spread[1] > 0.3f * spread[0] && spread[1] < 0.55f * spread[0], "its bands keep about 0.4 of their contrast");
}

/** The rising band draws rows of one warm colour, faint, clipped to the pane, and nothing below it. */
static void check_band(void)
{
    const MwuiRect pane = {10.0f, 100.0f, 210.0f, 600.0f};
    clear(pane);
    Test_Check(UI_GlassBand(&api, pane, pane, 1000.0f, -1.0f) == MOTECH_OK && canvas.quads == 0,
               "a band still below the pane draws nothing");
    clear(pane);
    Test_Check(UI_GlassBand(&api, pane, pane, 1000.0f, 20.0f) == MOTECH_OK && canvas.quads > 80 && canvas.quads <= 93,
               "a band inside the pane draws a row a pixel");
}

/**
 * Runs the checks.
 * @return 0 when all of them hold.
 */
int main(void)
{
    const MwuiGlass *look = &mwui_theme_shared()->glass;
    static const int lines[] = {240, 480, 600, 720, 900, 1080, 1440, 2160, 4320};
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        check_size(look, lines[i]);
    check_bands_stand(look);
    check_static(look);
    check_band();
    /* a pane folded to a line is one flat quad, one of no size is none, and a refused draw is passed on */
    clear((MwuiRect){10.0f, 10.0f, 50.0f, 12.0f});
    Test_Check(UI_GlassDraw(&api, look, (MwuiRect){10.0f, 10.0f, 50.0f, 12.0f}, 4.5f, 0.0f) == MOTECH_OK && canvas.quads == 1,
               "a line of glass is one quad");
    Test_Check(UI_GlassDraw(&api, look, (MwuiRect){10.0f, 10.0f, 10.0f, 12.0f}, 4.5f, 0.0f) == MOTECH_OK && canvas.quads == 1,
               "a pane of no width draws nothing");
    for (int at = 0; at < 400; at += 57) {
        clear(menu_box(1080));
        canvas.fail_at = at;
        const int drawn = UI_GlassDraw(&api, look, menu_box(1080), 4.5f, 0.0f);
        Test_Check(canvas.quads <= at ? drawn == MOTECH_OK : drawn == MOTECH_ERR_INVALID, "a refused draw stops the pane");
    }
    return 0;
}
