/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the cursor of a map stands on. See map_preview.h.
 */
#include "ui/screens/map_preview.h"

#include <stdbool.h>
#include <string.h>

#include "qcommon/com_format.h"

/** The most lines of the name, of the mode, of the goal and of all of them, and the bytes of a line as a literal key. */
enum { NAME_LINES = 1, MODE_LINES = 1, GOAL_LINES = 2, LINES_MOST = NAME_LINES + MODE_LINES + GOAL_LINES, LINE_BYTES = 66 };
/** The letters one line holds. */
enum { LINE_LETTERS = 16 };
/** How large the gold lines are at most, the most cells from one line to the next, and the rows the words stand between. */
static constexpr float GOLD_LARGE = 0.95f, PITCH = 9.7f, WORDS_TOP = 172.0f, WORDS_FOOT = 207.0f;
/** The height of the box of a line here, lower than in other windows, so the last one ends over the foot of the opening in the steel. */
static constexpr float PREVIEW_LINE_H = 10.0f;

/** Some lines of words as literal keys. */
typedef struct Lines {
    char text[LINES_MOST][LINE_BYTES];
    int count;
} Lines;

/**
 * Finds the end of the next piece of some words that stays in one line: a word, or a number with the word it counts.
 * @param words The words, from the first letter of the piece.
 * @return Its length.
 */
static size_t piece_of(const char *words) {
    const size_t first = strcspn(words, " "), digits = strspn(words, "0123456789");
    if (digits != first || words[first] == '\0') {
        return first;
    }
    return first + 1 + strcspn(words + first + 1, " ");
}

/**
 * Cuts words into lines of so many letters.
 * @param words The words.
 * @param letters The most letters of a line. A longer piece has a line to itself.
 * @param most The most lines.
 * @param lines Receives the lines after those it has.
 * @return False for words that need more lines, with some of them left in the lines.
 */
static bool cut_words(const char *words, size_t letters, int most, Lines *lines) {
    const int end = lines->count + most;
    size_t used = 0;
    while (*(words += strspn(words, " ")) != '\0') {
        const size_t length = piece_of(words);
        const bool joins = used > 0 && used + 1 + length <= letters;
        if (!joins && lines->count == end) {
            return false;
        }
        if (joins) {
            char *line = lines->text[lines->count - 1];
            const size_t at = strlen(line);
            Com_Text(line + at, LINE_BYTES - at, " %.*s", (int)length, words);
            used += 1 + length;
        } else {
            Com_Text(lines->text[lines->count++], LINE_BYTES, "%c%.*s", MWUI_LITERAL_PREFIX, (int)length, words);
            used = length;
        }
        words += length;
    }
    return true;
}

/** Adds words in one line where that holds them, else in lines as even as they can be: as narrow as fits the most lines. */
static void add_words(const char *words, int most, Lines *lines) {
    const int first = lines->count;
    bool fits = cut_words(words, LINE_LETTERS, 1, lines);
    for (size_t letters = 1; !fits; letters++) {
        lines->count = first;
        fits = cut_words(words, letters, most, lines);
    }
}

/** Adds the words under the picture, one line under the other at one pitch: the name, then the gold lines, which are as large as each other. */
static void add_lines(SideWindowPage *page, const MapPreview *preview) {
    static Lines lines;
    const char *keys[LINES_MOST];
    lines.count = 0;
    add_words(preview->name, NAME_LINES, &lines);
    const int white = lines.count;
    add_words(preview->mode, MODE_LINES, &lines);
    add_words(preview->goal, GOAL_LINES, &lines);
    if (lines.count == 0) {
        return;
    }
    for (int i = 0; i < lines.count; i++) {
        keys[i] = lines.text[i];
    }
    const int first = page->count;
    SideWindow_AddLines(page, &(const SideWindowLines){.key = keys, .count = lines.count, .top = WORDS_TOP, .bottom = WORDS_FOOT, .pitch = PITCH});
    for (int i = 0; i < lines.count; i++) {
        MwuiNode *line = &page->node[first + i];
        line->cells.h = PREVIEW_LINE_H;
        if (i < white) {
            line->bank = UI_FONT_STYLE_THIN_WHITE;
            line->even = 0; /* the gold lines have a size of their own */
        } else {
            line->letters = GOLD_LARGE;
        }
    }
}

/** Adds the picture over the words, on the black that is behind all of the window. */
static void add_picture(SideWindowPage *page, const MapPreview *preview) {
    const SideWindow whole = page->window;
    const bool right = whole == SIDE_WINDOW_RIGHT_LOWER;
    page->window = right ? SIDE_WINDOW_RIGHT_PREVIEW : SIDE_WINDOW_PREVIEW;
    switch (preview->picture) {
    case MAP_PREVIEW_FLIGHT:
        SideWindow_AddArena(page, right ? MAP_PREVIEW_DRAWER_VIEW : MAP_PREVIEW_VIEW);
        break;
    case MAP_PREVIEW_PLAN:
        SideWindow_AddGlass(page);
        SideWindow_Add(page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = preview->plan, .fit = MWUI_FIT_CONTAIN,
                                        .cells = SideWindow_Box(page->window)});
        break;
    case MAP_PREVIEW_SHUTTER:
        SideWindow_AddShutter(page);
        break;
    }
    page->window = whole;
}

void MapPreview_Add(SideWindowPage *page, const MapPreview *preview) {
    add_picture(page, preview);
    add_lines(page, preview);
}

MwuiNode MapPreview_Build(const MapPreview *preview) {
    static SideWindowPage page;
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddBlack(&page);
    MapPreview_Add(&page, preview);
    return SideWindow_Page(&page);
}
