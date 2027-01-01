/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The healing of the menu rock: the patch seam, the grain and the cubic enlargement. See menu_rock.h.
 */
#include "menu_rock.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_curves.h"

/** The seam: the texels a step is spread over on each side, the ones it is measured on and the reach of its mean. */
enum { SEAM_FEATHER = 5, SEAM_PROBE = 3, SEAM_ALONG = 7 };
/** The brightness step of 255 at which a neighbour counts for 0.61 of a texel as bright as the middle one. */
static const float k_grain_step = 20.0f;

/** One edge of the patch: the texel just inside it, the step along it and the step into the patch, in texels. */
typedef struct SeamEdge {
    size_t first;  /* the texel inside the patch at the start of the edge */
    size_t along;  /* one texel along the edge */
    size_t into;   /* one texel across the edge */
    int length;    /* the texels along the edge */
    int outside;   /* the texels between the edge and the end of the stone, outside the patch */
    int inside;    /* the texels between the edge and the end of the stone, on the side of the patch */
    int direction; /* 1 when the patch lies toward the end of the stone, -1 when it lies toward its start */
} SeamEdge;

/**
 * Finds a texel near an edge.
 * @param edge The edge.
 * @param at The place along the edge.
 * @param depth The texels into the patch, from 0, or -1 and less outside it.
 * @return The index of the texel in the stone.
 */
static size_t seam_texel(const SeamEdge *edge, int at, int depth)
{
    const size_t base = edge->first + (size_t)at * edge->along;
    const int signed_depth = depth * edge->direction;
    return signed_depth >= 0 ? base + (size_t)signed_depth * edge->into : base - (size_t)-signed_depth * edge->into;
}

/**
 * Measures the step across an edge at one place, the patch less the stone.
 * @param rgba The stone.
 * @param edge The edge.
 * @param at The place along the edge.
 * @param out Receives the step of red, green and blue.
 */
static void seam_step(const uint8_t *rgba, const SeamEdge *edge, int at, float out[3])
{
    const int in = edge->inside < SEAM_PROBE ? edge->inside : SEAM_PROBE;
    const int off = edge->outside < SEAM_PROBE ? edge->outside : SEAM_PROBE;
    for (int c = 0; c < 3; ++c) {
        float patch = 0.0f, stone = 0.0f;
        for (int d = 0; d < in; ++d)
            patch += (float)rgba[4u * seam_texel(edge, at, d) + (size_t)c];
        for (int d = 1; d <= off; ++d)
            stone += (float)rgba[4u * seam_texel(edge, at, -d) + (size_t)c];
        out[c] = patch / (float)in - stone / (float)off;
    }
}

/**
 * Adds a step to one texel.
 * @param px The texel.
 * @param step The step of red, green and blue.
 * @param share The share of the step to add.
 */
static void add_step(uint8_t *px, const float step[3], float share)
{
    for (int c = 0; c < 3; ++c)
        px[c] = (uint8_t)lroundf(fminf(fmaxf((float)px[c] + step[c] * share, 0.0f), 255.0f));
}

/**
 * Heals one edge of the patch.
 * @param rgba The stone.
 * @param edge The edge.
 * @param steps Room for three numbers for each texel of the edge.
 */
static void heal_edge(uint8_t *rgba, const SeamEdge *edge, float *steps)
{
    for (int i = 0; i < edge->length; ++i)
        seam_step(rgba, edge, i, steps + 3 * (size_t)i);
    for (int i = 0; i < edge->length; ++i) {
        float mean[3] = {0.0f, 0.0f, 0.0f};
        for (int j = i - SEAM_ALONG; j <= i + SEAM_ALONG; ++j) {
            int at = j;
            if (at < 0)
                at = 0;
            else if (at >= edge->length)
                at = edge->length - 1;
            for (int c = 0; c < 3; ++c)
                mean[c] += steps[3 * (size_t)at + (size_t)c] / (float)(2 * SEAM_ALONG + 1);
        }
        for (int d = 0; d < SEAM_FEATHER; ++d) {
            const float share = 0.5f * (1.0f - ((float)d + 0.5f) / (float)SEAM_FEATHER);
            if (d < edge->inside)
                add_step(rgba + 4u * seam_texel(edge, i, d), mean, -share);
            if (d < edge->outside)
                add_step(rgba + 4u * seam_texel(edge, i, -1 - d), mean, share);
        }
    }
}

int menu_rock_seam(uint8_t *rgba, int width, int height, MenuRockPatch patch)
{
    const bool sized = rgba && width > 0 && height > 0;
    const bool starts = patch.x0 >= 0 && patch.y0 >= 0;
    const bool ends = patch.x1 <= width && patch.y1 <= height;
    const bool inside = starts && ends;
    const bool ordered = patch.x1 > patch.x0 && patch.y1 > patch.y0;
    if (!sized || !inside || !ordered)
        return MOTECH_ERR_INVALID;
    const int w = patch.x1 - patch.x0, h = patch.y1 - patch.y0;
    const size_t row = (size_t)width;
    const size_t corner = (size_t)patch.y0 * row + (size_t)patch.x0;
    const SeamEdge edges[] = {
        {corner, 1, row, w, patch.y0, h, 1},
        {corner + (size_t)(h - 1) * row, 1, row, w, height - patch.y1, h, -1},
        {corner, row, 1, h, patch.x0, w, 1},
        {corner + (size_t)(w - 1), row, 1, h, width - patch.x1, w, -1},
    };
    float *steps = malloc((size_t)(w > h ? w : h) * 3u * sizeof *steps);
    if (!steps)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i)
        if (edges[i].outside > 0)
            heal_edge(rgba, &edges[i], steps);
    free(steps);
    return MOTECH_OK;
}

/**
 * Gives the brightness of a texel, the sum of its three channels.
 * @param px The texel.
 * @return 0 to 765.
 */
static int brightness(const uint8_t *px)
{
    return px[0] + px[1] + px[2];
}

int menu_rock_smooth(uint8_t *rgba, int width, int height)
{
    enum { STEPS = 3 * 255 + 1 };
    if (!rgba || width <= 0 || height <= 0)
        return MOTECH_ERR_INVALID;
    /* The weight of a neighbour by its brightness step, and by its place: 1 for the middle, then an edge and a corner. */
    float near[STEPS];
    for (int i = 0; i < STEPS; ++i) {
        const float step = (float)i / 3.0f / k_grain_step;
        near[i] = expf(-0.5f * step * step);
    }
    const float place[3] = {1.0f, expf(-0.5f), expf(-1.0f)};
    const size_t row = (size_t)width * 4u;
    uint8_t *lines = malloc(2u * row); /* the rows above and at the texel, as they were */
    if (!lines)
        return MOTECH_ERR_NOMEM;
    uint8_t *above = lines, *here = lines + row;
    memcpy(above, rgba, row);
    for (int y = 0; y < height; ++y) {
        uint8_t *out = rgba + (size_t)y * row;
        memcpy(here, out, row);
        const uint8_t *below = y + 1 < height ? out + row : here;
        const uint8_t *rows[3] = {above, here, below};
        for (int x = 0; x < width; ++x) {
            const int middle = brightness(here + 4 * (size_t)x);
            float sum[3] = {0.0f, 0.0f, 0.0f}, total = 0.0f;
            for (int dy = 0; dy < 3; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    int at = x + dx;
                    if (at < 0)
                        at = 0;
                    else if (at >= width)
                        at = width - 1;
                    const uint8_t *px = rows[dy] + 4 * (size_t)at;
                    const float weight = near[abs(brightness(px) - middle)] * place[(dy != 1) + (dx != 0)];
                    for (int c = 0; c < 3; ++c)
                        sum[c] += weight * (float)px[c];
                    total += weight;
                }
            }
            for (int c = 0; c < 3; ++c)
                out[4 * (size_t)x + (size_t)c] = (uint8_t)Com_RoundPositive(sum[c] / total);
        }
        uint8_t *spare = above;
        above = here;
        here = spare;
    }
    free(lines);
    return MOTECH_OK;
}

int menu_rock_zoom(int width, int height)
{
    return width <= MENU_ROCK_ZOOM_SIDE_MAX && height <= MENU_ROCK_ZOOM_SIDE_MAX ? MENU_ROCK_ZOOM : 1;
}

/** Where a texel of the enlarged picture reads: the four texels around it are first to first plus 3, held to the edges. */
typedef struct CubicTap {
    int first;
    const float *weight;
} CubicTap;

/**
 * Fills the weights of a cubic through the texels for each place a texel of the enlarged picture has between two of them.
 * @param zoom How many times larger each side gets.
 * @param weights Receives four weights for each place.
 */
static void cubic_weights(int zoom, float weights[MENU_ROCK_ZOOM][4])
{
    for (int i = 0; i < zoom; ++i) {
        float t = ((float)i + 0.5f) / (float)zoom - 0.5f;
        t -= floorf(t);
        const float t2 = t * t, t3 = t2 * t;
        weights[i][0] = 0.5f * (-t3 + 2.0f * t2 - t);
        weights[i][1] = 0.5f * (3.0f * t3 - 5.0f * t2 + 2.0f);
        weights[i][2] = 0.5f * (-3.0f * t3 + 4.0f * t2 + t);
        weights[i][3] = 0.5f * (t3 - t2);
    }
}

/**
 * Finds where a texel of the enlarged picture reads along one side.
 * @param at The place in the enlarged picture.
 * @param zoom How many times larger each side is.
 * @param weights The weights of cubic_weights.
 * @return The tap.
 */
static CubicTap cubic_tap(int at, int zoom, const float weights[MENU_ROCK_ZOOM][4])
{
    const int place = at % zoom;
    return (CubicTap){at / zoom - (2 * place + 1 < zoom ? 2 : 1), weights[place]};
}

/**
 * Holds a place to a side.
 * @param at The place.
 * @param side The length of the side.
 * @return The place, from 0 to side minus one.
 */
static int held(int at, int side)
{
    if (at < 0)
        return 0;
    return at >= side ? side - 1 : at;
}

/* Enlarges each row across into three floats a texel. */
static void enlarge_across(const uint8_t *rgba, int width, int height, int zoom,
                           const float weights[MENU_ROCK_ZOOM][4], float *across)
{
    const size_t wide = (size_t)width * (size_t)zoom;
    for (size_t x = 0; x < wide; ++x) {
        const CubicTap tap = cubic_tap((int)x, zoom, weights);
        for (int y = 0; y < height; ++y) {
            const uint8_t *row = rgba + (size_t)y * (size_t)width * 4u;
            float *to = across + ((size_t)y * wide + x) * 3u;
            to[0] = to[1] = to[2] = 0.0f;
            for (int k = 0; k < 4; ++k) {
                const uint8_t *px = row + 4 * (size_t)held(tap.first + k, width);
                for (int c = 0; c < 3; ++c)
                    to[c] += tap.weight[k] * (float)px[c];
            }
        }
    }
}

/* Enlarges the rows enlarged across down into the opaque picture. */
static void enlarge_down(const float *across, int width, int height, int zoom, const float weights[MENU_ROCK_ZOOM][4],
                         uint8_t *out)
{
    const size_t wide = (size_t)width * (size_t)zoom, tall = (size_t)height * (size_t)zoom;
    for (size_t y = 0; y < tall; ++y) {
        const CubicTap tap = cubic_tap((int)y, zoom, weights);
        const float *from[4];
        for (int k = 0; k < 4; ++k)
            from[k] = across + (size_t)held(tap.first + k, height) * wide * 3u;
        uint8_t *to = out + y * wide * 4u;
        for (size_t x = 0; x < wide; ++x) {
            for (size_t c = 0; c < 3; ++c) {
                const size_t at = 3u * x + c;
                const float value = tap.weight[0] * from[0][at] + tap.weight[1] * from[1][at] + tap.weight[2] * from[2][at] +
                                    tap.weight[3] * from[3][at];
                to[4u * x + c] = (uint8_t)(fminf(fmaxf(value, 0.0f), 255.0f) + 0.5f);
            }
            to[4u * x + 3u] = 255;
        }
    }
}

uint8_t *menu_rock_enlarge(const uint8_t *rgba, int width, int height, int zoom)
{
    const bool sized = rgba && width > 0 && height > 0;
    const bool zoomed = zoom >= 1 && zoom <= MENU_ROCK_ZOOM;
    if (!sized || !zoomed)
        return nullptr;
    const size_t wide = (size_t)width * (size_t)zoom, tall = (size_t)height * (size_t)zoom;
    uint8_t *out = malloc(wide * tall * 4u);
    float *across = malloc(wide * (size_t)height * 3u * sizeof *across); /* enlarged across, not yet down */
    if (!out || !across) {
        free(out);
        free(across);
        return nullptr;
    }
    float weights[MENU_ROCK_ZOOM][4];
    cubic_weights(zoom, weights);
    enlarge_across(rgba, width, height, zoom, weights, across);
    enlarge_down(across, width, height, zoom, weights, out);
    free(across);
    return out;
}
