/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two windows in the steel of a console. See side_window.h.
 */
#include "ui/screens/side_window.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/** The height of a caption, which holds the cells of its letters at their largest. */
static constexpr float CAPTION_H = 16.0f;
/** How large the words of a list are, and the part of the room its labels take. */
static constexpr float COUNT_LETTERS = 1.15f, COUNT_LABEL_SHARE = 0.64f;

/** The height of the box of the four dots in an empty window. */
static constexpr float DOTS_H = 12.0f;

static const MwuiCells k_windows[SIDE_WINDOWS] = {[SIDE_WINDOW_UPPER] = SIDE_WINDOW_UPPER_CELLS,
                                                  [SIDE_WINDOW_LOWER] = SIDE_WINDOW_LOWER_CELLS,
                                                  [SIDE_WINDOW_RIGHT_UPPER] = SIDE_WINDOW_RIGHT_UPPER_CELLS,
                                                  [SIDE_WINDOW_RIGHT_LOWER] = SIDE_WINDOW_RIGHT_LOWER_CELLS,
                                                  [SIDE_WINDOW_PREVIEW] = CONSOLE_BAY_PREVIEW,
                                                  [SIDE_WINDOW_RIGHT_PREVIEW] = CONSOLE_BAY_DRAWER_PREVIEW};

MwuiCells SideWindow_Box(SideWindow window) {
    return k_windows[window];
}

MwuiCells SideWindow_Room(SideWindow window) {
    const MwuiCells at = k_windows[window];
    return (MwuiCells){at.x + SIDE_WINDOW_PAD, at.y + SIDE_WINDOW_PAD, at.w - 2.0f * SIDE_WINDOW_PAD, at.h - 2.0f * SIDE_WINDOW_PAD};
}

MwuiNode SideWindow_Line(SideWindow window, const char *key, int bank, float y, float h) {
    const MwuiCells room = SideWindow_Room(window);
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .thin = 1, .fits = 1, .bank = bank, .align = MWUI_ALIGN_CENTRE,
                      .cells = {room.x, y, room.w, h}};
}

void SideWindow_Begin(SideWindowPage *page, SideWindow window) {
    page->window = window;
    page->count = 0;
}

void SideWindow_Add(SideWindowPage *page, MwuiNode node) {
    if (page->count >= SIDE_WINDOW_NODES) {
        (void)fprintf(stderr, "side window: more than %d nodes\n", (int)SIDE_WINDOW_NODES);
        abort();
    }
    page->node[page->count++] = node;
}

void SideWindow_AddGlass(SideWindowPage *page) {
    const MwuiCells at = k_windows[page->window];
    const MwuiNode glass[] = {SIDE_WINDOW_GLASS(at.x, at.y, at.w, at.h)};
    for (size_t i = 0; i < sizeof glass / sizeof glass[0]; i++) {
        SideWindow_Add(page, glass[i]);
    }
}

void SideWindow_AddShutter(SideWindowPage *page) {
    const MwuiCells room = SideWindow_Room(page->window);
    SideWindow_AddGlass(page);
    SideWindow_Add(page, SideWindow_Line(page->window, "=. . . .", UI_FONT_STYLE_THIN_GOLD, room.y + 0.5f * (room.h - DOTS_H), DOTS_H));
}

void SideWindow_AddBlack(SideWindowPage *page) {
    SideWindow_Add(page, (MwuiNode){.kind = MWUI_FILL, .cells = k_windows[page->window]});
}

void SideWindow_AddArena(SideWindowPage *page, int view) {
    const MwuiCells at = k_windows[page->window];
    SideWindow_Add(page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = view, .window = MWUI_WINDOW_ARENA, .floats = 1, .cells = at});
    const int first = page->count;
    SideWindow_AddBlack(page);
    SideWindow_AddShutter(page);
    for (int i = first; i < page->count; i++) {
        page->node[i].waits = 1;
    }
}

/**
 * Finds the first row of some lines that stand in the middle of a part of a window.
 * @param top The first row of the part.
 * @param bottom Its last row.
 * @param count The lines.
 * @param pitch The most cells from one to the next, which receives those that fit.
 * @return The first row of the first line.
 */
static float first_row(float top, float bottom, int count, float *pitch) {
    const float gaps = (float)(count - 1);
    if (count > 1) {
        *pitch = fminf(*pitch, (bottom - top - SIDE_WINDOW_LINE_H) / gaps);
    }
    return 0.5f * (top + bottom - gaps * *pitch - SIDE_WINDOW_LINE_H);
}

void SideWindow_AddLines(SideWindowPage *page, const SideWindowLines *lines) {
    const MwuiCells room = SideWindow_Room(page->window);
    const bool part = lines->bottom > lines->top;
    const float top = part ? lines->top : room.y;
    const float bottom = part ? lines->bottom : room.y + room.h;
    float pitch = lines->pitch > 0.0f ? lines->pitch : SIDE_WINDOW_PITCH;
    const float first = first_row(top, bottom, lines->count, &pitch);
    for (int i = 0; i < lines->count; i++) {
        MwuiNode line = SideWindow_Line(page->window, lines->key[i], UI_FONT_STYLE_THIN_GOLD, first + pitch * (float)i, SIDE_WINDOW_LINE_H);
        line.even = 1;
        line.letters = SIDE_WINDOW_LETTERS;
        SideWindow_Add(page, line);
    }
}

void SideWindow_AddCounts(SideWindowPage *page, const SideWindowCount *counts, int count) {
    const MwuiCells room = SideWindow_Room(page->window);
    const float labels = COUNT_LABEL_SHARE * room.w;
    float pitch = SIDE_WINDOW_PITCH;
    const float first = first_row(room.y, room.y + room.h, count, &pitch);
    for (int i = 0; i < count; i++) {
        MwuiNode label = SideWindow_Line(page->window, counts[i].label, UI_FONT_STYLE_THIN_GOLD, first + pitch * (float)i, SIDE_WINDOW_LINE_H);
        label.align = MWUI_ALIGN_LEFT;
        label.letters = COUNT_LETTERS;
        label.cells.w = labels;
        MwuiNode value = label;
        value.text_key = counts[i].value;
        value.align = MWUI_ALIGN_RIGHT;
        value.cells.x = room.x + labels;
        value.cells.w = room.w - labels;
        SideWindow_Add(page, label);
        SideWindow_Add(page, value);
    }
}

void SideWindow_AddCaption(SideWindowPage *page, const char *key) {
    const MwuiCells room = SideWindow_Room(page->window);
    MwuiNode line = SideWindow_Line(page->window, key, UI_FONT_STYLE_THIN_GOLD, room.y + room.h - CAPTION_H, CAPTION_H);
    line.letters = SIDE_WINDOW_LETTERS;
    SideWindow_Add(page, line);
}

MwuiNode SideWindow_Page(const SideWindowPage *page) {
    const bool right = page->window >= SIDE_WINDOW_RIGHT_UPPER;
    return (MwuiNode){.kind = MWUI_PAGE, .hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT, .children = page->node, .child_count = page->count};
}
