/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over a Trials map. See trial_drawer_page.h.
 */
#include "ui/screens/trial_drawer_page.h"

#include <math.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/side_window.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"

/** The lines of the name, of the mode and of the goal, and the bytes of a line as a literal key. */
enum { NAME_LINES = 2, MODE_LINES = 2, GOAL_LINES = 3, GOLD_LINES = MODE_LINES + GOAL_LINES, LINE_BYTES = 66 };
/** The letters a line of the name and one of the others hold before the words go on in the next. */
enum { NAME_LETTERS = 10, GOLD_LETTERS = 12 };
/** How large the gold lines are at most, the cells from one line of the name to the next and from one gold line to the next, and the
 * most and the least cells between the two parts. */
static constexpr float GOLD_LARGE = 1.15f, NAME_PITCH = 13.0f, GOLD_PITCH = 11.0f, GAP_MOST = 12.0f, GAP_LEAST = 2.0f;

/** The box of the steel, and the columns it shows in, which end at the edge of the page: a wider window has free room past that. */
static const MwuiCells k_steel = {TRIAL_DRAWER_LEFT, 2, 100, 217}, k_seen = {TRIAL_DRAWER_LEFT, 0, (float)MWUI_PAGE_COLUMNS - TRIAL_DRAWER_LEFT, 0};

/** Some lines of words as literal keys. */
typedef struct Lines {
    char text[GOLD_LINES][LINE_BYTES];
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

/** Adds words in lines as even as they can be: as narrow as fits the most lines, from so many letters up. */
static void add_words(const char *words, size_t letters, int most, Lines *lines) {
    const int first = lines->count;
    while (!cut_words(words, letters, most, lines)) {
        lines->count = first;
        letters++;
    }
}

/** Finds the longest of some lines. */
static const char *longest_of(const Lines *lines) {
    const char *longest = lines->text[0];
    for (int i = 1; i < lines->count; i++) {
        longest = strlen(lines->text[i]) > strlen(longest) ? lines->text[i] : longest;
    }
    return longest;
}

/** Finds the height of some lines. */
static float height_of(int count, float pitch) {
    return count > 0 ? SIDE_WINDOW_LINE_H + pitch * (float)(count - 1) : 0.0f;
}

/** Adds lines to a window from one row to another. */
static void add_lines(SideWindowPage *page, const Lines *lines, float top, float bottom, float pitch) {
    const char *keys[GOLD_LINES];
    for (int i = 0; i < lines->count; i++) {
        keys[i] = lines->text[i];
    }
    SideWindow_AddLines(page, &(const SideWindowLines){.key = keys, .count = lines->count, .top = top, .bottom = bottom, .pitch = pitch});
}

/** Builds the words in the middle of the upper window: the name in white, and the mode and the goal in gold under it. */
static void build_words(const TrialDrawerWords *words, SideWindowPage *page) {
    static Lines name, gold;
    name.count = gold.count = 0;
    add_words(words->name, NAME_LETTERS, NAME_LINES, &name);
    add_words(words->mode, GOLD_LETTERS, MODE_LINES, &gold);
    add_words(words->goal, GOLD_LETTERS, GOAL_LINES, &gold);
    SideWindow_Begin(page, SIDE_WINDOW_RIGHT_UPPER);
    const MwuiCells room = SideWindow_Room(SIDE_WINDOW_RIGHT_UPPER);
    const float high = height_of(name.count, NAME_PITCH), rest = height_of(gold.count, GOLD_PITCH);
    const float gap = gold.count > 0 ? fmaxf(fminf(room.h - high - rest, GAP_MOST), GAP_LEAST) : 0.0f;
    const float top = room.y + fmaxf(0.5f * (room.h - high - gap - rest), 0.0f);
    if (name.count > 0) {
        add_lines(page, &name, top, top + high, NAME_PITCH);
    }
    for (int i = 0; i < page->count; i++) {
        page->node[i].bank = UI_FONT_STYLE_THIN_WHITE;
        page->node[i].even = 0;
        page->node[i].tall_as = longest_of(&name); /* both lines of a name are one size, and the gold ones have their own */
    }
    const int first = page->count;
    if (gold.count > 0) {
        add_lines(page, &gold, top + high + gap, fminf(top + high + gap + rest, room.y + room.h), GOLD_PITCH);
    }
    for (int i = first; i < page->count; i++) {
        page->node[i].letters = GOLD_LARGE;
    }
}

/**
 * Tells whether the words can be on the page now. A window as wide as the page cuts them as they slide. A wider one shows them past its
 * edge, so there they come once all of their room is on it.
 */
static bool words_show(void) {
    const MwuiCells room = SideWindow_Room(SIDE_WINDOW_RIGHT_UPPER);
    return !TrialDrawer_Spills() || room.x + room.w + TrialDrawer_Shift() <= (float)MWUI_PAGE_COLUMNS;
}

/** Moves nodes to where the drawer is and cuts its pictures at the edge of the page. */
static void slide(MwuiNode *nodes, int count) {
    const float shift = TrialDrawer_Shift();
    for (int i = 0; i < count; i++) {
        nodes[i].cells.x += shift;
        if (nodes[i].kind == MWUI_FILL || nodes[i].kind == MWUI_IMAGE) {
            nodes[i].seen = k_seen;
        }
    }
}

void TrialDrawerPage_Build(const TrialDrawerWords *words, MwuiNode pages[TRIAL_DRAWER_PAGES]) {
    static const MwuiStep no_step = {0};
    static SideWindowPage upper, lower, says;
    static ConsoleStrapPage strap;
    static MwuiNode steel[CONSOLE_STEEL_NODES], press;
    int count = 0;

    SideWindow_Begin(&upper, SIDE_WINDOW_RIGHT_UPPER);
    SideWindow_AddBlack(&upper);
    SideWindow_AddGlass(&upper);
    slide(upper.node, upper.count);
    pages[count++] = SideWindow_Page(&upper);

    SideWindow_Begin(&lower, SIDE_WINDOW_RIGHT_LOWER);
    if (TrialDrawer_Stands()) {
        SideWindow_AddArena(&lower, TRIALS_ID_VIEW_DRAWER);
    } else {
        SideWindow_AddBlack(&lower);
        SideWindow_AddGlass(&lower);
    }
    slide(lower.node, lower.count);
    pages[count++] = SideWindow_Page(&lower);

    static const MwuiCells window = SIDE_WINDOW_RIGHT_UPPER_CELLS;
    const int pieces = ConsoleSteel_Build(CONSOLE_SIDE_RIGHT, window.x, 0.0f, steel);
    slide(steel, pieces);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = steel, .child_count = pieces};

    pages[count] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &strap); /* the drawer has nothing to press */
    slide(strap.node, pages[count].child_count);
    count++;

    build_words(words, &says);
    slide(says.node, says.count);
    says.count = words_show() ? says.count : 0;
    pages[count++] = SideWindow_Page(&says);

    /* A tap on the drawer is one on the stage it shows. On its way in it takes the pointer from the map under it and does nothing. */
    press = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_DRAWER, .bare = 1, .press = MWUI_PRESS_KEEPS, .step = &no_step,
                       .disabled = !TrialDrawer_IsOut(), .cells = k_steel};
    slide(&press, 1);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = &press, .child_count = 1};
    static_assert(TRIAL_DRAWER_PAGES == 6, "the pages above");
}
