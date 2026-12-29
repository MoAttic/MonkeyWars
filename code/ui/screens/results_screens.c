/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI_Scene trees for screens 17 (match results) and 18 (trial results) and the sweep before them.
 *
 * Screen 17 is the cartridge results page on the menu grid of the archive: a plain rectangle of glass over the rock with the
 * score table, gold lines between its columns, SAVE, CONTINUE and QUIT in one row in its foot and the level name in white
 * under its right corner. The rows over and under the glass are black. The page keeps its cells square and is as wide as the
 * window: the glass runs from edge to edge, the level name keeps to its right corner, and the table, its lines and the actions
 * stand in the middle at one size, so a wider window shows more glass and never a wider or narrower table. The
 * table holds one row per player, bots included, best first: the character portrait, the name over the rank or difficulty,
 * FRAGS, DEATHS, two columns the goal of the match picks, HIT% and TAGS in a Quickmatch, and the new medals of the player, up
 * to two. SAVE is greyed while no player came from a Controller Pak, and always after a Quickmatch, which saves nothing.
 * The image 103 sweep covers the finished match before either screen
 * opens: one node a tick, twelve black pictures and a solid black fill.
 *
 * Screen 18 is the cartridge results page of a trial on the same grid, over the rock: the glass, the headings, the one row
 * of the player with the badge of a boss among its medals, the line of a lost, unlocking or final trial across the middle,
 * the words of the reward over the foot, SAVE, CONTINUE and QUIT, and the level name. The game side draws the turning model
 * of the reward in the middle of the glass, over the box UI_ResultsModelPicture gives.
 *
 * Both pages fold in and out as the panes of the other menus do: the glass stops at its size and what stands on it springs.
 * No pixel size is written here: every box is in cells of the menu grid, read from frames of the cartridge.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/menu_motion.h"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "ui/portrait_key.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

/** The cells of a table row. */
enum { CELL_PORTRAIT, CELL_NAME, CELL_TITLE, CELL_FRAGS, CELL_DEATHS, CELL_FIRST, CELL_SECOND, CELL_MEDALS, CELL_COUNT };

/** The words of a table row, each in its own buffer. */
enum { WORDS_NAME, WORDS_TITLE, WORDS_FRAGS, WORDS_DEATHS, WORDS_FIRST, WORDS_SECOND, WORDS_COUNT };

/** Children of a page: the glass, the headings, the players, the lines, the two lines of a trial, the save line, the level
 * name and the actions. */
enum { RESULTS_MAX_CHILDREN = 1 + 1 + RESULTS_MAX_SEATS + 1 + 2 + 1 + 1 + 1, RESULTS_ACTIONS = 3 };

/** Room of one cell's words, with the literal mark before them, and of a picture's key as UI_PortraitKey writes it. */
enum { RESULTS_WORDS_CAPACITY = RESULTS_TITLE_CAPACITY + 1, RESULTS_KEY_CAPACITY = 16 };

/** The rows the table has room for at the spacing of the cartridge. */
enum { TABLE_ROWS = 4 };

/** The page is as wide as the window, whatever its shape. */
static const MwuiWiden k_results_widen = {.most = 0.0f};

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
/** The words and pictures keep clear of both sides of the glass. */
static constexpr float INSET_X = 6.0f;
static constexpr float INSET_W = (float)MWUI_PAGE_COLUMNS - 2.0f * INSET_X;
static constexpr float VALUE_H = 12.0f;
static constexpr float SMALL_H = 10.0f;

/** Where each cell of a row starts and how wide it is. The heading of a value stands in the same column. */
static const struct {
    float x, w;
} k_columns[CELL_COUNT] = {
    [CELL_PORTRAIT] = {INSET_X, 32}, [CELL_NAME] = {41, 61},   [CELL_TITLE] = {41, 61},   [CELL_FRAGS] = {103, 32},
    [CELL_DEATHS] = {139, 36},       [CELL_FIRST] = {178, 30}, [CELL_SECOND] = {213, 28}, [CELL_MEDALS] = {244, 34},
};

/** A gold line down the table, or down the first rows of it. It is clear at both ends and brightest in the middle. */
#define TABLE_LINE(x, h)                                                                                         \
    {.kind = MWUI_FILL, .gold = 1, .alpha = 140, .fade_down = -1, .cells = {(x), TABLE_Y, 1, (h) / 2}},          \
    {.kind = MWUI_FILL, .gold = 1, .alpha = 140, .fade_down = 1, .cells = {(x), TABLE_Y + (h) / 2, 1, (h) / 2}}

/** The glass of the page: the rock, the shade over it that clears downward and the scanlines. It has square ends and no glow
 * of a console at its sides, for no console stands beside it. */
static const MwuiNode k_glass[] = {
    {.kind = MWUI_FILL, .rock = 1, .pane = 1, .hold = MWUI_HOLD_SPAN, .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .pane = 1, .hold = MWUI_HOLD_SPAN,
     .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,
     .pane = 1, .hold = MWUI_HOLD_SPAN, .cells = {0, GLASS_Y, MWUI_PAGE_COLUMNS, GLASS_H}},
};
/** The lines right of FRAGS, DEATHS and the two columns of the goal, each in the gap between two columns. The last one parts
 * the medals from the values. */
static const MwuiNode k_lines[] = {TABLE_LINE(137, TABLE_H), TABLE_LINE(176, TABLE_H), TABLE_LINE(210, TABLE_H),
                                   TABLE_LINE(242, TABLE_H)};
/** The same lines on a trial result, down its one row. */
static constexpr float TRIAL_LINE_H = TABLE_H / (float)TABLE_ROWS;
static const MwuiNode k_trial_lines[] = {TABLE_LINE(137, TRIAL_LINE_H), TABLE_LINE(176, TRIAL_LINE_H),
                                         TABLE_LINE(210, TRIAL_LINE_H), TABLE_LINE(242, TRIAL_LINE_H)};

static ResultsView s_view;
static int s_sweep_active;
static double s_sweep_elapsed;
static char s_level_text[RESULTS_LEVEL_CAPACITY];
static char s_unlock_text[RESULTS_REWARD_CAPACITY];
static char s_words[RESULTS_MAX_SEATS][WORDS_COUNT][RESULTS_WORDS_CAPACITY];
static char s_portrait_keys[RESULTS_MAX_SEATS][RESULTS_KEY_CAPACITY];
static char s_badge_keys[RESULTS_MAX_SEATS][RESULTS_KEY_CAPACITY];
static char s_medal_keys[RESULTS_MAX_SEATS][RESULTS_MAX_MEDALS][RESULTS_KEY_CAPACITY];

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

void ResultsSweep_Start(void) {
    s_sweep_active = 1;
    s_sweep_elapsed = 0.0;
}

void ResultsSweep_Reset(void) {
    s_sweep_active = 0;
    s_sweep_elapsed = 0.0;
}

int ResultsSweep_Step(double seconds) {
    if (!s_sweep_active) {
        return 0;
    }
    s_sweep_elapsed += seconds;
    if (menu_sweep_done(MENU_SWEEP_MATCH, s_sweep_elapsed)) {
        ResultsSweep_Reset();
        return 0;
    }
    return 1;
}

int ResultsSweep_Active(void) {
    return s_sweep_active;
}

double ResultsSweep_Seconds(void) {
    return s_sweep_elapsed;
}

/**
 * Builds the sweep tree: the current frame of the image 103 sweep over the whole target with one uniform scale, in black
 * through its own alpha, or the solid black last frame.
 * @return The constant cover root.
 */
static const MwuiNode *results_sweep_tree(void) {
#define SWEEP_FRAME(name) \
    {.kind = MWUI_IMAGE, .text_key = (name), .weight = 1.0f, .fit = MWUI_FIT_COVER, .silhouette = 1}
    static const MwuiNode sweep[MENU_SWEEP_SOLID + 1] = {
        SWEEP_FRAME("whoosh_00"), SWEEP_FRAME("whoosh_01"), SWEEP_FRAME("whoosh_02"), SWEEP_FRAME("whoosh_03"),
        SWEEP_FRAME("whoosh_04"), SWEEP_FRAME("whoosh_05"), SWEEP_FRAME("whoosh_06"), SWEEP_FRAME("whoosh_07"),
        SWEEP_FRAME("whoosh_08"), SWEEP_FRAME("whoosh_09"), SWEEP_FRAME("whoosh_10"), SWEEP_FRAME("whoosh_11"),
        {.kind = MWUI_FILL, .weight = 1.0f},
    };
#undef SWEEP_FRAME
    static MwuiNode cover;
    cover = (MwuiNode){.kind = MWUI_VBOX, .children = &sweep[menu_sweep_picture(MENU_SWEEP_MATCH, s_sweep_elapsed)], .child_count = 1};
    return &cover;
}

/**
 * @param state Unused screen state.
 * @param focus_id Receives no row: the sweep takes every press and answers none.
 * @return The sweep frame.
 */
static const MwuiNode *wipe_build(void *state, int *focus_id) {
    (void)state;
    if (focus_id) {
        *focus_id = 0;
    }
    return results_sweep_tree();
}

/**
 * Marks words as literal text.
 * @param out Room for the words and their mark.
 * @param words The words.
 * @return The marked words.
 */
static const char *literal(char out[RESULTS_WORDS_CAPACITY], const char *words) {
    (void)snprintf(out, RESULTS_WORDS_CAPACITY, "%c%s", MWUI_LITERAL_PREFIX, words);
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
    (void)snprintf(out, RESULTS_WORDS_CAPACITY, "%c%d%s", MWUI_LITERAL_PREFIX, value, unit);
    return out;
}

/**
 * Builds a line in the large gold font: a name or a value of the table.
 * @param key The marked words.
 * @param align Where the words stand in the box.
 * @param cells The box.
 * @return The label.
 */
static MwuiNode value_label(const char *key, MwuiAlign align, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .alpha = RESULTS_ALPHA_VALUE, .align = align,
                      .cells = cells};
}

/**
 * Builds a line in the small font.
 * @param key Its text key, or marked words.
 * @param bank The colour bank of the font.
 * @param align Where the words stand in the box.
 * @param alpha Draw alpha of 255, 0 for opaque.
 * @param cells The box.
 * @return The label.
 */
static MwuiNode small_label(const char *key, UI_FontStyle bank, MwuiAlign align, int alpha, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .thin = 1, .bank = (int)bank, .alpha = alpha,
                      .align = align, .cells = cells};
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
 * @param index The seat.
 * @param cells The box.
 * @return The cell.
 */
static MwuiNode team_cell(int index, MwuiCells cells) {
    const int team = s_view.seat[index].team;
    if (team == RESULTS_TEAM_NONE) {
        return (MwuiNode){.kind = MWUI_SPACER, .cells = cells};
    }
    return picture_cell(s_badge_keys[index], Results_BadgeRecord(team), RESULTS_ALPHA_BADGE, cells);
}

/**
 * Builds the medal cell of a seat: its new medals one over the other, or an empty cell for a seat without one.
 * @param index The seat.
 * @param cells The box.
 * @return The cell.
 */
static MwuiNode medal_cell(int index, MwuiCells cells) {
    static MwuiNode pictures[RESULTS_MAX_SEATS][RESULTS_MAX_MEDALS];
    const ResultsSeat *seat = &s_view.seat[index];
    if (seat->medals == 0) {
        return (MwuiNode){.kind = MWUI_SPACER, .cells = cells};
    }
    for (int i = 0; i < seat->medals; i++) {
        pictures[index][i] = picture_cell(s_medal_keys[index][i], seat->medal[i], RESULTS_ALPHA_MEDAL, (MwuiCells){0});
    }
    return (MwuiNode){.kind = MWUI_VBOX, .children = pictures[index], .child_count = seat->medals, .cells = cells};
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
    if (seat->medals < 0 || seat->medals > RESULTS_MAX_MEDALS) {
        (void)fprintf(stderr, "results: seat %d has %d medals\n", index, seat->medals);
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
 * Tells whether the page can show the whole snapshot, and names what is wrong when it cannot.
 * @return true for a known seat count and goal, seats the table knows and strings that end.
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
    if (!memchr(s_view.level, '\0', sizeof s_view.level) || !memchr(s_view.save, '\0', sizeof s_view.save) ||
        !memchr(s_view.unlocked, '\0', sizeof s_view.unlocked) || !memchr(s_view.reward, '\0', sizeof s_view.reward)) {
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
 * Builds the heading row of the table. The portrait, the name and the medals have no heading.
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
    }
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(cells)};
}

/**
 * Builds the table row of a seat. The name and every value share one line height, so they all draw at one size whatever the
 * height of the row. A table of more players than TABLE_ROWS packs its rows closer.
 * @param index The seat.
 * @return The row.
 */
static MwuiNode seat_row(int index) {
    static MwuiNode cells[RESULTS_MAX_SEATS][CELL_COUNT];
    const ResultsSeat *seat = &s_view.seat[index];
    MwuiNode *cell = cells[index];
    char(*words)[RESULTS_WORDS_CAPACITY] = s_words[index];
    const float pitch = TABLE_H / (float)(s_view.seats > TABLE_ROWS ? s_view.seats : TABLE_ROWS);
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
                           ? team_cell(index, whole[CELL_FIRST])
                           : value_label(literal_number(words[WORDS_FIRST], seat->hit_percent, "%"), MWUI_ALIGN_RIGHT,
                                         line[CELL_FIRST]);
    cell[CELL_SECOND] = s_view.goal == RESULTS_GOAL_TEAM_FRAGS
                            ? team_cell(index, whole[CELL_SECOND])
                            : value_label(literal_number(words[WORDS_SECOND], seat->objective, ""), MWUI_ALIGN_CENTRE,
                                          line[CELL_SECOND]);
    cell[CELL_MEDALS] = medal_cell(index, whole[CELL_MEDALS]);
    return (MwuiNode){.kind = MWUI_PAGE, .children = cell, .child_count = CELL_COUNT};
}

/**
 * Builds the row of actions in the foot of the panel: SAVE, CONTINUE and QUIT in three equal slots from left to right, as
 * the cartridge places them. SAVE keeps its slot and the light of an idle action when nobody can be saved.
 * @param can_save Whether a player can be saved.
 * @return The row.
 */
static MwuiNode action_row(bool can_save) {
    static MwuiNode actions[RESULTS_ACTIONS];
    actions[0] = (MwuiNode){.id = RESULTS_ROW_SAVE, .text_key = "results.save.players", .disabled = !can_save,
                            .undimmed = 1};
    actions[1] = (MwuiNode){.id = RESULTS_ROW_CONTINUE, .text_key = "results.continue"};
    actions[2] = (MwuiNode){.id = RESULTS_ROW_QUIT, .text_key = "results.quit"};
    for (int i = 0; i < RESULTS_ACTIONS; i++) {
        actions[i].kind = MWUI_BUTTON;
        actions[i].bare = 1;
        actions[i].bank = UI_FONT_STYLE_HIGHLIGHT;
        actions[i].weight = 1.0f;
    }
    return (MwuiNode){.kind = MWUI_HBOX, MWUI_CHILDREN(actions), .cells = {INSET_X, ACTION_Y, INSET_W, ACTION_H}};
}

/**
 * Ends a page: the lines down its table, the save line, the level name and the actions, and lays the page out.
 * @param children The children of the page so far.
 * @param count How many there are.
 * @param lines The gold lines of the table.
 * @param line_count How many nodes they are.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: a page starts on SAVE when a player can
 *        be saved, else on CONTINUE.
 * @return The root of the page.
 */
static const MwuiNode *page_finish(MwuiNode *children, int count, const MwuiNode *lines, int line_count, int *focus_id) {
    static MwuiNode root;
    children[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = lines, .child_count = line_count};
    if (s_view.save[0] != '\0') {
        children[count++] = small_label("results.save", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                                        (MwuiCells){INSET_X, STATUS_Y, INSET_W, STATUS_H});
    }
    MwuiNode level = small_label("results.level", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_RIGHT, 0,
                                 (MwuiCells){INSET_X, LEVEL_Y, INSET_W, SMALL_H});
    level.hold = MWUI_HOLD_RIGHT;
    children[count++] = level;
    const bool can_save = s_view.can_save && !s_view.quick;
    children[count++] = action_row(can_save);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_results_widen, .glass_kind = MENU_GLASS_CALM, .children = children,
                      .child_count = count};
    if (*focus_id == 0) {
        *focus_id = can_save ? RESULTS_ROW_SAVE : RESULTS_ROW_CONTINUE;
    }
    return &root;
}

/**
 * Starts a page from the snapshot: the glass, the headings and the rows of its players.
 * @param children Receives the children.
 * @return How many there are, or 0 for a snapshot the page cannot show, which is then forgotten.
 */
static int page_start(MwuiNode *children) {
    int count = 0;
    if (!view_valid()) {
        /* No draw of an open page may read a refused snapshot. */
        s_view = (ResultsView){0};
        return 0;
    }
    children[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    children[count++] = heading_row();
    for (int i = 0; i < s_view.seats; i++) {
        children[count++] = seat_row(i);
    }
    return count;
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
    const int count = page_start(children);
    return count == 0 ? nullptr
                      : page_finish(children, count, k_lines, (int)(sizeof k_lines / sizeof k_lines[0]), focus_id);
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
    int count = page_start(children);
    if (count == 0) {
        return nullptr;
    }
    if (s_view.notice != RESULTS_NOTICE_NONE) {
        children[count++] = small_label("results.notice", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                                        (MwuiCells){INSET_X, NOTICE_Y, INSET_W, STATUS_H});
    }
    if (s_view.repeated || s_view.reward[0] != '\0') {
        children[count++] = small_label("results.reward", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, RESULTS_ALPHA_STATUS,
                                        (MwuiCells){INSET_X, REWARD_Y, INSET_W, STATUS_H});
    }
    return page_finish(children, count, k_trial_lines, (int)(sizeof k_trial_lines / sizeof k_trial_lines[0]), focus_id);
}

/**
 * Words the middle line of a trial result.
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
        (void)snprintf(s_unlock_text, sizeof s_unlock_text, "%s %s", RomText(ROM_TEXT_YOU_HAVE_UNLOCKED), s_view.unlocked);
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
    static constexpr float PICTURE_W = MWUI_PAGE_ROWS * 4.0f / 3.0f / MATCH_LENS;
    static constexpr float PICTURE_H = MWUI_PAGE_ROWS / MATCH_LENS;
    static const MwuiCells picture = {((float)MWUI_PAGE_COLUMNS - PICTURE_W) / 2.0f, ((float)MWUI_PAGE_ROWS - PICTURE_H) / 2.0f,
                                      PICTURE_W, PICTURE_H};
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_results_widen, picture, MWUI_HOLD_CENTRE);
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
        {"results.save.players", ROM_TEXT_SAVE}, {"results.continue", ROM_TEXT_CONTINUE},
        {"results.frags", ROM_TEXT_FRAGS},
        {"results.deaths", ROM_TEXT_DEATHS},      {"results.hit", ROM_TEXT_HIT_PERCENT},
        {"results.tags", ROM_TEXT_TAGS},          {"results.flags", ROM_TEXT_FLAGS},
        {"results.team", ROM_TEXT_TEAM},          {"results.quit", ROM_TEXT_QUIT},
    };
    (void)state;
    if (!key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strcmp(key, words[i].key) == 0) {
            return RomText(words[i].word);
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

/** Registers the match results, trial results and results sweep screens. */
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
    const UI_ScreenDef wipe = {.owner = RESULTS_OWNER_WIPE,
                               .backdrop = UI_BACKDROP_CLEAR,
                               .layer = UI_LAYER_COVER,
                               .name = "Match results wipe",
                               .type = &UI_SCREEN_WIPE,
                               .build = wipe_build,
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
    status = UI_ScreenRegister(&wipe);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_WIPE, status);
        abort();
    }
}
