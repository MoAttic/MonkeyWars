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

/** The lines under the flight on a run: the letters of the longest one that is not cut, how large the gold ones are at most, the cells from one
 * to the next, and the rows the name and the gold lines stand between. */
enum { RUN_LETTERS = 16, RUN_MODE_LINES = 1, RUN_GOAL_LINES = 2 };
static constexpr float RUN_GOLD_LARGE = 0.95f, RUN_GOLD_PITCH = 8.5f;
static constexpr float RUN_NAME_TOP = 59.0f, RUN_NAME_FOOT = 71.0f, RUN_GOLD_TOP = 66.0f, RUN_GOLD_FOOT = 90.0f;

/** The list in the lower window of a run, from the top. */
static const struct ListRow {
    int id;
    const char *words;
} k_list[] = {{TRIALS_ID_INVENTORY, "=INVENTORY"}, {TRIALS_ID_LOADOUT, "=LOADOUT"}, {TRIALS_ID_OPTIONS, TRIAL_DRAWER_OPTIONS_KEY}};
enum { LIST_ROWS = sizeof k_list / sizeof k_list[0] };
/** The box of its first row, the cells from one to the next and how large its words are at most. */
static const MwuiCells k_first_row = {202, 139.5f, 62, 16};
static constexpr float LIST_PITCH = 20.0f, LIST_LARGE = 1.5f;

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

/** Builds the words of a run under the flight: the name in white on one line, and the mode and the goal in gold under it. */
static void build_run_words(const TrialDrawerWords *words, SideWindowPage *page) {
    static Lines name, gold;
    name.count = gold.count = 0;
    add_words(words->name, RUN_LETTERS, 1, &name);
    add_words(words->mode, RUN_LETTERS, RUN_MODE_LINES, &gold);
    add_words(words->goal, RUN_LETTERS, RUN_GOAL_LINES, &gold);
    SideWindow_Begin(page, SIDE_WINDOW_RIGHT_UPPER);
    if (name.count > 0) {
        add_lines(page, &name, RUN_NAME_TOP, RUN_NAME_FOOT, NAME_PITCH);
        page->node[0].bank = UI_FONT_STYLE_THIN_WHITE;
        page->node[0].even = 0; /* the gold lines have a size of their own */
    }
    const int first = page->count;
    if (gold.count > 0) {
        add_lines(page, &gold, RUN_GOLD_TOP, RUN_GOLD_FOOT, RUN_GOLD_PITCH);
    }
    for (int i = first; i < page->count; i++) {
        page->node[i].letters = RUN_GOLD_LARGE;
    }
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

/** Adds the flight through the arena to its window, or the dark glass of that window while the drawer moves. */
static void add_flight(SideWindowPage *page, int view) {
    if (TrialDrawer_Stands()) {
        SideWindow_AddArena(page, view);
    } else {
        SideWindow_AddBlack(page);
        SideWindow_AddGlass(page);
    }
}

/**
 * Builds the two windows. On a run the flight is the upper part of the upper window and the rest of that is black, for the words.
 * @param run Whether the drawer is over the map of a run.
 * @param pages Receives the page of each.
 */
static void build_windows(bool run, MwuiNode pages[2]) {
    static SideWindowPage upper, lower;
    SideWindow_Begin(&upper, SIDE_WINDOW_RIGHT_UPPER);
    SideWindow_Begin(&lower, SIDE_WINDOW_RIGHT_LOWER);
    SideWindow_AddBlack(&upper);
    if (run) {
        upper.window = SIDE_WINDOW_RIGHT_PREVIEW;
        add_flight(&upper, TRIALS_ID_VIEW_PREVIEW);
        SideWindow_AddBlack(&lower);
        SideWindow_AddGlass(&lower);
    } else {
        SideWindow_AddGlass(&upper);
        add_flight(&lower, TRIALS_ID_VIEW_DRAWER);
    }
    slide(upper.node, upper.count);
    slide(lower.node, lower.count);
    pages[0] = SideWindow_Page(&upper);
    pages[1] = SideWindow_Page(&lower);
}

bool TrialDrawerPage_Lists(int id) {
    bool listed = false;
    for (int i = 0; i < LIST_ROWS; i++) {
        listed = listed || k_list[i].id == id;
    }
    return listed;
}

/**
 * Builds the list. Up and down step through it, and left and a step up from its first row go back to the room. A press leaves the cursor on
 * its room. The rows take nothing while the drawer is on its way in.
 * @param room The row of the chosen room.
 * @param out Receives the rows.
 */
static void build_list(int room, MwuiNode out[LIST_ROWS]) {
    static MwuiStep steps[LIST_ROWS];
    for (int i = 0; i < LIST_ROWS; i++) {
        MwuiCells at = k_first_row;
        at.y += LIST_PITCH * (float)i;
        const int above = i > 0 ? k_list[i - 1].id : room;
        const int under = i + 1 < LIST_ROWS ? k_list[i + 1].id : 0;
        steps[i] = (MwuiStep){.left = room, .up = above, .down = under};
        out[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = k_list[i].id, .text_key = words_show() ? k_list[i].words : nullptr, .bare = 1, .thin = 1,
                            .bar = MWUI_BAR_CURSOR, .round = 1, .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                            .letters = LIST_LARGE, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .step = &steps[i], .disabled = !TrialDrawer_IsOut(),
                            .undimmed = 1, .cells = at};
    }
}

/**
 * Builds what takes the pointer. A tap on the drawer is one on the stage it shows. On a run that is a tap on its upper window, the list takes
 * its own, and the steel around both takes the pointer and does nothing, so a tap beside a row starts no match. On its way in the drawer
 * takes the pointer from the map under it and does nothing.
 * @param room The row of the chosen room of a run, 0 for the mission tree.
 * @return The page.
 */
static MwuiNode build_press(int room) {
    static const MwuiStep no_step = {0};
    static MwuiNode nodes[2 + LIST_ROWS];
    int count = 0;
    if (room != 0) {
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_CONSOLE, .bare = 1, .disabled = 1, .cells = k_steel};
    }
    nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_DRAWER, .bare = 1, .press = MWUI_PRESS_KEEPS, .step = &no_step,
                                .disabled = !TrialDrawer_IsOut(), .cells = room != 0 ? (MwuiCells)SIDE_WINDOW_RIGHT_UPPER_CELLS : k_steel};
    if (room != 0) {
        build_list(room, &nodes[count]);
        count += LIST_ROWS;
    }
    slide(nodes, count);
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = nodes, .child_count = count};
}

void TrialDrawerPage_Build(const TrialDrawerWords *words, MwuiNode pages[TRIAL_DRAWER_PAGES]) {
    static SideWindowPage says;
    static ConsoleStrapPage strap;
    static MwuiNode steel[CONSOLE_STEEL_NODES];
    int count = 2;

    build_windows(words->room != 0, pages);

    static const MwuiCells window = SIDE_WINDOW_RIGHT_UPPER_CELLS;
    const int pieces = ConsoleSteel_Build(CONSOLE_SIDE_RIGHT, window.x, 0.0f, steel);
    slide(steel, pieces);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = steel, .child_count = pieces};

    pages[count] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &strap); /* one plain plate between the windows */
    slide(strap.node, pages[count].child_count);
    count++;

    if (words->room != 0) {
        build_run_words(words, &says);
    } else {
        build_words(words, &says);
    }
    slide(says.node, says.count);
    says.count = words_show() ? says.count : 0;
    pages[count++] = SideWindow_Page(&says);

    pages[count++] = build_press(words->room);
    static_assert(TRIAL_DRAWER_PAGES == 6, "the pages above");
}
