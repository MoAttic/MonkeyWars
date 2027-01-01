/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mark of a stage (code/ui/ui_mark.c), painted into a small picture and read back: the ring, the center and the light behind them in
 * every state, at several sizes of a cell. */
#include "../ui_mark.h"

#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"

enum { SIDE = 512, PAPER = 0x123456 };

static uint32_t s_picture[SIDE][SIDE];
static int s_quads;
static MwuiRect s_light; /* the bounds of the clear quads */
static int s_refuse_at = -1;

/** Paints a quad. A clear one, the light behind the chosen stage, is counted and leaves the picture alone. */
static int paint(void *self, const MoTechQuad *quad)
{
    (void)self;
    if (s_quads++ == s_refuse_at)
        return MOTECH_ERR_IO;
    const int x0 = (int)quad->dst.x, y0 = (int)quad->dst.y, x1 = x0 + (int)quad->dst.w, y1 = y0 + (int)quad->dst.h;
    Test_Check(x0 >= 0 && y0 >= 0 && x1 <= SIDE && y1 <= SIDE && x1 > x0 && y1 > y0, "every part has pixels and is in the picture");
    if (quad->color.a != 255)
        s_light = (MwuiRect){fminf(s_light.x0, quad->dst.x), fminf(s_light.y0, quad->dst.y), fmaxf(s_light.x1, quad->dst.x + quad->dst.w),
                             fmaxf(s_light.y1, quad->dst.y + quad->dst.h)};
    for (int y = y0; quad->color.a == 255 && y < y1; y++)
        for (int x = x0; x < x1; x++)
            s_picture[y][x] = (uint32_t)quad->color.r << 16U | (uint32_t)quad->color.g << 8U | quad->color.b;
    return MOTECH_OK;
}

static const MoTechRendererApi k_api = {.draw_quad = paint};

/** Draws a mark in the middle of a fresh picture and gives its box. */
static MwuiRect draw(const MwuiNode *node, float cell, UI_MarkState state)
{
    const float w = roundf(node->cells.w * cell), h = roundf(node->cells.h * cell);
    const float x = floorf(((float)SIDE - w) * 0.5f), y = floorf(((float)SIDE - h) * 0.5f);
    const MwuiBox box = {.node = node, .rect = {x, y, x + w, y + h}};
    for (int i = 0; i < SIDE * SIDE; i++)
        s_picture[i / SIDE][i % SIDE] = PAPER;
    s_quads = 0;
    s_light = (MwuiRect){SIDE, SIDE, 0, 0};
    Test_Check(UI_MarkDraw(&k_api, &box, state) == MOTECH_OK, "the mark draws");
    return box.rect;
}

static uint32_t middle(void)
{
    return s_picture[SIDE / 2][SIDE / 2];
}

/** The bounds of everything painted. */
static MwuiRect painted(void)
{
    MwuiRect box = {SIDE, SIDE, 0, 0};
    for (int i = 0; i < SIDE * SIDE; i++)
        if (s_picture[i / SIDE][i % SIDE] != PAPER) {
            const float x = (float)(i % SIDE), y = (float)(i / SIDE);
            box = (MwuiRect){fminf(box.x0, x), fminf(box.y0, y), fmaxf(box.x1, x + 1.0f), fmaxf(box.y1, y + 1.0f)};
        }
    return box;
}

static int count_of(uint32_t rgb)
{
    int count = 0;
    for (int i = 0; i < SIDE * SIDE; i++)
        count += s_picture[i / SIDE][i % SIDE] == rgb;
    return count;
}

/** The body colours of the parts at full brightness. */
enum { GOLD = 0xFFC424, WHITE = 0xE8EAEC, DONE = 0xE28900 };

/** Checks that a soft light lies behind a stage and that nothing solid stands past its ring, so no line goes round it. */
static void lit_softly(MwuiRect at, float cell)
{
    const MwuiRect solid = painted();
    Test_Check(fabsf(at.x0 - s_light.x0 - UI_MARK_REACH * cell) <= 1.0f && fabsf(s_light.y1 - at.y1 - UI_MARK_REACH * cell) <= 1.0f,
               "a soft light reaches past the stage");
    Test_Check(solid.x0 >= at.x0 - 0.6f * cell - 1.0f && solid.y0 >= at.y0 - 0.6f * cell - 1.0f && solid.x1 <= at.x1 + 0.6f * cell + 1.0f &&
                   solid.y1 <= at.y1 + 0.6f * cell + 1.0f,
               "and no bracket or frame stands round it");
}

static void rings(const MwuiNode *open, const MwuiNode *done, float cell)
{
    (void)draw(open, cell, (UI_MarkState){.glow = 1.0f});
    Test_Check(s_quads == 0, "an open stage nobody points at has no mark");
    MwuiRect at = draw(done, cell, (UI_MarkState){.glow = 1.0f});
    MwuiRect bounds = painted();
    Test_Check(middle() == DONE && bounds.x0 > at.x0 && bounds.y0 > at.y0 && bounds.x1 < at.x1 && bounds.y1 < at.y1,
               "a finished one has a solid center inside its ring");
    Test_Check(s_light.x1 == 0.0f, "and no light while nobody is on it");

    at = draw(open, cell, (UI_MarkState){.hovered = true, .glow = 0.8f});
    Test_Check(count_of(WHITE) > 0 && count_of(GOLD) == 0 && middle() != WHITE && middle() != GOLD && middle() != DONE,
               "the pointer gives a white ring that is open and does not pulse, and no gold");
    lit_softly(at, cell);
    (void)draw(done, cell, (UI_MarkState){.hovered = true, .glow = 1.0f});
    Test_Check(count_of(WHITE) > 0 && middle() == DONE, "a finished one under the pointer keeps its center");

    at = draw(open, cell, (UI_MarkState){.focused = true, .glow = 1.0f});
    Test_Check(middle() != GOLD && middle() != DONE && count_of(GOLD) > 0 && count_of(WHITE) == 0,
               "the chosen stage has a gold ring, which is open while the stage is");
    lit_softly(at, cell);
    for (int y = 0; y < SIDE; y++)
        for (int x = 0; x < SIDE; x++)
            Test_Check((s_picture[y][x] == PAPER) == (s_picture[SIDE - 1 - y][x] == PAPER) || cell < 3.0f || (int)(at.y1 - at.y0) % 2 != 0,
                       "the upper half is as large as the lower one");
    (void)draw(open, cell, (UI_MarkState){.focused = true, .hovered = true, .glow = 1.0f});
    Test_Check(count_of(GOLD) == 0 && count_of(WHITE) > 0, "the pointer on it turns its ring white");
    (void)draw(done, cell, (UI_MarkState){.focused = true, .glow = 1.0f});
    Test_Check(middle() == GOLD, "a chosen one that is finished has a solid gold center");
    (void)draw(done, cell, (UI_MarkState){.focused = true, .glow = 200.0f / 255.0f});
    Test_Check(middle() == 0xC89A1C, "the gold pulses in brightness");
}

/** The ground of a link row: dark with no line on any edge, and the sign at its right end in the colour of its words. The chosen one leaves
 * its ground to the yellow background of the row. */
static void link_rows(void)
{
    enum { WORDS = 0xA67E46, LIT = 0xDDAA4C };
    static const MwuiNode link = {.kind = MWUI_MARK, .id = 1, .mark = MWUI_MARK_LINK, .cells = {0, 0, 200, 40}};
    static const float cells[] = {0.5f, 1.0f, 2.4f};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++) {
        MwuiRect at = draw(&link, cells[i], (UI_MarkState){.words = WORDS});
        const int x0 = (int)at.x0, y0 = (int)at.y0, x1 = (int)at.x1 - 1, y1 = (int)at.y1 - 1;
        Test_Check(s_light.x0 == at.x0 && s_light.y0 == at.y0 && s_light.x1 == at.x1 && s_light.y1 == at.y1, "the ground fills its row");
        for (int x = x0; x <= x1; x++)
            Test_Check(s_picture[y0][x] == PAPER && s_picture[y1][x] == PAPER, "no line runs above or below");
        for (int y = y0; y <= y1; y++)
            Test_Check(s_picture[y][x0] == PAPER && s_picture[y][x1] == PAPER, "and none at an end");
        const float tall = at.y1 - at.y0;
        int sign = 0;
        for (int y = y0 + 6; y < y1 - 5; y++)
            for (int x = x0 + 6; x < x1 - 5; x++) {
                const bool inked = s_picture[y][x] == WORDS;
                Test_Check(!inked || (float)x > at.x1 - tall, "nothing but the sign stands in the row, and that at its right end");
                sign += inked;
            }
        Test_Check(sign > 0 && count_of(GOLD) + count_of(WHITE) == 0, "the sign has the colour of the words");
        (void)draw(&link, cells[i], (UI_MarkState){.focused = true, .words = LIT});
        Test_Check(count_of(LIT) > 0 && count_of(WORDS) == 0 && s_light.x1 == 0.0f, "and lights up with them, with no dark ground");
    }
}

int main(void)
{
    link_rows();
    static const MwuiNode wide = {.kind = MWUI_MARK, .id = 1, .cells = {0, 0, 16, 12}};
    static const MwuiNode wide_done = {.kind = MWUI_MARK, .id = 1, .done = 1, .cells = {0, 0, 16, 12}};
    static const MwuiNode small = {.kind = MWUI_MARK, .id = 1, .cells = {0, 0, 8, 8}};
    static const MwuiNode small_done = {.kind = MWUI_MARK, .id = 1, .done = 1, .cells = {0, 0, 8, 8}};
    /* The sides of a cell at 480, 720, 1080 and 2074 lines. */
    static const float cells[] = {2.16f, 3.24f, 4.86f, 9.34f};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++) {
        rings(&wide, &wide_done, cells[i]);
        rings(&small, &small_done, cells[i]);
    }
    const MwuiBox box = {.node = &wide, .rect = {100, 100, 180, 160}};
    s_quads = 0;
    s_refuse_at = 7;
    Test_Check(UI_MarkDraw(&k_api, &box, (UI_MarkState){.focused = true, .glow = 1.0f}) == MOTECH_ERR_IO && s_quads == 8,
               "a refused draw ends the mark and is reported");
    s_refuse_at = -1;
    s_quads = 0;
    const MwuiBox none = {.node = &wide, .rect = {100, 100, 100, 100}};
    Test_Check(UI_MarkDraw(&k_api, &none, (UI_MarkState){.focused = true}) == MOTECH_OK && s_quads == 0, "a box with no area draws nothing");
    return 0;
}
