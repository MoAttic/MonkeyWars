/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI_Scene trees for screens 17 (match results) and 18 (trial results).
 *
 * Screen 17 is the cartridge results page over the rock: a plain rectangle of glass with the score table, gold lines between its
 * columns, the buttons in one row in its foot and the level name in white under its right corner. The rows over and under the
 * glass are black. Every part takes a share of the width of the window, so the table fills a window of any shape in the same
 * way: PAGE_SIDE stays free at both sides, FIGHTER_SHARE of the rest holds the portrait, the name and the rank, and the numbers
 * and the medals share what is left in equal columns. The table holds one row per player, bots included, best first: the
 * character portrait, the name over the rank or difficulty, FRAGS, DEATHS, two columns the goal of the match picks, HIT% and TAGS
 * in a Quickmatch, and the new medals of the player, up to two. A lost Trial of two players says so under the table. The
 * snapshot names the buttons, which have one width on every page. None of them saves: the match saved by itself as it ended.
 * A sweep to black covers the finished match before either screen opens (cover_screens.h).
 *
 * Screen 18 is the cartridge results page of a trial on the same columns, over the rock: the glass, the headings, the one row
 * of the player with the badge of a boss among its medals, the line of a lost, unlocking or final trial across the middle,
 * the words of the reward over the foot, the buttons and the level name. The game side draws the turning model of the reward in
 * the middle of the glass, over the box UI_ResultsModelPicture gives.
 *
 * Both pages fold in and out as the panes of the other menus do: the glass stops at its size and what stands on it springs.
 * No pixel size is written here: every box is in cells of the menu grid, which stretches over the window.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_cast.h"
#include "motech/status.h"
#include "ui/portrait_key.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"
#include "qcommon/com_format.h"

/** The cells of a table row. */
enum { CELL_PORTRAIT, CELL_NAME, CELL_TITLE, CELL_FRAGS, CELL_DEATHS, CELL_FIRST, CELL_SECOND, CELL_MEDALS, CELL_COUNT };

/** The words of a table row, each in its own buffer. */
enum { WORDS_NAME, WORDS_TITLE, WORDS_FRAGS, WORDS_DEATHS, WORDS_FIRST, WORDS_SECOND, WORDS_COUNT };

/** Children of a page: the glass, the headings, the players, the lines, the two lines of a trial, the save line, the level
 * name and the actions. */
enum { RESULTS_MAX_CHILDREN = 1 + 1 + RESULTS_TABLE_MOST + 1 + 2 + 1 + 1 + 1 };

/** Room of one cell's words, with the literal mark before them, and of a picture's key as UI_PortraitKey writes it. */
enum { RESULTS_WORDS_CAPACITY = RESULTS_TITLE_CAPACITY + 1, RESULTS_KEY_CAPACITY = 16 };

/** The rows the table has room for at the spacing of the cartridge. */
enum { TABLE_ROWS = 4 };

/** The rows of the glass, the heading line, the table, the save line, the actions and the level name, and the height of a line
 * of each font, in cells of the menu grid. */
static constexpr float GLASS_Y = 13.0f;
static constexpr float GLASS_H = 195.0f;
static constexpr float HEADING_Y = 22.0f;
static constexpr float TABLE_Y = 36.0f;
static constexpr float TABLE_H = 144.0f;
static constexpr float STATUS_Y = 181.0f;
static constexpr float STATUS_H = 9.0f;
/** The middle line of a trial result and the line of its reward. */
static constexpr float NOTICE_Y = 115.0f;
static constexpr float REWARD_Y = 172.0f;
static constexpr float ACTION_Y = 187.0f;
static constexpr float ACTION_H = 15.0f;
static constexpr float LEVEL_Y = 211.0f;
static constexpr float VALUE_H = 12.0f;
static constexpr float SMALL_H = 10.0f;

/** The shares of the width: the free space at each side, and of what is between them the column of the fighter. */
static constexpr float PAGE_SIDE = 0.04f, FIGHTER_SHARE = 0.38f;
static constexpr float INSET_X = PAGE_SIDE * (float)MWUI_PAGE_COLUMNS;
static constexpr float INSET_W = (float)MWUI_PAGE_COLUMNS - 2.0f * INSET_X;
static constexpr float FIGHTER_W = FIGHTER_SHARE * INSET_W;
/** The numbers and the medals stand in columns of one width, each this far clear of the line beside it. */
enum { NUMBER_COLUMNS = CELL_COUNT - CELL_FRAGS };
static constexpr float NUMBER_W = (INSET_W - FIGHTER_W) / (float)NUMBER_COLUMNS, NUMBER_CLEAR = 2.0f;
/** The portrait, and the room between it and the words of the fighter. */
static constexpr float PORTRAIT_W = 32.0f, PORTRAIT_GAP = 3.0f;
static constexpr float NAME_X = INSET_X + PORTRAIT_W + PORTRAIT_GAP, NAME_W = FIGHTER_W - PORTRAIT_W - PORTRAIT_GAP;
/** The width of a button, the same whether the page has one of them or three. */
static constexpr float ACTION_W = INSET_W / (float)RESULTS_MAX_ROWS;

/** The room of a column of numbers between its two lines. */
#define NUMBER_COLUMN(place) \
    {INSET_X + FIGHTER_W + (float)(place) * NUMBER_W + NUMBER_CLEAR, NUMBER_W - 2.0f * NUMBER_CLEAR}

/** Where each cell of a row starts and how wide it is. The heading of a value stands in the same column. */
static const struct {
    float x, w;
} k_columns[CELL_COUNT] = {
    [CELL_PORTRAIT] = {INSET_X, PORTRAIT_W}, [CELL_NAME] = {NAME_X, NAME_W},  [CELL_TITLE] = {NAME_X, NAME_W},
    [CELL_FRAGS] = NUMBER_COLUMN(0),         [CELL_DEATHS] = NUMBER_COLUMN(1), [CELL_FIRST] = NUMBER_COLUMN(2),
    [CELL_SECOND] = NUMBER_COLUMN(3),        [CELL_MEDALS] = NUMBER_COLUMN(4),
};

/** The glass of the page: the rock, the shade over it that clears downward and the scanlines. It has square ends and no glow
 * of a console at its sides, for no console stands beside it. */
static const MwuiNode k_glass[] = {
    {.kind = MWUI_FILL, .rock = 1, .pane = 1, .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .pane = 1,
     .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,
     .pane = 1, .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
};
/** The height of the table over the line of a lost Trial of two players, which stands where a reward does on screen 18. */
static constexpr float NOTED_TABLE_H = REWARD_Y - TABLE_Y - 1.0f;
/** The lines go down the one row of a trial result. */
static constexpr float TRIAL_LINE_H = TABLE_H / (float)TABLE_ROWS;

static ResultsView s_view;
static char s_level_text[RESULTS_LEVEL_CAPACITY];
static char s_unlock_text[RESULTS_REWARD_CAPACITY];
static char s_words[RESULTS_TABLE_MOST][WORDS_COUNT][RESULTS_WORDS_CAPACITY];
static char s_portrait_keys[RESULTS_TABLE_MOST][RESULTS_KEY_CAPACITY];
static char s_badge_keys[RESULTS_TABLE_MOST][RESULTS_KEY_CAPACITY];
static char s_medal_keys[RESULTS_TABLE_MOST][RESULTS_MAX_MEDALS][RESULTS_KEY_CAPACITY];

/** Text keys of the last two headings by goal. */
static const char *const k_goal_headings[RESULTS_GOAL_COUNT][2] = {
    [RESULTS_GOAL_FLAGS] = {"results.team", "results.flags"},
    [RESULTS_GOAL_FRAG_TAG] = {"results.hit", "results.tags"},
    [RESULTS_GOAL_DEATHMATCH] = {"results.hit", "results.tags"},
    [RESULTS_GOAL_TEAM_FRAGS] = {"results.hit", "results.team"},
};

/**
 * Names the badge picture of a team, in the order Frontend_ShowResultRankBadge gives them.
 * @param team A team from 0 to RESULTS_TEAM_COUNT - 1.
 * @return The menu archive record of the badge, or -1 for a team outside the range.
 */
int Results_BadgeRecord(int team) {
    static const int records[RESULTS_TEAM_COUNT] = {99, 98, 97, 95, 96};
    return team >= 0 && team < RESULTS_TEAM_COUNT ? records[team] : -1;
}

/**
 * Marks words as literal text.
 * @param out Room for the words and their mark.
 * @param words The words.
 * @return The marked words.
 */
static const char *literal(char out[RESULTS_WORDS_CAPACITY], const char *words) {
    Com_Text(out, RESULTS_WORDS_CAPACITY, "%c%s", MWUI_LITERAL_PREFIX, words);
    return out;
}

/**
 * Writes a number as literal text.
 * @param out Room for the number and its mark.
 * @param value The number.
 * @param unit The words after the number, empty for none.
 * @return The marked number.
 */
static const char *literal_number(char out[RESULTS_WORDS_CAPACITY], int value, const char *unit) {
    Com_Text(out, RESULTS_WORDS_CAPACITY, "%c%d%s", MWUI_LITERAL_PREFIX, value, unit);
    return out;
}

/**
 * Builds a line in the large gold font: a name or a value of the table. Words wider than the box shrink to fit it.
 * @param key The marked words.
 * @param align Where the words stand in the box.
 * @param cells The box.
 * @return The label.
 */
static MwuiNode value_label(const char *key, MwuiAlign align, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .alpha = RESULTS_ALPHA_VALUE, .align = align,
                      .letters = 1.0f, .cells = cells};
}

/**
 * Builds a line in the small font. Words wider than the box shrink to fit it.
 * @param key Its text key, or marked words.
 * @param bank The colour bank of the font.
 * @param align Where the words stand in the box.
 * @param alpha Draw alpha of 255, 0 for opaque.
 * @param cells The box.
 * @return The label.
 */
static MwuiNode small_label(const char *key, UI_FontStyle bank, MwuiAlign align, int alpha, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .thin = 1, .bank = (int)bank, .alpha = alpha,
                      .align = align, .letters = 1.0f, .cells = cells};
}

/**
 * Builds a picture of the menu archive or the portrait of a pack character, under the key UI_PortraitKey gives.
 * @param out Room for the picture's name.
 * @param record The archive record, or PACK_PORTRAIT_FIRST plus the number of a pack character.
 * @param alpha Draw alpha of 255.
 * @param cells The box. A picture in a stack shares the box of the stack instead.
 * @return The picture.
 */
static MwuiNode picture_cell(char out[RESULTS_KEY_CAPACITY], int record, int alpha, MwuiCells cells) {
    UI_PortraitKey(record, out);
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = out, .fit = MWUI_FIT_CONTAIN, .alpha = alpha, .weight = 1.0f,
                      .cells = cells};
}

/**
 * Builds the team cell of a seat: its badge, or an empty cell for a seat of no team.
 * @param index The row.
 * @param team The team of the seat.
 * @param cells The box.
 * @return The cell.
 */
static MwuiNode team_cell(int index, int team, MwuiCells cells) {
    if (team == RESULTS_TEAM_NONE) {
        return (MwuiNode){.kind = MWUI_SPACER, .cells = cells};
    }
    return picture_cell(s_badge_keys[index], Results_BadgeRecord(team), RESULTS_ALPHA_BADGE, cells);
}

/**
 * Builds the medal cell of a seat: its new medals and under them its new awards, or an empty cell for a seat without one.
 * @param index The row.
 * @param seat The seat.
 * @param cells The box.
 * @return The cell.
 */
static MwuiNode medal_cell(int index, const ResultsSeat *seat, MwuiCells cells) {
    static MwuiNode pictures[RESULTS_TABLE_MOST][RESULTS_MAX_MEDALS];
    const int count = seat->medals + seat->awards;
    if (count == 0) {
        return (MwuiNode){.kind = MWUI_SPACER, .cells = cells};
    }
    for (int i = 0; i < seat->medals; i++) {
        pictures[index][i] = picture_cell(s_medal_keys[index][i], seat->medal[i], RESULTS_ALPHA_MEDAL, (MwuiCells){0});
    }
    for (int i = seat->medals; i < count; i++) {
        pictures[index][i] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = seat->award[i - seat->medals], .fit = MWUI_FIT_CONTAIN,
                                        .alpha = RESULTS_ALPHA_MEDAL, .weight = 1.0f};
    }
    return (MwuiNode){.kind = MWUI_VBOX, .children = pictures[index], .child_count = count, .cells = cells};
}

/**
 * Tells whether the table can show a seat, and names what is wrong when it cannot.
 * @param index The seat.
 * @return true for a seat with a known portrait and team and known medals.
 */
static bool seat_valid(int index) {
    const ResultsSeat *seat = &s_view.seat[index];
    if (!memchr(seat->name, '\0', sizeof seat->name) || !memchr(seat->title, '\0', sizeof seat->title)) {
        (void)fprintf(stderr, "results: seat %d has a name or title that does not end\n", index);
        return false;
    }
    const bool portrait_known = seat->portrait >= PACK_PORTRAIT_FIRST
                                    ? Pack_CastByNumber(seat->portrait - PACK_PORTRAIT_FIRST) != nullptr
                                    : seat->portrait >= RESULTS_PORTRAIT_FIRST && seat->portrait <= RESULTS_PORTRAIT_LAST;
    if (!portrait_known) {
        (void)fprintf(stderr, "results: seat %d portrait %d\n", index, seat->portrait);
        return false;
    }
    if (seat->team != RESULTS_TEAM_NONE && Results_BadgeRecord(seat->team) < 0) {
        (void)fprintf(stderr, "results: seat %d team %d\n", index, seat->team);
        return false;
    }
    if (seat->medals < 0 || seat->awards < 0 || seat->medals + seat->awards > RESULTS_MAX_MEDALS) {
        (void)fprintf(stderr, "results: seat %d has %d medals and %d awards\n", index, seat->medals, seat->awards);
        return false;
    }
    for (int i = 0; i < seat->medals; i++) {
        if (seat->medal[i] < RESULTS_MEDAL_FIRST || seat->medal[i] > RESULTS_MEDAL_LAST) {
            (void)fprintf(stderr, "results: seat %d medal %d\n", index, seat->medal[i]);
            return false;
        }
    }
    return true;
}

/**
 * Finds the text key of a button.
 * @param id A RESULTS_ROW_ id.
 * @return The key, or nullptr for an id that is no button.
 */
static const char *row_key(int id) {
    switch (id) {
    case RESULTS_ROW_CONTINUE:
        return "results.continue";
    case RESULTS_ROW_QUIT:
        return "results.quit";
    case RESULTS_ROW_REMATCH:
        return "results.rematch";
    case RESULTS_ROW_NEXT:
        return "results.match";
    case RESULTS_ROW_ARENAS:
        return "results.arenas";
    default:
        return nullptr;
    }
}

/**
 * Tells whether the page can show the whole snapshot, and names what is wrong when it cannot.
 * @return true for a known seat count, goal and buttons, seats the table knows and strings that end.
 */
static bool view_valid(void) {
    if (s_view.seats < 1 || s_view.seats > RESULTS_MAX_SEATS) {
        (void)fprintf(stderr, "results: %d seats\n", s_view.seats);
        return false;
    }
    if ((unsigned)s_view.goal >= RESULTS_GOAL_COUNT) {
        (void)fprintf(stderr, "results: goal %d\n", (int)s_view.goal);
        return false;
    }
    if ((unsigned)s_view.notice >= RESULTS_NOTICE_COUNT) {
        (void)fprintf(stderr, "results: notice %d\n", (int)s_view.notice);
        return false;
    }
    if (s_view.rows < 1 || s_view.rows > RESULTS_MAX_ROWS) {
        (void)fprintf(stderr, "results: %d buttons\n", s_view.rows);
        return false;
    }
    for (int i = 0; i < s_view.rows; i++) {
        if (row_key(s_view.row[i]) == nullptr) {
            (void)fprintf(stderr, "results: button %d\n", s_view.row[i]);
            return false;
        }
    }
    const bool headed = memchr(s_view.level, '\0', sizeof s_view.level) && memchr(s_view.save, '\0', sizeof s_view.save);
    const bool ended = headed && memchr(s_view.unlocked, '\0', sizeof s_view.unlocked);
    if (!ended || !memchr(s_view.reward, '\0', sizeof s_view.reward)) {
        (void)fprintf(stderr, "results: a line of the page does not end\n");
        return false;
    }
    for (int i = 0; i < s_view.seats; i++) {
        if (!seat_valid(i)) {
            return false;
        }
    }
    return true;
}

/**
 * Builds the heading row of the table, each heading over the middle of its column and all in one size. The portrait, the name and
 * the medals have no heading.
 * @return The row.
 */
static MwuiNode heading_row(void) {
    static MwuiNode cells[CELL_MEDALS - CELL_FRAGS];
    const char *const *goal = k_goal_headings[s_view.goal];
    const char *const keys[CELL_MEDALS - CELL_FRAGS] = {"results.frags", "results.deaths", goal[0],
                                                        s_view.trial_flags ? "results.flags" : goal[1]};
    for (int i = 0; i < CELL_MEDALS - CELL_FRAGS; i++) {
        cells[i] = small_label(keys[i], UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 0,
                               (MwuiCells){k_columns[CELL_FRAGS + i].x, HEADING_Y, k_columns[CELL_FRAGS + i].w, SMALL_H});
        cells[i].even = 1;
    }
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(cells)};
}

/**
 * Builds a row of the table. The name and every value share one line height, so they all draw at one size whatever the
 * height of the row. A table of more players than TABLE_ROWS packs its rows closer.
 * @param index The row.
 * @param place The place of the seat in the snapshot.
 * @param rows How many rows the table has.
 * @param table_h The height of the table.
 * @return The row.
 */
static MwuiNode seat_row(int index, int place, int rows, float table_h) {
    static MwuiNode cells[RESULTS_TABLE_MOST][CELL_COUNT];
    const ResultsSeat *seat = &s_view.seat[place];
    MwuiNode *cell = cells[index];
    char(*words)[RESULTS_WORDS_CAPACITY] = s_words[index];
    const float pitch = table_h / (float)(rows > TABLE_ROWS ? rows : TABLE_ROWS);
    const float top = TABLE_Y + (float)index * pitch, height = 0.97f * pitch;
    const float line_h = fminf(VALUE_H, 0.6f * pitch), title_h = fminf(SMALL_H, 0.36f * pitch);
    const float title_y = top + height - title_h, line_y = title_y - line_h;
    MwuiCells line[CELL_COUNT], whole[CELL_COUNT];
    for (int i = 0; i < CELL_COUNT; i++) {
        line[i] = (MwuiCells){k_columns[i].x, line_y, k_columns[i].w, line_h};
        whole[i] = (MwuiCells){k_columns[i].x, top, k_columns[i].w, height};
    }

    cell[CELL_PORTRAIT] = picture_cell(s_portrait_keys[index], seat->portrait, RESULTS_ALPHA_PORTRAIT, whole[CELL_PORTRAIT]);
    cell[CELL_NAME] = value_label(literal(words[WORDS_NAME], seat->name), MWUI_ALIGN_LEFT, line[CELL_NAME]);
    cell[CELL_TITLE] = small_label(literal(words[WORDS_TITLE], seat->title), UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_LEFT,
                                   RESULTS_ALPHA_TITLE,
                                   (MwuiCells){k_columns[CELL_TITLE].x, title_y, k_columns[CELL_TITLE].w, title_h});
    cell[CELL_FRAGS] = value_label(literal_number(words[WORDS_FRAGS], seat->frags, ""), MWUI_ALIGN_CENTRE, line[CELL_FRAGS]);
    cell[CELL_DEATHS] = value_label(literal_number(words[WORDS_DEATHS], seat->deaths, ""), MWUI_ALIGN_CENTRE,
                                    line[CELL_DEATHS]);
    cell[CELL_FIRST] = s_view.goal == RESULTS_GOAL_FLAGS
                           ? team_cell(index, seat->team, whole[CELL_FIRST])
                           : value_label(literal_number(words[WORDS_FIRST], seat->hit_percent, "%"), MWUI_ALIGN_CENTRE,
                                         line[CELL_FIRST]);
    cell[CELL_SECOND] = s_view.goal == RESULTS_GOAL_TEAM_FRAGS
                            ? team_cell(index, seat->team, whole[CELL_SECOND])
                            : value_label(literal_number(words[WORDS_SECOND], seat->objective, ""), MWUI_ALIGN_CENTRE,
                                          line[CELL_SECOND]);
    cell[CELL_MEDALS] = medal_cell(index, seat, whole[CELL_MEDALS]);
    return (MwuiNode){.kind = MWUI_PAGE, .children = cell, .child_count = CELL_COUNT};
}

/**
 * Builds the gold lines right of FRAGS, DEATHS and the two columns of the goal, each in the gap between two columns. The last one
 * parts the medals from the values. A line is clear at both ends and brightest in the middle.
 * @param height How far down the table they go.
 * @return The lines, two halves each.
 */
static MwuiNode line_columns(float height) {
    static MwuiNode halves[2 * (NUMBER_COLUMNS - 1)];
    const float half = 0.5f * height;
    for (int i = 0; i < NUMBER_COLUMNS - 1; i++) {
        const float x = INSET_X + FIGHTER_W + (float)(i + 1) * NUMBER_W - 0.5f;
        halves[2 * i] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = 140, .fade_down = -1, .cells = {x, TABLE_Y, 1.0f, half}};
        halves[2 * i + 1] =
            (MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = 140, .fade_down = 1, .cells = {x, TABLE_Y + half, 1.0f, half}};
    }
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(halves)};
}

/**
 * Builds the row of buttons in the middle of the foot of the panel, in white letters. All of them have one width.
 * @return The row.
 */
static MwuiNode action_row(void) {
    static MwuiNode actions[RESULTS_MAX_ROWS];
    for (int i = 0; i < s_view.rows; i++) {
        actions[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = s_view.row[i], .text_key = row_key(s_view.row[i]), .bare = 1, .thin = 1,
                                .bar = MWUI_BAR_CURSOR, .bank = UI_FONT_STYLE_THIN_WHITE, .letters = STEEL_ACTION_LETTERS, .weight = 1.0f};
    }
    const float width = (float)s_view.rows * ACTION_W;
    return (MwuiNode){.kind = MWUI_HBOX, .children = actions, .child_count = s_view.rows,
                      .cells = {0.5f * ((float)MWUI_PAGE_COLUMNS - width), ACTION_Y, width, ACTION_H}};
}

/**
 * Ends a page: the lines down its table, the save line, the level name and the buttons.
 * @param children The children of the page so far.
 * @param count How many there are.
 * @param line_h How far down the gold lines of the table go.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: a page starts on its first button.
 * @return The root of the page.
 */
static const MwuiNode *page_finish(MwuiNode *children, int count, float line_h, int *focus_id) {
    static MwuiNode root;
    children[count++] = line_columns(line_h);
    if (s_view.save[0] != '\0') {
        children[count++] = small_label("results.save", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                                        (MwuiCells){INSET_X, STATUS_Y, INSET_W, STATUS_H});
    }
    children[count++] = small_label("results.level", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_RIGHT, 0,
                                    (MwuiCells){INSET_X, LEVEL_Y, INSET_W, SMALL_H});
    children[count++] = action_row();
    root = (MwuiNode){.kind = MWUI_PAGE, .children = children, .child_count = count};
    if (*focus_id == 0) {
        *focus_id = s_view.row[0];
    }
    return &root;
}

/**
 * Picks the places the table shows: all of them while it has the rows, else the best, and in the last rows the people of this
 * machine who rank below.
 * @param places Receives the places, the best first.
 * @return How many rows there are.
 */
static int places_shown(int places[RESULTS_TABLE_MOST]) {
    const int rows = s_view.seats < RESULTS_TABLE_MOST ? s_view.seats : RESULTS_TABLE_MOST;
    int best = rows, last = rows;
    for (int place = s_view.seats - 1; place >= best; place--) {
        if (s_view.person[place]) {
            places[--last] = place;
            best--;
        }
    }
    for (int i = 0; i < last; i++) {
        places[i] = i;
    }
    return rows;
}

/**
 * Starts a page from the snapshot: the glass, the headings and the rows of its players.
 * @param children Receives the children.
 * @param table_h The height of the table.
 * @return How many there are, or 0 for a snapshot the page cannot show, which is then forgotten.
 */
static int page_start(MwuiNode *children, float table_h) {
    int count = 0;
    if (!view_valid()) {
        /* No draw of an open page may read a refused snapshot. */
        s_view = (ResultsView){0};
        return 0;
    }
    children[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    children[count++] = heading_row();
    int places[RESULTS_TABLE_MOST];
    const int rows = places_shown(places);
    for (int i = 0; i < rows; i++) {
        children[count++] = seat_row(i, places[i], rows, table_h);
    }
    return count;
}

/**
 * Builds the line that says how a trial ended.
 * @param y Its first row of cells.
 * @return The line.
 */
static MwuiNode notice_line(float y) {
    return small_label("results.notice", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                       (MwuiCells){INSET_X, y, INSET_W, STATUS_H});
}

/**
 * Builds the results page tree from the game snapshot.
 * @param state Unused screen state.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root of the tree, or nullptr for a snapshot the page cannot show.
 */
static const MwuiNode *results_build(void *state, int *focus_id) {
    static MwuiNode children[RESULTS_MAX_CHILDREN];

    (void)state;
    if (!focus_id) {
        return nullptr;
    }
    G_ResultsSnapshot(&s_view);
    const bool noted = s_view.notice != RESULTS_NOTICE_NONE;
    const float table_h = noted ? NOTED_TABLE_H : TABLE_H;
    int count = page_start(children, table_h);
    if (count == 0) {
        return nullptr;
    }
    if (noted) {
        children[count++] = notice_line(REWARD_Y);
    }
    return page_finish(children, count, table_h, focus_id);
}

/**
 * Builds the trial results page tree from the game snapshot.
 * @param state Unused screen state.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root of the tree, or nullptr for a snapshot the page cannot show.
 */
static const MwuiNode *trial_build(void *state, int *focus_id) {
    static MwuiNode children[RESULTS_MAX_CHILDREN];

    (void)state;
    if (!focus_id) {
        return nullptr;
    }
    G_ResultsTrialSnapshot(&s_view);
    int count = page_start(children, TABLE_H);
    if (count == 0) {
        return nullptr;
    }
    if (s_view.notice != RESULTS_NOTICE_NONE) {
        children[count++] = notice_line(NOTICE_Y);
    }
    if (s_view.repeated || s_view.reward[0] != '\0') {
        children[count++] = small_label("results.reward", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                                        (MwuiCells){INSET_X, REWARD_Y, INSET_W, STATUS_H});
    }
    return page_finish(children, count, TRIAL_LINE_H, focus_id);
}

/**
 * Words the line that says how a trial ended.
 * @return The line, or nullptr for no line.
 */
static const char *notice_text(void) {
    switch (s_view.notice) {
    case RESULTS_NOTICE_FAILED:
        return RomText(ROM_TEXT_MISSION_FAILED);
    case RESULTS_NOTICE_FRAG_FEST_DONE:
        return RomText(ROM_TEXT_COMPLETED_FRAG_FEST);
    case RESULTS_NOTICE_TIME_TRIAL_DONE:
        return RomText(ROM_TEXT_COMPLETED_TIME_TRIAL);
    case RESULTS_NOTICE_UNLOCKED:
        Com_Text(s_unlock_text, sizeof s_unlock_text, "%s %s", RomText(ROM_TEXT_YOU_HAVE_UNLOCKED), s_view.unlocked);
        return s_unlock_text;
    case RESULTS_NOTICE_NONE:
    case RESULTS_NOTICE_COUNT:
        break;
    }
    return nullptr;
}

int UI_ResultsModelPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera's picture is 4:3 and as tall as the page. The cartridge draws the reward straight after the match, through
     * the lens of the match, which shows a model this many times smaller than the lens of the menus. So the picture of the
     * menu lens is drawn that much smaller, about the same middle. */
    static constexpr float MATCH_LENS = 1.889f;
    static constexpr float PICTURE_W = (float)MWUI_PAGE_ROWS * 4.0f / 3.0f / MATCH_LENS;
    static constexpr float PICTURE_H = (float)MWUI_PAGE_ROWS / MATCH_LENS;
    static const MwuiCells picture = {((float)MWUI_PAGE_COLUMNS - PICTURE_W) / 2.0f, ((float)MWUI_PAGE_ROWS - PICTURE_H) / 2.0f,
                                      PICTURE_W, PICTURE_H};
    static const MwuiWiden whole = {.most = 0.0f}; /* the camera keeps its shape in a window of any */
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &whole, picture, MWUI_HOLD_CENTRE);
    return MOTECH_OK;
}

/**
 * Answers the words of a text key of either results screen.
 * @param state Unused screen state.
 * @param key String table key of the node text.
 * @return The words, or NULL for a key this slice does not own.
 */
static const char *results_text(void *state, const char *key) {
    static const struct {
        const char *key;
        int word;
    } words[] = {
        {"results.continue", ROM_TEXT_CONTINUE},  {"results.frags", ROM_TEXT_FRAGS},
        {"results.deaths", ROM_TEXT_DEATHS},      {"results.hit", ROM_TEXT_HIT_PERCENT},
        {"results.tags", ROM_TEXT_TAGS},          {"results.flags", ROM_TEXT_FLAGS},
        {"results.team", ROM_TEXT_TEAM},          {"results.quit", ROM_TEXT_QUIT},
    };
    /* Port words: the cartridge has no button that plays a match again, goes on to another one or opens the arenas. */
    static const struct {
        const char *key, *words;
    } own[] = {{"results.rematch", "REMATCH"}, {"results.match", "NEXT MATCH"}, {"results.arenas", "ARENAS"}};
    (void)state;
    if (!key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strcmp(key, words[i].key) == 0) {
            return RomText(words[i].word);
        }
    }
    for (size_t i = 0; i < sizeof own / sizeof own[0]; i++) {
        if (strcmp(key, own[i].key) == 0) {
            return own[i].words;
        }
    }
    if (strcmp(key, "results.level") == 0) {
        size_t i = 0;
        for (; s_view.level[i] != '\0' && i + 1 < sizeof s_level_text; i++) {
            s_level_text[i] = (char)toupper((unsigned char)s_view.level[i]);
        }
        s_level_text[i] = '\0';
        return s_level_text;
    }
    if (strcmp(key, "results.notice") == 0) {
        return notice_text();
    }
    if (strcmp(key, "results.reward") == 0) {
        return s_view.repeated ? RomText(ROM_TEXT_ITEM_PREVIOUSLY_ACQUIRED) : s_view.reward;
    }
    /* A port word: the cartridge says how a save went on its Controller Pak page only. */
    if (strcmp(key, "results.save") == 0) {
        return s_view.save;
    }
    return nullptr;
}

/** Registers the match results and trial results screens. */
void UI_ScreensResults(void) {
    const UI_ScreenDef results = {.owner = RESULTS_OWNER_RESULTS,
                                  .backdrop = UI_BACKDROP_BLACK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results",
                                  .type = &UI_SCREEN_RESULTS,
                                  .build = results_build,
                                  .text = results_text};
    const UI_ScreenDef preview = {.owner = RESULTS_OWNER_PREVIEW,
                                  .backdrop = UI_BACKDROP_ROCK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results_preview",
                                  .type = &UI_SCREEN_RESULTS,
                                  .build = trial_build,
                                  .text = results_text};
    int status = UI_ScreenRegister(&results);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_RESULTS, status);
        abort();
    }
    status = UI_ScreenRegister(&preview);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_PREVIEW, status);
        abort();
    }
}
