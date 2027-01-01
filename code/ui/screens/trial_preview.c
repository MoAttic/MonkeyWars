/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The stage under the cursor of a map of the Trials. See trial_preview.h.
 */
#include "ui/screens/trial_preview.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "ui/screens/side_window.h"
#include "ui/screens/trials_screens.h"

/** The most lines of the name, of the mode, of the goal and of all of them, and the bytes of a line as a literal key. */
enum { NAME_LINES = 1, MODE_LINES = 1, GOAL_LINES = 2, LINES_MOST = NAME_LINES + MODE_LINES + GOAL_LINES, LINE_BYTES = 66 };
/** The letters one line holds. */
enum { LINE_LETTERS = 16 };
/** How large the gold lines are at most, the most cells from one line to the next, and the rows the words stand between. */
static constexpr float GOLD_LARGE = 0.95f, PITCH = 9.7f, WORDS_TOP = 172.0f, WORDS_FOOT = 207.0f;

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

/** Adds the words under the flight, one line under the other at one pitch: the name, then the gold lines, which are as large as each other. */
static void add_lines(SideWindowPage *page, const TrialPreviewWords *words) {
    static Lines lines;
    const char *keys[LINES_MOST];
    lines.count = 0;
    add_words(words->name, NAME_LINES, &lines);
    const int white = lines.count;
    add_words(words->mode, MODE_LINES, &lines);
    add_words(words->goal, GOAL_LINES, &lines);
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
        if (i < white) {
            line->bank = UI_FONT_STYLE_THIN_WHITE;
            line->even = 0; /* the gold lines have a size of their own */
        } else {
            line->letters = GOLD_LARGE;
        }
    }
}

MwuiNode TrialPreview_Build(const TrialPreviewWords *words) {
    static SideWindowPage page;
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddBlack(&page);
    page.window = SIDE_WINDOW_PREVIEW; /* the flight has the upper part of the window and the words the rest */
    SideWindow_AddArena(&page, TRIALS_ID_VIEW_PREVIEW);
    page.window = SIDE_WINDOW_LOWER;
    add_lines(&page, words);
    return SideWindow_Page(&page);
}
