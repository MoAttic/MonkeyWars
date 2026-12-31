/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mark of a stage (code/ui/ui_mark.c), painted into a small picture and read back: the brackets, the ring and the center in
 * every state, at several sizes of a cell. */
#include "../ui_mark.h"

#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"

enum { SIDE = 512, PAPER = 0x123456 };

static uint32_t s_picture[SIDE][SIDE];
static int s_quads;
static int s_refuse_at = -1;

/** Paints a quad. A clear one, the light behind the chosen stage, is counted and leaves the picture alone. */
static int paint(void *self, const MoTechQuad *quad)
{
    (void)self;
    if (s_quads++ == s_refuse_at)
        return MOTECH_ERR_IO;
    const int x0 = (int)quad->dst.x, y0 = (int)quad->dst.y, x1 = x0 + (int)quad->dst.w, y1 = y0 + (int)quad->dst.h;
    Test_Check(x0 >= 0 && y0 >= 0 && x1 <= SIDE && y1 <= SIDE && x1 > x0 && y1 > y0, "every part has pixels and is in the picture");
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

static void rings(const MwuiNode *open, const MwuiNode *done, float cell)
{
    (void)draw(open, cell, (UI_MarkState){.glow = 1.0f});
    Test_Check(s_quads == 0, "an open stage nobody points at has no mark");
    MwuiRect at = draw(done, cell, (UI_MarkState){.glow = 1.0f});
    MwuiRect bounds = painted();
    Test_Check(middle() == DONE && bounds.x0 > at.x0 && bounds.y0 > at.y0 && bounds.x1 < at.x1 && bounds.y1 < at.y1,
               "a finished one has a solid center inside its ring");

    at = draw(open, cell, (UI_MarkState){.hovered = true, .glow = 0.8f});
    Test_Check(count_of(WHITE) > 0 && count_of(GOLD) == 0 && middle() != WHITE && middle() != GOLD && middle() != DONE,
               "the pointer gives a white ring that is open and does not pulse, and no gold");
    bounds = painted();
    Test_Check(bounds.x0 > at.x0 - UI_MARK_REACH_X * cell, "and no brackets");
    (void)draw(done, cell, (UI_MarkState){.hovered = true, .glow = 1.0f});
    Test_Check(count_of(WHITE) > 0 && middle() == DONE, "a finished one under the pointer keeps its center");

    at = draw(open, cell, (UI_MarkState){.focused = true, .glow = 1.0f});
    bounds = painted();
    Test_Check(middle() != GOLD && middle() != DONE && count_of(GOLD) > 0 && count_of(WHITE) == 0,
               "the chosen stage has a gold ring, which is open while the stage is");
    Test_Check(fabsf(at.x0 - bounds.x0 - (UI_MARK_REACH_X + 0.6f) * cell) <= 1.0f && fabsf(bounds.y1 - at.y1 - (UI_MARK_REACH_Y + 0.6f) * cell) <= 1.0f,
               "and brackets that stand out past it with their black line");
    Test_Check(s_picture[(int)bounds.y0][(int)bounds.x0] == PAPER && s_picture[(int)bounds.y0 + 1][SIDE / 2] == PAPER &&
                   s_picture[SIDE / 2][(int)bounds.x0 + 1] == PAPER,
               "whose corners are stepped and which leave a gap on every side");
    for (int y = 0; y < SIDE; y++)
        for (int x = 0; x < SIDE; x++)
            Test_Check((s_picture[y][x] == PAPER) == (s_picture[SIDE - 1 - y][x] == PAPER) || cell < 3.0f || (int)(at.y1 - at.y0) % 2 != 0,
                       "the upper half is as large as the lower one");
    (void)draw(open, cell, (UI_MarkState){.focused = true, .hovered = true, .glow = 1.0f});
    Test_Check(count_of(GOLD) > 0 && count_of(WHITE) > 0, "the pointer on it turns its ring white and leaves its brackets gold");
    (void)draw(done, cell, (UI_MarkState){.focused = true, .glow = 1.0f});
    Test_Check(middle() == GOLD, "a chosen one that is finished has a solid gold center");
    (void)draw(done, cell, (UI_MarkState){.focused = true, .glow = 200.0f / 255.0f});
    Test_Check(middle() == 0xC89A1C, "the gold pulses in brightness");
}

/** The frame of a link row: a line on every edge in the colour of its words, a dark ground and the sign at its right end. */
static void link_rows(void)
{
    enum { WORDS = 0xA67E46, LIT = 0xDDAA4C };
    static const MwuiNode link = {.kind = MWUI_MARK, .id = 1, .mark = MWUI_MARK_LINK, .cells = {0, 0, 200, 40}};
    static const float cells[] = {0.5f, 1.0f, 2.4f};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++) {
        MwuiRect at = draw(&link, cells[i], (UI_MarkState){.words = WORDS});
        const int x0 = (int)at.x0, y0 = (int)at.y0, x1 = (int)at.x1 - 1, y1 = (int)at.y1 - 1;
        const MwuiRect bounds = painted();
        Test_Check(bounds.x0 == at.x0 && bounds.y0 == at.y0 && bounds.x1 == at.x1 && bounds.y1 == at.y1, "the frame fills its row");
        for (int x = x0; x <= x1; x++)
            Test_Check(s_picture[y0][x] == WORDS && s_picture[y1][x] == WORDS, "a line above and below");
        for (int y = y0; y <= y1; y++)
            Test_Check(s_picture[y][x0] == WORDS && s_picture[y][x1] == WORDS, "and at both ends");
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
        Test_Check(count_of(LIT) > 0 && count_of(WORDS) == 0, "and lights up with them");
    }
}

int main(void)
{
    link_rows();
    static const MwuiNode wide = {.kind = MWUI_MARK, .id = 1, .cells = {0, 0, 16, 12}};
    static const MwuiNode wide_done = {.kind = MWUI_MARK, .id = 1, .done = 1, .cells = {0, 0, 16, 12}};
    static const MwuiNode small = {.kind = MWUI_MARK, .id = 1, .cells = {0, 0, 8, 8}};
    static const MwuiNode small_done = {.kind = MWUI_MARK, .id = 1, .done = 1, .cells = {0, 0, 8, 8}};
    static const MwuiNode boss = {.kind = MWUI_MARK, .id = 1, .mark = MWUI_MARK_FRAME, .done = 1, .cells = {0, 0, 21, 31}};
    static const MwuiNode arch = {.kind = MWUI_MARK, .id = 1, .mark = MWUI_MARK_BRACKETS, .cells = {0, 0, 22, 22}};
    /* The sides of a cell at 480, 720, 1080 and 2074 lines. */
    static const float cells[] = {2.16f, 3.24f, 4.86f, 9.34f};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++) {
        rings(&wide, &wide_done, cells[i]);
        rings(&small, &small_done, cells[i]);
        (void)draw(&boss, cells[i], (UI_MarkState){.glow = 1.0f});
        Test_Check(s_quads == 0, "a finished portrait needs no mark");
        (void)draw(&boss, cells[i], (UI_MarkState){.focused = true, .glow = 1.0f});
        Test_Check(middle() == PAPER && count_of(GOLD) > 0, "a chosen portrait has a gold frame and brackets and keeps its picture");
        (void)draw(&boss, cells[i], (UI_MarkState){.focused = true, .hovered = true, .glow = 1.0f});
        Test_Check(middle() == PAPER && count_of(GOLD) > 0 && count_of(WHITE) > 0, "and a white frame under the pointer");
        (void)draw(&arch, cells[i], (UI_MarkState){.hovered = true, .glow = 1.0f});
        Test_Check(s_quads == 0, "one that takes the brackets alone has a light of its own under the pointer");
        (void)draw(&arch, cells[i], (UI_MarkState){.focused = true, .hovered = true, .glow = 1.0f});
        Test_Check(count_of(GOLD) > 0 && count_of(WHITE) == 0 && middle() != GOLD, "and a chosen one has its brackets alone");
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
