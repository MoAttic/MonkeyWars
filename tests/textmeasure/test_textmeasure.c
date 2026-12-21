/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/textmeasure.h"

/* The release presets define NDEBUG, so the checks must not be assert. */
#define assert(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            abort(); \
        } \
    } while (0)

/* A fake font: width depends on the letter, so every string measures differently. */
static int fake_width(void *user, int font, unsigned char ch)
{
    (void)user;
    return 4 + (int)(ch % 7) + font;
}
static int fake_spacing(void *user, int font) { (void)user; return 1 + font; }
static int fake_height(void *user, int font) { (void)user; return 12 + font; }
static int fake_top(void *user, int font) { (void)user; return 2 + font; }

static const FontReader reader = {fake_width, fake_spacing, fake_height, fake_top, 0};

static const char *const values[] = {
    "ON", "OFF", "1280 X 720", "1920 X 1080", "VIDEO", "GAME", "CONTROLS", "FULLSCREEN", "A", "", "MSAA 8X",
    "BORDERLESS WINDOW",
};

static void check_gap(int menu_width, float scale, int font)
{
    /* The arrow gap as options_center_selector builds it, in menu pixels. */
    const int selector = menu_width, span = 100, arrow = 12;
    const int left_x = (selector - span) / 2 - arrow;
    const int right_x = selector - (selector - span) / 2;
    PixelBox gap;
    gap.first = left_x + arrow + 2;
    gap.second = right_x - 2 - 1;
    gap.third = 0;
    gap.fourth = 11;
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        const unsigned char *text = (const unsigned char *)values[i];
        const int length = (int)strlen(values[i]);
        const TextExtent extent = text_extent(&reader, font, text, length);
        const PixelBox box = text_box(&reader, font, text, length, scale, scale, &gap, ALIGN_CENTER, VALIGN_MIDDLE);
        const int width = (int)((float)extent.width * scale);
        const int left_gap = box.first - gap.first;
        const int right_gap = gap.second - box.second;
        assert(box.second - box.first + 1 == width);
        assert(width > rect_width(&gap) || (left_gap - right_gap <= 1 && right_gap - left_gap <= 1));
        /* The hover box is the drawn box. */
        if (width > 0) {
            assert(text_hit(&box, box.first, box.third));
            assert(text_hit(&box, box.second, box.fourth));
            assert(!text_hit(&box, box.first - 1, box.third));
            assert(!text_hit(&box, box.second + 1, box.third));
            assert(!text_hit(&box, box.first, box.third - 1));
            assert(!text_hit(&box, box.first, box.fourth + 1));
        }
    }
}

int main(void)
{
    /* The width is the glyph widths plus spacing between glyphs, as Node_MeasureTextPrefix sums it. */
    const TextExtent extent = text_extent(&reader, 0, (const unsigned char *)"ON", 2);
    assert(extent.width == fake_width(0, 0, 'O') + fake_width(0, 0, 'N') + 1);
    assert(extent.height == 12 && extent.ascent == 2);
    assert(text_extent(&reader, 0, (const unsigned char *)"", 0).width == 0);

    const PixelBox area = {10, 109, 0, 11};
    assert(text_left(&area, 100, ALIGN_CENTER) == 10);
    assert(text_left(&area, 41, ALIGN_CENTER) == 40);
    assert(text_left(&area, 40, MWUI_ALIGN_RIGHT) == 70);
    assert(text_left(&area, 40, ALIGN_LEFT) == 10);

    /* 1280x720 and 1920x1080 menu scales over the 320 wide menu. */
    for (int font = 0; font < 3; ++font) {
        check_gap(284, 1.0f, font);
        check_gap(284, 1.5f, font);
        check_gap(287, 1.0f, font);
        check_gap(287, 1.5f, font);
    }
    return 0;
}
