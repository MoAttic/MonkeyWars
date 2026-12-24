/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI_Scene trees for screens 17 (match results) and 18 (results model preview).
 *
 * Screen 17 is the cartridge results page: the level name, the score table and SAVE, CONTINUE and QUIT on one row under it. The
 * table holds one row per player,
 * bots included, best first: the character portrait, the name over the rank or difficulty, FRAGS, DEATHS and two columns the
 * goal of the match picks, HIT% and TAGS in a Quickmatch. After a match that gave a medal one more column shows the new
 * medals of each player, up to two. SAVE is greyed while no player came from a Controller Pak, and a Quickmatch has none.
 * Opening the page plays the image 103 sweep first:
 * one node a tick, twelve black pictures and a solid black fill.
 * The model preview transform {0.3, 0.009, 3.0, -5.0, -100, -30} and the fill {150, 255} belong to the game side render.
 * No pixel size, inset or design size is written here: the scene supplies the design size and the solved boxes place
 * everything.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

/** The cells of a table row, left to right. A table without a new medal ends before CELL_MEDALS. */
enum { CELL_PORTRAIT, CELL_PLAYER, CELL_FRAGS, CELL_DEATHS, CELL_FIRST, CELL_SECOND, CELL_MEDALS, CELL_COUNT };

/** The words of a table row, each in its own buffer. */
enum { WORDS_NAME, WORDS_TITLE, WORDS_FRAGS, WORDS_DEATHS, WORDS_FIRST, WORDS_SECOND, WORDS_COUNT };

/** Design units a column asks for. The heading row asks for the same, so both shrink alike and stay in line. */
enum { RESULTS_COLUMN_W = 80, RESULTS_PLAYER_W = 160 };

/** Rows of the page: the level name, the headings, the players, the save line and the row of SAVE, CONTINUE and QUIT. */
enum { RESULTS_MAX_CHILDREN = 1 + 1 + RESULTS_MAX_SEATS + 1 + 1, RESULTS_ACTIONS = 3 };

/** Room of one cell's words, with the literal mark before them, and of the name of an archive picture. */
enum { RESULTS_WORDS_CAPACITY = RESULTS_TITLE_CAPACITY + 1, RESULTS_KEY_CAPACITY = 12 };

static ResultsView s_view;
static int s_sweep_active;
static int s_sweep_frame;
static char s_level_text[RESULTS_LEVEL_CAPACITY];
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
    s_sweep_frame = 0;
}

void ResultsSweep_Reset(void) {
    s_sweep_active = 0;
    s_sweep_frame = 0;
}

int ResultsSweep_Step(void) {
    if (!s_sweep_active) {
        return 0;
    }
    if (++s_sweep_frame >= RESULTS_SWEEP_FRAMES) {
        ResultsSweep_Reset();
        return 0;
    }
    return 1;
}

int ResultsSweep_Active(void) {
    return s_sweep_active;
}

int ResultsSweep_Frame(void) {
    return s_sweep_frame;
}

/* Screen 18: the results model preview. A viewport over the save line, a continue row and a back row. */
static const MwuiNode s_preview_rows[] = {
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_CONTINUE, .text_key = "results.continue"},
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_BACK, .text_key = "results.back"},
};

static const MwuiNode s_preview_children[] = {
    {.kind = MWUI_VIEWPORT, .id = RESULTS_PREVIEW_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(s_preview_rows)},
};

static const MwuiNode s_preview_saved_children[] = {
    {.kind = MWUI_VIEWPORT, .id = RESULTS_PREVIEW_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_LABEL, .text_key = "results.save", .alpha = RESULTS_ALPHA_STATUS},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(s_preview_rows)},
};

static const MwuiNode s_preview_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_preview_children)};
static const MwuiNode s_preview_saved_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_preview_saved_children)};

/**
 * Builds the sweep tree: the current frame of the image 103 sweep over the whole target with one uniform scale, in black
 * through its own alpha, or the solid black last frame.
 * @return The constant cover root.
 */
static const MwuiNode *results_sweep_tree(void) {
#define SWEEP_FRAME(name) \
    {.kind = MWUI_IMAGE, .text_key = (name), .weight = 1.0f, .fit = MWUI_FIT_COVER, .silhouette = 1}
    static const MwuiNode sweep[RESULTS_SWEEP_FRAMES] = {
        SWEEP_FRAME("whoosh_00"), SWEEP_FRAME("whoosh_01"), SWEEP_FRAME("whoosh_02"), SWEEP_FRAME("whoosh_03"),
        SWEEP_FRAME("whoosh_04"), SWEEP_FRAME("whoosh_05"), SWEEP_FRAME("whoosh_06"), SWEEP_FRAME("whoosh_07"),
        SWEEP_FRAME("whoosh_08"), SWEEP_FRAME("whoosh_09"), SWEEP_FRAME("whoosh_10"), SWEEP_FRAME("whoosh_11"),
        {.kind = MWUI_FILL, .weight = 1.0f},
    };
#undef SWEEP_FRAME
    static MwuiNode cover;
    cover = (MwuiNode){.kind = MWUI_VBOX, .children = &sweep[s_sweep_frame], .child_count = 1};
    return &cover;
}

/**
 * Builds a table cell of literal words.
 * @param out Room for the words and their mark.
 * @param words The words.
 * @param alpha Draw alpha of 255.
 * @return The cell.
 */
static MwuiNode words_cell(char out[RESULTS_WORDS_CAPACITY], const char *words, int alpha) {
    (void)snprintf(out, RESULTS_WORDS_CAPACITY, "%c%s", MWUI_LITERAL_PREFIX, words);
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = out, .alpha = alpha, .min_w = RESULTS_COLUMN_W, .weight = 1.0f};
}

/**
 * Builds a table cell of a number.
 * @param out Room for the number and its mark.
 * @param value The number.
 * @param unit The words after the number, empty for none.
 * @return The cell.
 */
static MwuiNode number_cell(char out[RESULTS_WORDS_CAPACITY], int value, const char *unit) {
    char number[RESULTS_TITLE_CAPACITY];
    (void)snprintf(number, sizeof number, "%d%s", value, unit);
    return words_cell(out, number, RESULTS_ALPHA_VALUE);
}

/**
 * Builds a table cell of one menu archive picture. The importer names a picture by its record in four digits.
 * @param out Room for the picture's name.
 * @param record The archive record.
 * @param alpha Draw alpha of 255.
 * @return The cell.
 */
static MwuiNode picture_cell(char out[RESULTS_KEY_CAPACITY], int record, int alpha) {
    (void)snprintf(out, RESULTS_KEY_CAPACITY, "%04d", record);
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = out, .fit = MWUI_FIT_CONTAIN, .alpha = alpha,
                      .min_w = RESULTS_COLUMN_W, .weight = 1.0f};
}

/**
 * Builds the team cell of a seat: its badge, or an empty cell for a seat of no team.
 * @param index The seat.
 * @return The cell.
 */
static MwuiNode team_cell(int index) {
    const int team = s_view.seat[index].team;
    if (team == RESULTS_TEAM_NONE) {
        return (MwuiNode){.kind = MWUI_SPACER, .min_w = RESULTS_COLUMN_W, .weight = 1.0f};
    }
    return picture_cell(s_badge_keys[index], Results_BadgeRecord(team), RESULTS_ALPHA_BADGE);
}

/**
 * Counts the cells of a row: the medal column stands only after a match that gave a player a medal.
 * @return CELL_COUNT, or CELL_MEDALS for a table without a new medal.
 */
static int table_columns(void) {
    for (int i = 0; i < s_view.seats; i++) {
        if (s_view.seat[i].medals > 0) {
            return CELL_COUNT;
        }
    }
    return CELL_MEDALS;
}

/**
 * Builds the medal cell of a seat: its new medals one over the other, or an empty cell for a seat without one.
 * @param index The seat.
 * @return The cell.
 */
static MwuiNode medal_cell(int index) {
    static MwuiNode pictures[RESULTS_MAX_SEATS][RESULTS_MAX_MEDALS];
    const ResultsSeat *seat = &s_view.seat[index];
    if (seat->medals == 0) {
        return (MwuiNode){.kind = MWUI_SPACER, .min_w = RESULTS_COLUMN_W, .weight = 1.0f};
    }
    for (int i = 0; i < seat->medals; i++) {
        pictures[index][i] = picture_cell(s_medal_keys[index][i], seat->medal[i], RESULTS_ALPHA_MEDAL);
    }
    return (MwuiNode){.kind = MWUI_VBOX, .min_w = RESULTS_COLUMN_W, .weight = 1.0f, .children = pictures[index],
                      .child_count = seat->medals};
}

/**
 * Tells whether the table can show a seat, and names what is wrong when it cannot.
 * @param index The seat.
 * @return true for a seat with a known portrait and team and known medals.
 */
static bool seat_valid(int index) {
    const ResultsSeat *seat = &s_view.seat[index];
    if (seat->portrait < RESULTS_PORTRAIT_FIRST || seat->portrait > RESULTS_PORTRAIT_LAST) {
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
 * Builds the heading row of the table.
 * @param columns The cells of a row.
 * @return The row.
 */
static MwuiNode heading_row(int columns) {
    static MwuiNode cells[CELL_COUNT];
    const char *const *goal = k_goal_headings[s_view.goal];
    const char *const keys[CELL_COUNT] = {[CELL_FRAGS] = "results.frags", [CELL_DEATHS] = "results.deaths",
                                          [CELL_FIRST] = goal[0], [CELL_SECOND] = goal[1]};
    for (int i = 0; i < columns; i++) {
        cells[i] = (MwuiNode){.kind = keys[i] ? MWUI_LABEL : MWUI_SPACER, .text_key = keys[i],
                              .min_w = i == CELL_PLAYER ? RESULTS_PLAYER_W : RESULTS_COLUMN_W, .weight = 1.0f};
    }
    return (MwuiNode){.kind = MWUI_HBOX, .children = cells, .child_count = columns};
}

/**
 * Builds the table row of a seat.
 * @param index The seat.
 * @param columns The cells of a row.
 * @return The row.
 */
static MwuiNode seat_row(int index, int columns) {
    static MwuiNode cells[RESULTS_MAX_SEATS][CELL_COUNT];
    static MwuiNode player[RESULTS_MAX_SEATS][2];
    const ResultsSeat *seat = &s_view.seat[index];
    MwuiNode *cell = cells[index];
    char(*words)[RESULTS_WORDS_CAPACITY] = s_words[index];

    player[index][0] = words_cell(words[WORDS_NAME], seat->name, RESULTS_ALPHA_VALUE);
    player[index][1] = words_cell(words[WORDS_TITLE], seat->title, RESULTS_ALPHA_TITLE);
    cell[CELL_PORTRAIT] = picture_cell(s_portrait_keys[index], seat->portrait, RESULTS_ALPHA_PORTRAIT);
    cell[CELL_PLAYER] = (MwuiNode){.kind = MWUI_VBOX, .min_w = RESULTS_PLAYER_W, .weight = 1.0f, MWUI_CHILDREN(player[index])};
    cell[CELL_FRAGS] = number_cell(words[WORDS_FRAGS], seat->frags, "");
    cell[CELL_DEATHS] = number_cell(words[WORDS_DEATHS], seat->deaths, "");
    cell[CELL_FIRST] = s_view.goal == RESULTS_GOAL_FLAGS
                           ? team_cell(index)
                           : number_cell(words[WORDS_FIRST], seat->hit_percent, "%");
    cell[CELL_SECOND] = s_view.goal == RESULTS_GOAL_TEAM_FRAGS
                            ? team_cell(index)
                            : number_cell(words[WORDS_SECOND], seat->objective, "");
    cell[CELL_MEDALS] = medal_cell(index);
    return (MwuiNode){.kind = MWUI_HBOX, .children = cell, .child_count = columns};
}

/**
 * Builds the row of actions under the table: SAVE, CONTINUE and QUIT from left to right, as the cartridge places them.
 * @return The row.
 */
static MwuiNode action_row(void) {
    static MwuiNode actions[RESULTS_ACTIONS];
    int count = 0;
    if (!s_view.quick) {
        actions[count++] = (MwuiNode){.id = RESULTS_ROW_SAVE, .text_key = "results.save.players", .disabled = !s_view.can_save};
    }
    actions[count++] = (MwuiNode){.id = RESULTS_ROW_CONTINUE, .text_key = "results.continue"};
    actions[count++] = (MwuiNode){.id = RESULTS_ROW_QUIT, .text_key = "results.quit"};
    for (int i = 0; i < count; i++) {
        actions[i].kind = MWUI_BUTTON;
        actions[i].min_w = RESULTS_COLUMN_W;
        actions[i].weight = 1.0f;
    }
    return (MwuiNode){.kind = MWUI_HBOX, .children = actions, .child_count = count};
}

/**
 * Builds the results page tree from the game snapshot, or the sweep while it runs.
 * @param state Unused screen state.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: a page starts on SAVE when a player can
 *        be saved, else on CONTINUE. It is 0 during the sweep.
 * @return The root of the tree, or nullptr for a snapshot the page cannot show.
 */
static const MwuiNode *results_build(void *state, int *focus_id) {
    static MwuiNode children[RESULTS_MAX_CHILDREN];
    static MwuiNode root;
    int count = 0;

    (void)state;
    if (!focus_id) {
        return nullptr;
    }
    if (s_sweep_active) {
        *focus_id = 0;
        return results_sweep_tree();
    }
    G_ResultsSnapshot(&s_view);
    if (s_view.seats < 1 || s_view.seats > RESULTS_MAX_SEATS) {
        (void)fprintf(stderr, "results: %d seats\n", s_view.seats);
        return nullptr;
    }
    if ((unsigned)s_view.goal >= RESULTS_GOAL_COUNT) {
        (void)fprintf(stderr, "results: goal %d\n", (int)s_view.goal);
        return nullptr;
    }
    children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "results.level"};
    const int columns = table_columns();
    children[count++] = heading_row(columns);
    for (int i = 0; i < s_view.seats; i++) {
        if (!seat_valid(i)) {
            return nullptr;
        }
        children[count++] = seat_row(i, columns);
    }
    if (s_view.save[0] != '\0') {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "results.save", .alpha = RESULTS_ALPHA_STATUS};
    }
    children[count++] = action_row();
    root = (MwuiNode){.kind = MWUI_PANEL, .children = children, .child_count = count};
    if (*focus_id == 0) {
        *focus_id = s_view.can_save && !s_view.quick ? RESULTS_ROW_SAVE : RESULTS_ROW_CONTINUE;
    }
    return &root;
}

/**
 * Builds the results model preview tree.
 * @param state Unused screen state.
 * @param focus_id Receives the row the focus starts on.
 * @return The constant root of the tree, with the save line when a player of a card took part.
 */
static const MwuiNode *preview_build(void *state, int *focus_id) {
    (void)state;
    if (focus_id) {
        *focus_id = RESULTS_PREVIEW_ROW_CONTINUE;
    }
    G_ResultsSnapshot(&s_view);
    return s_view.save[0] != '\0' ? &s_preview_saved_root : &s_preview_root;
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
        {"results.back", ROM_TEXT_GO_BACK},       {"results.frags", ROM_TEXT_FRAGS},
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
    /* A port word: the cartridge says how a save went on its Controller Pak page only. */
    if (strcmp(key, "results.save") == 0) {
        return s_view.save;
    }
    return nullptr;
}

/** Registers the match results and results model preview screens. */
void UI_ScreensResults(void) {
    const UI_ScreenDef results = {.owner = RESULTS_OWNER_RESULTS,
                                  .backdrop = UI_BACKDROP_ROCK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results",
                                  .build = results_build,
                                  .text = results_text};
    const UI_ScreenDef preview = {.owner = RESULTS_OWNER_PREVIEW,
                                  .backdrop = UI_BACKDROP_ROCK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results_preview",
                                  .build = preview_build,
                                  .text = results_text};
    int status = UI_ScreenRegister(&results);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_RESULTS, status);
    }
    status = UI_ScreenRegister(&preview);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_PREVIEW, status);
    }
}
