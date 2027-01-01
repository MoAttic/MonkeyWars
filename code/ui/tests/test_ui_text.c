/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_text.c
 * @brief Archive menu font text and the font and wallpaper assets, over a recording renderer table and a real VFS on a
 *        scratch directory.
 *
 * The fake archive record has known widths, baseline offsets, letter spacing, line height and vertical offset, and the
 * measure, the layout and the emitted quads are checked against the archive rule at the picture scale of 1080, 777, 1999
 * and 10984 lines (one grid row is lines over 222 pixels). The rate sweep of the shared test matrix is absent by design:
 * text has no clock, so no tick or retrace count enters a measure or a placement.
 */
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../../tests/glyph_bleed.h"
#include "../../../tests/test_check.h"
#include "../menu_rock.h"
#include "../ui_assets.h"
#include "../ui_text.h"
#include "qcommon/com_format.h"

enum { CELL_W = 24, CELL_H = 24, PITCH_W = CELL_W + 2 * UI_FONT_GUTTER, PITCH_H = CELL_H + 2 * UI_FONT_GUTTER };
enum { MAX_QUADS = 64, LINE_HEIGHT = 20, SPACING = 2, VERTICAL_OFFSET = 3, BANKS = 3 };

typedef struct Recorder {
    int quads;
    MoTechRect dst[MAX_QUADS];
    MoTechRect src[MAX_QUADS];
    MoTechColor color[MAX_QUADS];
    const MoTechImage *image[MAX_QUADS];
} Recorder;

/**
 * Defines a renderer callback that has no effect and succeeds. The parameter types follow the callback.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

OK_CALLBACK(ok_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(ok_clear, void *, MoTechColor);
OK_CALLBACK(ok_view, void *, MoTechViewport);
OK_CALLBACK(ok_cam, void *, const MoTechCamera *);
OK_CALLBACK(ok_slice, void *, const MoTech9Slice *);
OK_CALLBACK(ok_mesh, void *, const MoTechMesh *);
OK_CALLBACK(ok_end, void *);
OK_CALLBACK(ok_reload, void *);

/**
 * Records one text quad.
 * @param s the recorder
 * @param q the quad
 * @return MOTECH_OK
 */
static int record_quad(void *s, const MoTechQuad *q)
{
    Recorder *r = s;
    if (r->quads < MAX_QUADS) {
        r->dst[r->quads] = q->dst;
        r->src[r->quads] = q->src;
        r->color[r->quads] = q->color;
        r->image[r->quads] = q->image;
    }
    r->quads++;
    return MOTECH_OK;
}

/**
 * Answers a readback with success.
 * @param s the s
 * @param o the o
 * @param c the c
 * @param w the w
 * @param h the h
 * @return MOTECH_OK
 */
static int ok_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)s; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/**
 * Builds the renderer table over a recorder.
 * @param rec the recorder
 * @return the table
 */
static MoTechRendererApi api_of(Recorder *rec)
{
    return (MoTechRendererApi){rec,     ok_begin, ok_clear, ok_view, ok_cam, record_quad,
                               ok_slice, ok_mesh,  ok_end,   ok_read, ok_reload};
}

/**
 * Builds the fake archive record: 14 columns for a letter, 6 for an I, 5 for a space, 4 for a dot, a baseline offset of
 * 2 for A and of 4 for B and every other glyph 1, letter spacing 2, line height 20, vertical offset 3, three banks.
 * @param m the record
 * @param banks the bank count
 */
static void fake_metrics(UI_FontMetrics *m, int banks)
{
    memset(m, 0, sizeof *m);
    for (unsigned i = 0; i < UI_FONT_COUNT; i++) {
        m->widths[i] = 14;
        m->baselines[i] = 1;
    }
    m->widths[' ' - UI_FONT_FIRST] = 5;
    m->widths['I' - UI_FONT_FIRST] = 6;
    m->widths['.' - UI_FONT_FIRST] = 4;
    m->baselines['A' - UI_FONT_FIRST] = 2;
    m->baselines['B' - UI_FONT_FIRST] = 4;
    m->letter_spacing = SPACING;
    m->line_height = LINE_HEIGHT;
    m->vertical_offset = VERTICAL_OFFSET;
    m->bank_count = (int16_t)banks;
}

/**
 * Encodes a record the way the importer writes data/ui_menu_font.bin.
 * @param m the record
 * @param bytes receives UI_FONT_METRICS_BYTES bytes
 */
static void encode_metrics(const UI_FontMetrics *m, uint8_t bytes[UI_FONT_METRICS_BYTES])
{
    memcpy(bytes, m->widths, UI_FONT_COUNT);
    memcpy(bytes + UI_FONT_COUNT, m->baselines, UI_FONT_COUNT);
    const int16_t tail[4] = {m->letter_spacing, m->line_height, m->vertical_offset, m->bank_count};
    for (int i = 0; i < 4; i++) {
        const unsigned value = (uint16_t)tail[i];
        const size_t at = (size_t)UI_FONT_COUNT * 2u + (size_t)i * 2u;
        bytes[at] = (uint8_t)(value & 0xffu);
        bytes[at + 1u] = (uint8_t)(value >> 8u);
    }
}

/**
 * Writes a file into a scratch directory.
 * @param path the path
 * @param bytes the content
 * @param size the byte count
 */
static void write_file(const char *path, const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "wb");
    Test_Check(f != nullptr, "the scratch file opens");
    Test_Check(fwrite(bytes, 1, size, f) == size, "the scratch file writes");
    Test_Check(fclose(f) == 0, "the scratch file closes");
}

/**
 * Checks the font init and the archive measure rule at the unit scale.
 * @param banks the bank atlases
 */
static void check_font(const MoTechImage *const banks[BANKS])
{
    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK && font.cell_w == CELL_W && font.cell_h == CELL_H,
               "the font reads its cell size from the atlas");
    Test_Check(font.metrics.widths['I' - UI_FONT_FIRST] == 6 && font.metrics.baselines['A' - UI_FONT_FIRST] == 2,
               "the font keeps the archive widths and baselines");
    const MoTechImage ragged = {banks[0]->width + 1, banks[0]->height, banks[0]->rgba};
    const MoTechImage *const ragged_banks[BANKS] = {&ragged, banks[1], banks[2]};
    Test_Check(UI_FontInit(&font, ragged_banks, &m) == MOTECH_ERR_FORMAT, "an atlas that is not whole cells is refused");
    const MoTechImage small = {banks[0]->width / 2, banks[0]->height, banks[0]->rgba};
    const MoTechImage *const mixed[BANKS] = {banks[0], &small, banks[2]};
    Test_Check(UI_FontInit(&font, mixed, &m) == MOTECH_ERR_FORMAT, "banks of different sizes are refused");
    const MoTechImage bare = {UI_FONT_COLUMNS * 2 * UI_FONT_GUTTER, UI_FONT_ROWS * 2 * UI_FONT_GUTTER, banks[0]->rgba};
    const MoTechImage *const gutters[BANKS] = {&bare, &bare, &bare};
    Test_Check(UI_FontInit(&font, gutters, &m) == MOTECH_ERR_FORMAT, "an atlas of gutters alone is refused");
    Test_Check(UI_FontInit(&font, banks, nullptr) == MOTECH_ERR_INVALID, "a font without metrics is refused");
    const MoTechImage *const missing[BANKS] = {banks[0], nullptr, banks[2]};
    Test_Check(UI_FontInit(&font, missing, &m) == MOTECH_ERR_INVALID, "a font with a missing bank is refused");
    UI_FontMetrics wide = m;
    wide.widths['Z' - UI_FONT_FIRST] = CELL_W + 1;
    Test_Check(UI_FontInit(&font, banks, &wide) == MOTECH_ERR_FORMAT, "a glyph wider than its cell is refused");
    UI_FontMetrics flat = m;
    flat.line_height = 0;
    Test_Check(UI_FontInit(&font, banks, &flat) == MOTECH_ERR_FORMAT, "a line height of 0 is refused");
    UI_FontMetrics many = m;
    many.bank_count = UI_FONT_BANKS_MAX + 1;
    Test_Check(UI_FontInit(&font, banks, &many) == MOTECH_ERR_FORMAT, "too many banks are refused");
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "the font binds again");

    /* the archive rule: the sum of the widths plus the letter spacing times (n - 1), at the unit scale */
    const float lh = (float)LINE_HEIGHT;
    Test_Check(fabsf(UI_TextMeasure(&font, "I", lh) - 6.0f) < 0.001f, "one glyph is its width with no spacing");
    Test_Check(fabsf(UI_TextMeasure(&font, "AT", lh) - (14 + 14 + SPACING)) < 0.001f, "AT has no pair kerning");
    Test_Check(fabsf(UI_TextMeasure(&font, "AB", lh) - UI_TextMeasure(&font, "AT", lh)) < 0.001f, "AB and AT measure alike");
    Test_Check(fabsf(UI_TextMeasure(&font, "LT", lh) - (14 + 14 + SPACING)) < 0.001f, "LT has no pair kerning");
    Test_Check(fabsf(UI_TextMeasure(&font, " ", lh) - 5.0f) < 0.001f, "a space is its archive width");
    Test_Check(fabsf(UI_TextMeasure(&font, "AB I", lh) - (14 + 14 + 5 + 6 + 3 * SPACING)) < 0.001f,
               "a line is the sum of its widths plus the spacing between characters");
    Test_Check(fabsf(UI_TextMeasure(&font, "..", lh) - (4 + 4 + SPACING)) < 0.001f, "dots keep their archive width");
    Test_Check(fabsf(UI_TextMeasure(&font, "M", 2.0f * lh) - 28.0f) < 0.001f, "the measure scales with the glyph box");
    Test_Check(UI_TextMeasure(&font, "", lh) == 0.0f, "an empty line is 0 wide");
    Test_Check(UI_TextMeasure(&font, "caf\xC3\xA9", lh) == UI_TextMeasure(&font, "cafe", lh) &&
                   UI_TextMeasure(&font, "\xF0\x9F\xA6\x96", lh) == UI_TextMeasure(&font, "?", lh),
               "every letter has a width");
    Test_Check(UI_TextMeasure(&font, "A", 0.0f) < 0.0f && UI_TextMeasure(nullptr, "A", 1.0f) < 0.0f &&
                   UI_TextMeasure(&font, nullptr, 1.0f) < 0.0f,
               "bad arguments are negative");
}

/**
 * Checks the measure, the layout and the quads at one picture scale.
 * @param font the font
 * @param lines the picture height in lines, a grid row being lines over 222 pixels
 * @param factor the pixels per grid row the picture is fitted to
 */
static void check_scale(const UI_Font *font, float lines, float factor)
{
    Test_Check(fabsf(lines / 222.0f - factor) < 0.03f, "the scale is the lines over 222 grid rows");
    const float gh = (float)LINE_HEIGHT * factor;
    const float archive = 14 + 14 + 5 + 6 + 3 * SPACING; /* "AB I" */
    Test_Check(fabsf(UI_TextMeasure(font, "AB I", gh) - archive * factor) < 0.01f * factor,
               "a line measures the archive sum at the scale");

    const UI_TextBox box = {10.4f, 100.0f, 10.4f + archive * factor + 3.0f, 100.0f + gh};
    float left, scale, glyph_h, top;
    Test_Check(UI_TextLayout(font, "AB I", box, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) == MOTECH_OK,
               "a line that fits lays out");
    Test_Check(fabsf(scale - factor) < 0.0001f && fabsf(glyph_h - gh) < 0.001f, "the glyph box is the line height at the scale");
    Test_Check(left == roundf(left) && top == roundf(top), "the origin is whole target pixels");
    Test_Check(fabsf(top - (100.0f - (float)VERTICAL_OFFSET * factor)) <= 0.5f,
               "the centred top is the mid less the vertical offset and half the line height");
    Test_Check(UI_TextLayout(font, "AB I", box, UI_TEXT_RIGHT, &left, &scale, &glyph_h, &top) == MOTECH_OK &&
                   fabsf(left + archive * factor - box.x1) <= 0.5f,
               "right alignment ends at the box edge");
    Test_Check(UI_TextLayout(font, "AB I", box, UI_TEXT_CENTRE, &left, &scale, &glyph_h, &top) == MOTECH_OK &&
                   fabsf(left - ((box.x0 + box.x1) * 0.5f - archive * factor * 0.5f)) <= 0.5f,
               "centre alignment is the box middle less half the line");

    /* a line that does not fit its box is refused, never squeezed */
    const UI_TextBox tight = {10.4f, 100.0f, 10.4f + archive * factor - 1.0f, 100.0f + gh};
    Recorder rec = {0};
    const MoTechRendererApi api = api_of(&rec);
    const MoTechColor white = {255, 255, 255, 255};
    Test_Check(UI_TextLayout(font, "AB I", tight, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) == MOTECH_ERR_FULL,
               "a line wider than its box is refused by the layout");
    Test_Check(UI_TextEmit(font, &api, "AB I", tight, UI_TEXT_LEFT, white) == MOTECH_ERR_FULL && rec.quads == 0,
               "a line wider than its box draws nothing");

    Test_Check(UI_TextEmit(font, &api, "AB I", box, UI_TEXT_LEFT, white) == MOTECH_OK, "a line draws");
    Test_Check(rec.quads == 3, "a blank draws no quad");
    UI_TextLayout(font, "AB I", box, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top);
    Test_Check(rec.dst[0].y == roundf(top + 2.0f * factor), "the glyph top is the line y plus its baseline offset, A");
    Test_Check(rec.dst[1].y == roundf(top + 4.0f * factor), "the glyph top is the line y plus its baseline offset, B");
    Test_Check(rec.dst[2].y == roundf(top + 1.0f * factor), "the glyph top is the line y plus its baseline offset, I");
    Test_Check(rec.dst[0].x == roundf(left) && rec.dst[1].x == roundf(left + (14 + SPACING) * factor) &&
                   rec.dst[2].x == roundf(left + (14 + SPACING + 14 + SPACING + 5 + SPACING) * factor),
               "x advances by width plus letter spacing, each times the scale");
    Test_Check(rec.src[0].w == 14.0f && rec.src[2].w == 6.0f && rec.src[2].h <= (float)CELL_H,
               "each quad samples the inked columns of its glyph");
    for (int i = 0; i < rec.quads; i++)
        Test_Check(rec.dst[i].x == roundf(rec.dst[i].x) && rec.dst[i].y == roundf(rec.dst[i].y) &&
                       rec.dst[i].w == roundf(rec.dst[i].w) && rec.dst[i].h == roundf(rec.dst[i].h),
                   "quad edges are whole target pixels");
    Test_Check(rec.dst[2].w < rec.dst[0].w, "the I quad is narrower than a letter");
}

/**
 * Checks at many sizes that a glyph shows its whole cell and nothing of the gutter around it, so every edge of its quad is
 * as far from the next cell as two gutters.
 * @param banks the bank atlases
 */
static void check_own_cell(const MoTechImage *const banks[BANKS])
{
    static const char line[] = "AI0/@PZ.";
    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "font");
    const MoTechColor white = {255, 255, 255, 255};
    float box_h = 0.6f;
    while (box_h < 900.0f) {
        const UI_TextBox box = {0.0f, 0.0f, 20000.0f, box_h};
        float left, scale, glyph_h, top;
        Recorder rec = {0};
        const MoTechRendererApi api = api_of(&rec);
        Test_Check(UI_TextLayout(&font, line, box, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) == MOTECH_OK &&
                       UI_TextEmit(&font, &api, line, box, UI_TEXT_LEFT, white) == MOTECH_OK &&
                       rec.quads == (int)strlen(line),
                   "a line draws at every size");
        for (int i = 0; i < rec.quads; i++) {
            const unsigned index = (unsigned)line[i] - UI_FONT_FIRST;
            const unsigned column = index % UI_FONT_COLUMNS, row = index / UI_FONT_COLUMNS;
            const float cell_x = (float)(column * PITCH_W + UI_FONT_GUTTER);
            const float cell_y = (float)(row * PITCH_H + UI_FONT_GUTTER);
            const float base = (float)m.baselines[index];
            const float y0 = roundf(top + base * scale), height = roundf(top + (base + (float)CELL_H) * scale) - y0;
            const MoTechRect dst = rec.dst[i], src = rec.src[i];
            Test_Check(dst.y == y0 && src.x == cell_x && src.y == cell_y, "a glyph starts at the top left of its cell");
            Test_Check(dst.h == height && src.h == (float)CELL_H, "a glyph shows every row of its cell");
            Test_Check(src.w == (float)m.widths[index], "a glyph shows its own columns");
        }
        box_h = box_h * 1.07f + 0.13f;
    }
}

/**
 * Draws the letter A of the menu font with its cell inked to every edge, once with every other cell opaque, the at sign on
 * its left and B on its right among them, and once with them clear. Both cases of the letter, from a quarter of the atlas
 * size up, give the same pixels, where the plain grid of a pack shows its neighbours.
 */
static void check_neighbours(void)
{
    enum { PLAIN_W = UI_FONT_COLUMNS * CELL_W, PLAIN_H = UI_FONT_ROWS * CELL_H, A_CELL = 'A' - UI_FONT_FIRST };
    static uint8_t plain[2][PLAIN_W * PLAIN_H * 4];
    static const R_GlyphGrid cells = {.columns = UI_FONT_COLUMNS, .rows = UI_FONT_ROWS, .gutter = UI_FONT_GUTTER};
    static const BleedGrid grid = {.columns = UI_FONT_COLUMNS, .rows = UI_FONT_ROWS, .cell_w = CELL_W, .cell_h = CELL_H,
                                   .keep = A_CELL};
    BleedAtlas bare[2], held[2];
    R_GlyphAtlas padded[2];
    for (int i = 0; i < 2; i++) {
        memset(plain[i], 180, sizeof plain[i]);
        Bleed_FillOthers(plain[i], &grid, i == 0 ? 255 : 0);
        bare[i] = Bleed_Open(plain[i], PLAIN_W, PLAIN_H);
        Test_Check(R_GlyphAtlasPad(plain[i], PLAIN_W, PLAIN_H, cells, &padded[i]) == MOTECH_OK &&
                       padded[i].width == UI_FONT_COLUMNS * PITCH_W && padded[i].height == UI_FONT_ROWS * PITCH_H,
                   "the atlas gets its gutters");
        held[i] = Bleed_Open(padded[i].rgba, padded[i].width, padded[i].height);
    }
    const unsigned cell_column = A_CELL % UI_FONT_COLUMNS, cell_row = A_CELL / UI_FONT_COLUMNS;
    const float column = (float)cell_column, row = (float)cell_row;
    const BleedRect touching = {column / UI_FONT_COLUMNS, row / UI_FONT_ROWS, (column + 1.0f) / UI_FONT_COLUMNS,
                                (row + 1.0f) / UI_FONT_ROWS};
    Test_Check(Bleed_Shows(&bare[0], &bare[1], touching, 50.0f, 50.0f), "cells side by side bleed under a filter");

    UI_FontMetrics m;
    fake_metrics(&m, 1);
    m.widths[A_CELL] = CELL_W;
    m.line_height = CELL_H;
    const MoTechImage atlas = {padded[0].width, padded[0].height, padded[0].rgba};
    UI_Font font;
    Test_Check(UI_FontInit(&font, &(const MoTechImage *){&atlas}, &m) == MOTECH_OK, "font");
    static const float heights[] = {6.0f, 7.3f, 12.0f, 23.0f, 24.0f, 41.7f, 77.0f};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
        Recorder rec = {0};
        const MoTechRendererApi api = api_of(&rec);
        const UI_TextBox box = {0.0f, 0.0f, 1000.0f, heights[i]};
        Test_Check(UI_TextEmit(&font, &api, "Aa", box, UI_TEXT_LEFT, (MoTechColor){255, 255, 255, 255}) == MOTECH_OK &&
                       rec.quads == 2,
                   "both cases of the letter draw");
        for (int q = 0; q < rec.quads; q++) {
            const float w = (float)atlas.width, h = (float)atlas.height;
            const MoTechRect src = rec.src[q], dst = rec.dst[q];
            const BleedRect rect = {src.x / w, src.y / h, (src.x + src.w) / w, (src.y + src.h) / h};
            Test_Check(!Bleed_Shows(&held[0], &held[1], rect, dst.w, dst.h), "no part of a neighbour shows in the letter A");
        }
    }
    for (int i = 0; i < 2; i++) {
        Bleed_Close(&bare[i]);
        Bleed_Close(&held[i]);
        free(padded[i].rgba);
    }
}

/**
 * Checks the atlases that take no gutters.
 */
static void check_pad_refusals(void)
{
    static const uint8_t px[4 * 4 * 4];
    static const R_GlyphGrid two = {.columns = 2, .rows = 2, .gutter = 1};
    static const struct {
        uint32_t width, height;
    } bad[] = {{0, 4}, {4, 0}, {3, 4}, {4, 3}, {R_GLYPH_ATLAS_SIDE_MAX + 2, 4}, {4, R_GLYPH_ATLAS_SIDE_MAX + 2}};
    R_GlyphAtlas out = {0};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        Test_Check(R_GlyphAtlasPad(px, bad[i].width, bad[i].height, two, &out) == MOTECH_ERR_FORMAT && !out.rgba,
                   "a size that is no grid of cells is refused");
    Test_Check(R_GlyphAtlasPad(nullptr, 4, 4, two, &out) == MOTECH_ERR_INVALID &&
                   R_GlyphAtlasPad(px, 4, 4, two, nullptr) == MOTECH_ERR_INVALID,
               "a missing argument is refused");
    static const R_GlyphGrid empty[] = {{0, 2, 1}, {2, 0, 1}, {2, 2, 0}};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; i++)
        Test_Check(R_GlyphAtlasPad(px, 4, 4, empty[i], &out) == MOTECH_ERR_INVALID && !out.rgba,
                   "a grid with no cells or no gutter is refused");
}

/**
 * Checks the layout refusals and the emitted quads of every style.
 * @param banks the bank atlases
 */
static void check_emit(const MoTechImage *const banks[BANKS])
{
    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "font");
    const MoTechColor white = {255, 255, 255, 255};
    const UI_TextBox box = {3.3f, 0.0f, 303.3f, 40.0f};
    float left, scale, gh, top;
    Test_Check(UI_TextLayout(&font, "AB", (UI_TextBox){5, 5, 5, 9}, UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
                   MOTECH_ERR_INVALID,
               "an empty box is refused");
    Test_Check(UI_TextLayout(&font, "", box, UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_ERR_INVALID,
               "an empty line is refused");
    Test_Check(UI_TextLayout(&font, "\xE4\xB8\xAD", box, UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_OK,
               "a letter outside the atlas is laid out");

    Recorder rec = {0};
    const MoTechRendererApi api = api_of(&rec);
    Test_Check(UI_TextEmit(&font, &api, "", box, UI_TEXT_LEFT, white) == MOTECH_OK && rec.quads == 0,
               "an empty line draws nothing");
    Test_Check(UI_TextEmit(nullptr, &api, "A", box, UI_TEXT_LEFT, white) == MOTECH_ERR_INVALID, "no font is refused");

    /* one tint, and the style picks the bank: normal 0, highlight 1 */
    const MoTechColor tint = {200, 190, 180, 160};
    rec.quads = 0;
    Test_Check(UI_TextEmit(&font, &api, "AB", box, UI_TEXT_LEFT, tint) == MOTECH_OK && rec.quads == 2 &&
                   rec.image[0] == banks[0] && rec.color[0].r == 200 && rec.color[1].a == 160,
               "UI_TextEmit draws the normal bank with the one tint");
    rec.quads = 0;
    Test_Check(UI_TextEmitStyle(&font, &api, "AB", box, UI_TEXT_LEFT, UI_FONT_STYLE_HIGHLIGHT, white) == MOTECH_OK &&
                   rec.quads == 2 && rec.image[0] == banks[1] && rec.image[1] == banks[1],
               "the highlight style draws bank 1");
    rec.quads = 0;
    /* The archive inks only some lowercase slots, at widths of their own: both cases draw the capital's glyph. */
    UI_FontMetrics sparse = m;
    for (int c = 'a'; c <= 'z'; c++)
        sparse.widths[c - UI_FONT_FIRST] = strchr("aortm", c) ? 9 : 0;
    UI_Font archive;
    Test_Check(UI_FontInit(&archive, banks, &sparse) == MOTECH_OK, "a font with empty lowercase slots binds");
    static const char *const mixed[] = {"Create Match", "Quickmatch", "Choose", "Ready"};
    static const char *const capital[] = {"CREATE MATCH", "QUICKMATCH", "CHOOSE", "READY"};
    static const int glyphs[] = {11, 10, 6, 5};
    const UI_TextBox wide = {3.3f, 0.0f, 503.3f, 40.0f};
    for (size_t k = 0; k < sizeof mixed / sizeof mixed[0]; k++) {
        Test_Check(UI_TextMeasure(&archive, mixed[k], 20.0f) == UI_TextMeasure(&archive, capital[k], 20.0f),
                   "a mixed case label measures as its capitals");
        Recorder small = {0}, big = {0};
        const MoTechRendererApi small_api = api_of(&small), big_api = api_of(&big);
        Test_Check(UI_TextEmit(&archive, &small_api, mixed[k], wide, UI_TEXT_LEFT, white) == MOTECH_OK &&
                       UI_TextEmit(&archive, &big_api, capital[k], wide, UI_TEXT_LEFT, white) == MOTECH_OK &&
                       small.quads == glyphs[k] && big.quads == glyphs[k],
                   "a mixed case label draws every letter");
        for (int i = 0; i < small.quads; i++)
            Test_Check(small.src[i].x == big.src[i].x && small.src[i].y == big.src[i].y && small.dst[i].x == big.dst[i].x,
                       "each letter is the capital's glyph at the capital's place");
    }
    UI_FontMetrics one;
    fake_metrics(&one, 1);
    UI_Font single;
    const MoTechImage *const first_only[BANKS] = {banks[0], nullptr, nullptr};
    Test_Check(UI_FontInit(&single, first_only, &one) == MOTECH_OK, "a font of one bank binds");
    rec.quads = 0;
    Test_Check(UI_TextEmitStyle(&single, &api, "AB", box, UI_TEXT_LEFT, UI_FONT_STYLE_HIGHLIGHT, white) ==
                       MOTECH_ERR_INVALID && rec.quads == 0,
               "a font with one bank has no highlight style and nothing is substituted");
    Test_Check(UI_TextEmit(&single, &api, "AB", box, UI_TEXT_LEFT, white) == MOTECH_OK && rec.quads == 2,
               "a font of one bank draws its normal style");

    /* a log or a caption is cut to its box: the game does not control its words */
    const UI_TextBox narrow = {0.0f, 0.0f, 100.0f, 40.0f};
    rec.quads = 0;
    Test_Check(UI_TextEmitClipped(&font, &api, "a\xF0\x9F\xA6\x96\xE4\xB8\xAD", box, UI_TEXT_LEFT, white, false) == MOTECH_OK &&
                   rec.quads == 3,
               "a letter of several bytes is one question mark when clipped");
    rec.quads = 0;
    Test_Check(UI_TextEmitClipped(&font, &api, "\xC3\x89\xC3\x89\xC3\x89\xC3\x89", narrow, UI_TEXT_LEFT, white, false) == MOTECH_OK &&
                   rec.quads == 3,
               "a clipped line drops whole letters");
    rec.quads = 0;
    Test_Check(UI_TextEmitClipped(&font, &api, "AAAAAA", narrow, UI_TEXT_LEFT, white, false) == MOTECH_OK && rec.quads == 3,
               "a clipped line drops characters from its end until it fits");
    rec.quads = 0;
    Test_Check(UI_TextEmitClipped(&font, &api, "IIIAAA", narrow, UI_TEXT_LEFT, white, true) == MOTECH_OK && rec.quads == 3 &&
                   rec.src[0].w == 14.0f,
               "a clipped line keeps its end when asked");
    rec.quads = 0;
    Test_Check(UI_TextEmitClipped(&font, &api, "AB", (UI_TextBox){0.0f, 0.0f, 1.0f, 40.0f}, UI_TEXT_LEFT, white, false) ==
                       MOTECH_OK && rec.quads == 0,
               "a line of which nothing fits draws nothing");
    Test_Check(UI_TextEmitClipped(nullptr, &api, "A", box, UI_TEXT_LEFT, white, false) == MOTECH_ERR_INVALID &&
                   UI_TextEmitClipped(&font, &api, "A", (UI_TextBox){5, 5, 5, 9}, UI_TEXT_LEFT, white, false) ==
                       MOTECH_ERR_INVALID,
               "clipping refuses a missing font and an empty box");
}

/**
 * Checks that a line draws the cells of another text.
 * @param font the font
 * @param line the line
 * @param cells a character of ASCII for each glyph, which names its cell
 */
static void check_cells(const UI_Font *font, const char *line, const char *cells)
{
    Recorder rec = {0};
    const MoTechRendererApi api = api_of(&rec);
    const MoTechColor white = {255, 255, 255, 255};
    Test_Check(UI_TextEmit(font, &api, line, (UI_TextBox){0.0f, 0.0f, 600.0f, 40.0f}, UI_TEXT_LEFT, white) == MOTECH_OK, "a line draws");
    Test_Check(rec.quads == (int)strlen(cells), "each letter is one glyph");
    for (int i = 0; i < rec.quads; i++) {
        const unsigned index = (unsigned char)cells[i] - UI_FONT_FIRST;
        Test_Check(rec.src[i].x == (float)(index % UI_FONT_COLUMNS * PITCH_W + UI_FONT_GUTTER) &&
                       rec.src[i].y == (float)(index / UI_FONT_COLUMNS * PITCH_H + UI_FONT_GUTTER),
                   "the glyph is of its cell");
    }
}

/**
 * Checks what both kinds of cartridge font draw for letters outside ASCII. A font with accents shows it by an \xC3\x80 that starts
 * above its A.
 * @param banks the bank atlases
 */
static void check_letters(const MoTechImage *const banks[BANKS])
{
    UI_FontMetrics m;
    UI_Font american, european;
    fake_metrics(&m, BANKS);
    for (int c = 'a'; c <= 'z'; c++)
        m.baselines[c - UI_FONT_FIRST] = m.baselines['A' - UI_FONT_FIRST];
    m.widths['y' - UI_FONT_FIRST] = 0;
    Test_Check(UI_FontInit(&american, banks, &m) == MOTECH_OK, "the font without accents binds");
    m.baselines['f' - UI_FONT_FIRST] = (int8_t)(m.baselines['A' - UI_FONT_FIRST] - 3);
    Test_Check(UI_FontInit(&european, banks, &m) == MOTECH_OK, "the font with accents binds");
    check_cells(&american, "CAF\u00C9 caf\u00E9", "CAFECAFE");
    check_cells(&european, "CAF\u00C9 caf\u00E9", "CAFcCAFc");
    check_cells(&european, "\u00D3\u00D2\u00DA\u0178\u00BF", "ouqrx");
    check_cells(&european, "\u0141\u00D3D\u0179", "LoDZ");
    check_cells(&american, "\u4E2D\U0001F996", "??");
    check_cells(&european, "CoNTRolleR", "CONTROLLER");
    check_cells(&european, "PI\u00D9", "PIU");
    m.widths['y' - UI_FONT_FIRST] = 9;
    Test_Check(UI_FontInit(&european, banks, &m) == MOTECH_OK, "the font with our own letter binds");
    check_cells(&european, "PI\u00D9 gi\u00F9", "PIyGIy");
}

/**
 * Checks the metrics decoder.
 */
static void check_metrics_decode(void)
{
    UI_FontMetrics m, out;
    fake_metrics(&m, BANKS);
    m.letter_spacing = -2;
    uint8_t bytes[UI_FONT_METRICS_BYTES];
    encode_metrics(&m, bytes);
    Test_Check(UI_FontMetricsDecode(bytes, sizeof bytes, &out) == MOTECH_OK && out.widths['I' - UI_FONT_FIRST] == 6 &&
                   out.baselines['B' - UI_FONT_FIRST] == 4 && out.letter_spacing == -2 && out.line_height == LINE_HEIGHT &&
                   out.vertical_offset == VERTICAL_OFFSET && out.bank_count == BANKS,
               "the file decodes into the archive record");
    Test_Check(UI_FontMetricsDecode(bytes, sizeof bytes - 1, &out) == MOTECH_ERR_FORMAT &&
                   UI_FontMetricsDecode(bytes, sizeof bytes + 1, &out) == MOTECH_ERR_FORMAT,
               "a file of another size is refused");
    UI_FontMetrics bad = m;
    bad.bank_count = 0;
    encode_metrics(&bad, bytes);
    Test_Check(UI_FontMetricsDecode(bytes, sizeof bytes, &out) == MOTECH_ERR_FORMAT, "a bank count of 0 is refused");
    bad.bank_count = UI_FONT_BANKS_MAX + 1;
    encode_metrics(&bad, bytes);
    Test_Check(UI_FontMetricsDecode(bytes, sizeof bytes, &out) == MOTECH_ERR_FORMAT, "too many banks are refused");
    bad = m;
    bad.line_height = 0;
    encode_metrics(&bad, bytes);
    Test_Check(UI_FontMetricsDecode(bytes, sizeof bytes, &out) == MOTECH_ERR_FORMAT, "a line height of 0 is refused");
    Test_Check(UI_FontMetricsDecode(nullptr, sizeof bytes, &out) == MOTECH_ERR_INVALID, "no bytes are refused");
}

/**
 * Checks the metrics file reader against a scratch directory.
 */
static void check_metrics_file(void)
{
    static const char dir[] = "ui_test_metrics_scratch";
    Test_Check(mkdir(dir, 0700) == 0 || errno == EEXIST, "the scratch directory is made");
    char path[160];
    Com_Text(path, sizeof path, "%s/data", dir);
    Test_Check(mkdir(path, 0700) == 0 || errno == EEXIST, "data dir");
    Com_Text(path, sizeof path, "%s/%s", dir, UI_FONT_METRICS_PATH);
    Test_Check(remove(path) == 0 || errno == ENOENT, "no metrics file is left over");

    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    Test_Check(vfs && motech_vfs_add_layer(vfs, "scratch", dir) == MOTECH_OK, "the scratch mounts");
    UI_FontMetrics out;
    memset(&out, 0x5A, sizeof out);
    Test_Check(UI_AssetsFontMetrics(vfs, UI_FONT_METRICS_PATH, &out) == MOTECH_ERR_NOT_FOUND,
               "a missing metrics file fails with not found");
    Test_Check(out.bank_count == 0x5A5A, "a failed read writes nothing");

    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    uint8_t bytes[UI_FONT_METRICS_BYTES + 1] = {0};
    encode_metrics(&m, bytes);
    Com_Text(path, sizeof path, "%s/%s", dir, UI_FONT_METRICS_PATH);
    write_file(path, bytes, UI_FONT_METRICS_BYTES - 1);
    Test_Check(UI_AssetsFontMetrics(vfs, UI_FONT_METRICS_PATH, &out) == MOTECH_ERR_FORMAT, "a short metrics file is refused");
    write_file(path, bytes, UI_FONT_METRICS_BYTES + 1);
    Test_Check(UI_AssetsFontMetrics(vfs, UI_FONT_METRICS_PATH, &out) == MOTECH_ERR_FORMAT, "a long metrics file is refused");
    write_file(path, bytes, UI_FONT_METRICS_BYTES);
    Test_Check(UI_AssetsFontMetrics(vfs, UI_FONT_METRICS_PATH, &out) == MOTECH_OK && out.bank_count == BANKS &&
                   out.line_height == LINE_HEIGHT,
               "a whole metrics file reads");
    Test_Check(UI_AssetsFontMetrics(nullptr, UI_FONT_METRICS_PATH, &out) == MOTECH_ERR_INVALID, "no vfs is refused");

    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsLoad(vfs, mwui_theme_shared(), &assets) != MOTECH_OK && !assets,
               "a load over a pack with no skins fails and returns nothing");
    motech_vfs_destroy(vfs);
    Test_Check(remove(path) == 0, "the metrics file is removed");
    Com_Text(path, sizeof path, "%s/data", dir);
    Test_Check(rmdir(path) == 0 && rmdir(dir) == 0, "the scratch directories are removed");
}

/**
 * Checks that a box, a glyph height or an alignment that is no usable number is refused, and that a font bound again from
 * itself keeps its record.
 * @param banks the bank atlases
 */
static void check_bad_numbers(const MoTechImage *const banks[BANKS])
{
    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "font");
    Test_Check(UI_FontInit(&font, font.banks, &font.metrics) == MOTECH_OK && font.metrics.line_height == LINE_HEIGHT &&
                   font.metrics.bank_count == BANKS && font.banks[2] == banks[2] && font.cell_w == CELL_W,
               "a font binds again from its own banks and record");
    Test_Check(UI_TextMeasure(&font, "A", INFINITY) < 0.0f && UI_TextMeasure(&font, "A", NAN) < 0.0f,
               "a glyph height that is no finite number measures nothing");

    const UI_TextBox bad[] = {{NAN, 0, 100, 40},          {0, NAN, 100, 40},       {0, 0, NAN, 40},
                              {0, 0, 100, NAN},           {0, 0, INFINITY, 40},    {-INFINITY, 0, 100, 40},
                              {0, -INFINITY, 100, 40},    {0, 0, 100, INFINITY},   {-FLT_MAX, 0, FLT_MAX, 40}};
    const MoTechColor white = {255, 255, 255, 255};
    Recorder rec = {0};
    const MoTechRendererApi api = api_of(&rec);
    float left = -1.0f, scale = -1.0f, gh = -1.0f, top = -1.0f;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Test_Check(UI_TextLayout(&font, "AB", bad[i], UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_ERR_INVALID,
                   "a box that is no finite size is refused");
        Test_Check(UI_TextEmit(&font, &api, "AB", bad[i], UI_TEXT_CENTRE, white) == MOTECH_ERR_INVALID &&
                       UI_TextEmitClipped(&font, &api, "AB", bad[i], UI_TEXT_LEFT, white, true) == MOTECH_ERR_INVALID,
                   "and nothing is drawn in it");
    }
    Test_Check(rec.quads == 0 && left == -1.0f && scale == -1.0f && gh == -1.0f && top == -1.0f,
               "a refused layout writes nothing");
    const UI_TextBox box = {0, 0, 300, 40};
    Test_Check(UI_TextLayout(&font, "AB", box, (UI_TextAlign)3, &left, &scale, &gh, &top) == MOTECH_ERR_INVALID,
               "an alignment that is none is refused");

    /* A line far longer than the clip buffer is cut the same way every time. */
    static char line[5000];
    memset(line, 'A', sizeof line - 1);
    const UI_TextBox wide = {0, 0, 100, 40};
    for (int tail = 0; tail < 2; tail++) {
        Recorder first = {0}, again = {0};
        const MoTechRendererApi first_api = api_of(&first), again_api = api_of(&again);
        Test_Check(UI_TextEmitClipped(&font, &first_api, line, wide, UI_TEXT_LEFT, white, tail != 0) == MOTECH_OK &&
                       UI_TextEmitClipped(&font, &again_api, line, wide, UI_TEXT_LEFT, white, tail != 0) == MOTECH_OK &&
                       first.quads == 3 && again.quads == 3 && first.dst[2].x == again.dst[2].x,
                   "a very long line is cut to its box, the same way each time");
    }
}

/**
 * Checks that borrowed assets hold the two wallpaper images and refuse a hole.
 * @param banks the bank atlases
 */
static void check_art(const MoTechImage *const banks[BANKS])
{
    UI_FontMetrics metrics;
    fake_metrics(&metrics, BANKS);
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    static uint8_t rock_px[4 * 2 * 2], inset_px[4];
    MoTechImage art[UI_ART_COUNT] = {{2, 2, rock_px}, {1, 1, inset_px}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    const MoTechImage *rock = UI_AssetsBackdrop(assets, UI_ART_ROCK);
    const MoTechImage *inset = UI_AssetsBackdrop(assets, UI_ART_ROCK_INSET);
    Test_Check(rock && rock->rgba == rock_px && rock->width == 2, "the rock is the first art");
    Test_Check(inset && inset->rgba == inset_px && inset->width == 1, "the inset is the second art");
    Test_Check(UI_AssetsBackdrop(assets, UI_ART_COUNT) == nullptr && UI_AssetsBackdrop(nullptr, UI_ART_ROCK) == nullptr,
               "an art out of range has no image");
    const UI_Font *font = UI_AssetsFont(assets);
    Test_Check(font && font->metrics.widths['I' - UI_FONT_FIRST] == 6 && font->metrics.bank_count == BANKS &&
                   font->cell_w == banks[2]->width / UI_FONT_COLUMNS && font->banks[2]->rgba != banks[2]->rgba,
               "the assets font carries the archive metrics and copies of its banks with gutters");

    /* The ink of the menu font is white, with the shade of the glyph as its alpha, so a tint shows as it is. */
    const UI_Font *ink = UI_AssetsInkFont(assets);
    Test_Check(ink && ink->metrics.bank_count == 1 && ink->metrics.widths['I' - UI_FONT_FIRST] == 6 &&
                   ink->banks[0]->width == font->banks[0]->width,
               "the ink font is the menu font");
    const uint8_t *gutter = ink->banks[0]->rgba;
    const uint8_t *glyph = gutter + ((size_t)UI_FONT_GUTTER * ink->banks[0]->width + UI_FONT_GUTTER) * 4u;
    Test_Check(glyph[0] == 255 && glyph[3] == 255 && gutter[0] == 255 && gutter[3] == 0,
               "the ink is white, with clear gutters");
    Test_Check(UI_AssetsInkFont(nullptr) == nullptr, "no assets have no ink");
    UI_AssetsFree(assets);

    /* The inset is darker than the rock. Healed, no edge of it is a step any more, in a rock four times as large. */
    enum { RW = 284, RH = 183, IW = 67, IH = 73, ROCK_TONE = 100, INSET_TONE = 70, SOFT = 4 };
    uint8_t *big_rock = malloc((size_t)RW * RH * 4u);
    uint8_t *big_inset = malloc((size_t)IW * IH * 4u);
    Test_Check(big_rock && big_inset, "rock seam buffers allocate");
    memset(big_rock, ROCK_TONE, (size_t)RW * RH * 4u);
    memset(big_inset, INSET_TONE, (size_t)IW * IH * 4u);
    MoTechImage seam_art[UI_ART_COUNT] = {{RW, RH, big_rock}, {IW, IH, big_inset}};
    UI_Assets *healed = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, seam_art, &healed) == MOTECH_OK && healed, "healed assets build");
    const MoTechImage *rock_out = UI_AssetsRock(healed);
    const MoTechImage *vig_out = UI_AssetsVignette(healed);
    Test_Check(rock_out && rock_out->width == RW * MENU_ROCK_ZOOM && rock_out->height == RH * MENU_ROCK_ZOOM,
               "the small rock of the archive is enlarged");
    Test_Check(vig_out && vig_out->width == 256 && vig_out->height == 144, "smooth vignette texture builds");
    const uint8_t *row = rock_out->rgba + (size_t)140 * MENU_ROCK_ZOOM * rock_out->width * 4u;
    int widest = 0, darkest = 255;
    for (size_t x = 1; x < rock_out->width; ++x) {
        const int step = abs(row[4 * x] - row[4 * (x - 1)]);
        widest = step > widest ? step : widest;
        darkest = row[4 * x] < darkest ? row[4 * x] : darkest;
    }
    Test_Check(widest <= SOFT, "the inset has no edge left in the rock");
    Test_Check(darkest == INSET_TONE && row[0] == ROCK_TONE,
               "the inset and the rock keep their tones away from the seam");
    UI_AssetsFree(healed);
    free(big_rock);
    free(big_inset);

    art[UI_ART_ROCK_INSET].rgba = nullptr;
    UI_Assets *refused = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &refused) == MOTECH_ERR_NOT_FOUND && !refused,
               "an art with no pixels is refused and nothing stands in for it");
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
}

/**
 * Runs the text and assets checks.
 * @return 0 when every check passes
 */
int main(void)
{
    static uint8_t bank_px[BANKS][(UI_FONT_COLUMNS * PITCH_W) * (UI_FONT_ROWS * PITCH_H) * 4];
    MoTechImage atlas[BANKS];
    const MoTechImage *banks[BANKS];
    for (int b = 0; b < BANKS; b++) {
        memset(bank_px[b], 255 - b, sizeof bank_px[b]);
        atlas[b] = (MoTechImage){UI_FONT_COLUMNS * PITCH_W, UI_FONT_ROWS * PITCH_H, bank_px[b]};
        banks[b] = &atlas[b];
    }
    check_font(banks);
    UI_FontMetrics m;
    fake_metrics(&m, BANKS);
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "font");
    /* the scale for each picture height: the fitted picture is lines over 222 grid rows, 4.865, 3.5, 9.0 and 49.5 */
    check_scale(&font, 1080.0f, 1080.0f / 222.0f);
    check_scale(&font, 777.0f, 3.5f);
    check_scale(&font, 1999.0f, 9.0f);
    check_scale(&font, 10984.0f, 49.5f);
    check_own_cell(banks);
    check_neighbours();
    check_pad_refusals();
    check_emit(banks);
    check_letters(banks);
    check_metrics_decode();
    check_metrics_file();
    check_art(banks);
    check_bad_numbers(banks);
    return 0;
}
