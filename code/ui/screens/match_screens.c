/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scenario, arena, match options and multiplayer screens as UI_Scene trees.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match_ids.h"
#include "motech/gamemode.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/mode_words.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_assets.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/** One human and three bots until a Quickmatch or a Create Match counts others. */
static MatchState match_state = {.count = {.humans = 1, .bots = 3}};

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void) {
    return &match_state;
}

static const MwuiNode multiplayer_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_QUICKMATCH, .text_key = "match.multiplayer.quickmatch"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_VERSUS, .text_key = "match.multiplayer.versus"},
    {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode multiplayer_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(multiplayer_rows)};

/* ---- scenario and arena, screen 20 ------------------------------------------------------------------------------ */

/** The entries of each category, its Gauntlet included. */
static const int entry_count[MATCH_CATEGORY_COUNT] = {17, 11, 7, 5};
/** The alpha of a map out of the choice, of an arrow beside the mode without the cursor, and of the corners around the chosen head.
 * An arrow with the cursor pulses from 120 to 250, so one without it has half the lowest of that. */
enum { MAP_ALPHA_IDLE = 172, ARROW_ALPHA_IDLE = 60, HEAD_ALPHA = 250, HEAD_PARTS = 8 };
/** The heads: the middle of the first, the cells from one to the next, their box and the row of its top. */
enum { HEAD_X = 114, HEAD_PITCH = 36, HEAD_W = 34, HEAD_H = 35, HEAD_Y = 21 };
/** The width of the picture of the menu camera in cells: it is 4:3 and as tall as the page. */
enum { PICTURE_W = MWUI_PAGE_ROWS * 4 / 3 };
/** The place of the head in the upper bay of the match options: its middle in cells. */
enum { BAY_HEAD_X = 51, BAY_HEAD_Y = 42 };
/** The name of the mode and its two arrows. */
enum { MODE_Y = 62, MODE_H = 18, MODE_ARROW_LEFT = 97, MODE_ARROW_RIGHT = 268 };
/** The two columns of the maps. Each widens with the window up to its middle. */
static const MwuiCells k_map_column[2] = {{106, 87, 82, 11}, {193, 87, 80, 11}};
static const MwuiHold k_map_hold[2] = {MWUI_HOLD_LEFT_CENTRE, MWUI_HOLD_CENTRE_RIGHT};
static constexpr float MAP_PITCH = 12.3f;
/** How much larger the maps may be written on a 16:9 page and the name of a mode at most. Longer words are as large as fits. */
static constexpr float MAP_LETTERS = 1.35f, MODE_LETTERS = 2.0f;
/** How far the heads and the two columns of the maps stand from the left console on a 16:9 page, more than on a 4:3 page. */
static constexpr float HEAD_IN = 16.0f, MAP_IN[2] = {19.0f, 5.0f};

/** The chrome of the arena and match options pages: the glass, the left console and the narrow bar. */
static const MwuiNode match_left[] = {PAGE_SETUP_LEFT("match.strap.title")};
/* Arena Select's strap is a button, so its words name the input that presses it. */
static const MwuiNode arena_left[] = {PAGE_SETUP_LEFT("match.strap"), PAGE_STRAP_KEYCAP};
static const MwuiNode match_console[] = {PAGE_SETUP_CONSOLE(match_left)};
static const MwuiNode console_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(match_console)};
/* The arena page builds the same chrome in two parts, so that the bar is drawn over the faint heads and they tint no pixel of its
 * bevel. */
static const MwuiNode arena_glass[] = {PAGE_SETUP_GLASS, {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(arena_left)}};
static const MwuiNode arena_bar[] = {PAGE_CONSOLE_BAR};

/** The row of the title of the mode page, in the black bar over the glass. */
enum { MODE_NAME_Y = 7 };

/* The lower bay is a window on the arena the game draws, or for a Gauntlet, which has no one arena, empty glass. */
static const MwuiNode bay_arena[] = {PAGE_ARENA_BAY(MATCH_VIEW_ARENA)};
static const MwuiNode bay_gauntlet[] = {PAGE_GAUNTLET_BAY};
static const MwuiNode bay_pages[2] = {{.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(bay_arena)},
                                      {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(bay_gauntlet)}};

/* The lower bay of a pack arena once its plan is drawn. Until then it is the glass of bay_pages[1]. */
static const MwuiNode bay_plan[] = {
    PAGE_BAY_GLASS(18, 128, 66, 79),
    {.kind = MWUI_IMAGE, .text_key = match_state.plan, .fit = MWUI_FIT_CONTAIN, .cells = {18, 128, 66, 79}},
};

/** One line of the upper bay. */
#define BAY_LINE(key, y) PAGE_WORDS(key, UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, y, 66, 10)
/* What the page says in the upper bay: how to choose a map, or what a Gauntlet is. */
static const MwuiNode words_arena[] = {
    BAY_LINE("match.prompt.press", 31),
    BAY_LINE("match.prompt.input", 42),
    BAY_LINE("match.prompt.select", 52),
    BAY_LINE("match.prompt.map", 62),
};
static const MwuiNode words_gauntlet[] = {
    BAY_LINE("match.gauntlet.0", 29), BAY_LINE("match.gauntlet.1", 38), BAY_LINE("match.gauntlet.2", 47),
    BAY_LINE("match.gauntlet.3", 56), BAY_LINE("match.gauntlet.4", 65), BAY_LINE("match.gauntlet.5", 74),
};
static const MwuiNode words_pages[2] = {{.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(words_arena)},
                                        {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(words_gauntlet)}};
/**
 * Tells how far a window is on the way from 4:3 to 16:9, which gives the map page more room.
 * @param w Its width in pixels.
 * @param h Its height in pixels.
 * @return 0 to 1, 0 for a window with no pixels.
 */
static float window_opens(float w, float h) {
    if (!(w > 0.0f) || !(h > 0.0f)) {
        return 0.0f;
    }
    const float most = k_console_widen.most;
    const float columns = mwui_square_columns(w, h, &k_console_widen);
    const float open = (columns - (float)PICTURE_W) / (most - (float)PICTURE_W);
    return open < 0.0f ? 0.0f : open;
}

/** Tells the same of the window the pages stand in, 0 before there is a target. */
static float page_opens(void) {
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    return window_opens(w, h);
}

/**
 * Finds the middle of a head in cells of the page.
 * @param place Its place in the row, from 0.
 * @param opens What window_opens tells.
 * @return The column.
 */
static float head_middle(int place, float opens) {
    return (float)(HEAD_X + HEAD_PITCH * place) + HEAD_IN * opens;
}

/** Marks a node of the glass between the consoles, which is hidden while the doors move. */
static MwuiNode on_glass(MwuiNode node, MwuiHold hold) {
    node.pane = 1;
    node.hold = hold;
    return node;
}

/**
 * Builds a picture stretched over a box.
 * @param key The picture.
 * @param cells Its box.
 * @param alpha The draw alpha.
 * @return The node.
 */
static MwuiNode page_picture(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells};
}

/**
 * Finds the row of an entry of the list on show.
 * @param entry The entry.
 * @return Its row id.
 */
static int entry_row(int entry) {
    return match_state.category == MATCH_CATEGORY_PACK ? MATCH_ROW_PACK + entry - 1
                                                       : MATCH_ROW_ENTRY + match_state.category * MATCH_ENTRY_STRIDE + entry;
}

/** Counts the heads: one for each category of the cartridge and the mark of the pack arenas, while there are any. */
static int head_count(void) {
    return MATCH_CATEGORY_COUNT + (match_state.packs > 0 ? 1 : 0);
}

/**
 * Finds the place among the heads of the mode in force. The modes of code/modes have the faint heads past the others.
 * @return The place, from 0.
 */
static int chosen_head(void) {
    return match_state.extra.title ? head_count() + match_state.extra.type - MATCH_CATEGORY_COUNT : match_state.category;
}

/**
 * Builds the row of the heads, which the game draws: a button for each, the faint heads of modes that have none of their own, and
 * gold corners around the one of the mode in force.
 * @return The page that holds them.
 */
static MwuiNode heads_page(void) {
    static MwuiNode nodes[MATCH_CATEGORY_COUNT + 1 + PAGE_TOTEMS + HEAD_PARTS];
    static MwuiStep steps[MATCH_CATEGORY_COUNT + 1];
    /* The two strokes of each corner, from the corner of the box of the head. */
    static const MwuiCells marks[HEAD_PARTS] = {{0, 0, 1.5f, 7},      {1.5f, 0, 5.5f, 1.5f},     {32.5f, 0, 1.5f, 7},  {27, 0, 5.5f, 1.5f},
                                                {0, 28, 1.5f, 7},     {1.5f, 33.5f, 5.5f, 1.5f}, {32.5f, 28, 1.5f, 7}, {27, 33.5f, 5.5f, 1.5f}};
    const int heads = head_count(), chosen = chosen_head();
    const float opens = page_opens();
    int count = 0;
    for (int i = 0; i < heads; i++) {
        const MwuiCells at = {head_middle(i, opens) - 0.5f * (float)HEAD_W, HEAD_Y, HEAD_W, HEAD_H};
        steps[i] = (MwuiStep){.left = i > 0 ? MATCH_ROW_HEAD + i - 1 : 0, .down = MATCH_ROW_MODE};
        steps[i].right = i + 1 < heads ? MATCH_ROW_HEAD + i + 1 : 0;
        nodes[count++] = on_glass((MwuiNode){.kind = MWUI_BUTTON, .id = MATCH_ROW_HEAD + i, .bare = 1, .bar = MWUI_BAR_CURSOR,
                                             .say = MWUI_SAY_TURN, .step = &steps[i], .cells = at}, MWUI_HOLD_LEFT);
    }
    for (int i = 0; i < PAGE_TOTEMS; i++) {
        const float x = head_middle(heads + i, opens) - 0.5f * k_page_totem_side;
        const bool named = chosen == heads + i;
        MwuiNode totem = page_picture(UI_ASSETS_TOTEM_KEY, (MwuiCells){x, k_page_totem_top, k_page_totem_side, k_page_totem_side},
                                      named ? HEAD_ALPHA : k_page_totem_alpha[i]);
        totem.spare = 1;
        nodes[count++] = on_glass(totem, MWUI_HOLD_LEFT);
    }
    const float x = head_middle(chosen, opens) - 0.5f * (float)HEAD_W;
    for (int i = 0; chosen < heads + PAGE_TOTEMS && i < HEAD_PARTS; i++) {
        MwuiNode mark = page_picture(UI_ART_LINK_BAR, (MwuiCells){x + marks[i].x, (float)HEAD_Y + marks[i].y, marks[i].w, marks[i].h},
                                     HEAD_ALPHA);
        mark.spare = 1;
        mark.reach = x + (float)HEAD_W - mark.cells.x - mark.cells.w; /* the corners come and go together */
        nodes[count++] = on_glass(mark, MWUI_HOLD_LEFT);
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/** Bytes of the name of a mode played in teams, with its terminator. */
enum { MODE_NAME_BYTES = 40 };

/**
 * Names a mode of code/modes that is played in teams, as Blood Lust and Team Blood Lust are named.
 * @param title Its word key.
 * @param name Receives the name.
 * @return The name, or nullptr for a key without words or a name with no room.
 */
static const char *team_name(const char *title, char name[MODE_NAME_BYTES]) {
    const char *words = ModeWords(title);
    if (!words) {
        return nullptr;
    }
    const int length = snprintf(name, MODE_NAME_BYTES, "TEAM %s", words);
    return length > 0 && length < MODE_NAME_BYTES ? name : nullptr;
}

/**
 * Answers the name of the mode in force: that of the chosen head, of a mode past the four, or of the list of the pack arenas.
 * @param match The state.
 * @return The words, or nullptr for a category with no mode.
 */
static const char *mode_name(const MatchState *match) {
    static const char *const heads[MATCH_CATEGORY_COUNT] = {"mode_blood_lust", "mode_team_blood_lust", "mode_frag_tag",
                                                            "mode_capture_the_flag"};
    static char name[MODE_NAME_BYTES];
    if (match->extra.title) {
        return match->extra.sides ? team_name(match->extra.title, name) : ModeWords(match->extra.title);
    }
    if (match->category == MATCH_CATEGORY_PACK) {
        return "PACK ARENAS";
    }
    return match->category >= 0 && match->category < MATCH_CATEGORY_COUNT ? ModeWords(heads[match->category]) : nullptr;
}

/**
 * Builds the name of the mode in big letters between its two arrows, which light up with the cursor, and the button on the strap.
 * @return The page that holds them.
 */
static MwuiNode mode_page(void) {
    static MwuiNode nodes[5];
    static MwuiStep turn, strap;
    const int chosen = entry_row(match_state.selection);

    turn = (MwuiStep){.up = MATCH_ROW_HEAD + (chosen_head() < head_count() ? chosen_head() : 0), .down = chosen};
    strap = (MwuiStep){.right = chosen, .up = MATCH_ROW_MODE};
    nodes[0] = on_glass((MwuiNode){.kind = MWUI_CHOICE, .id = MATCH_ROW_MODE, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = &turn,
                                   .cells = {93, MODE_Y, 180, MODE_H}}, MWUI_HOLD_CENTRE);
    nodes[1] = on_glass((MwuiNode){.kind = MWUI_LABEL, .text_key = "match.scenario.mode", .bare = 1, .thin = 1,
                                   .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                                   .letters = MODE_LETTERS, .cells = {105, MODE_Y, 160, MODE_H}},
                        MWUI_HOLD_CENTRE);
    nodes[2] = on_glass(page_picture(UI_ART_ARROW_LEFT, (MwuiCells){MODE_ARROW_LEFT, MODE_Y + 4, 5, 10}, ARROW_ALPHA_IDLE), MWUI_HOLD_CENTRE);
    nodes[2].id = MATCH_ROW_MODE;
    nodes[2].turns_back = MATCH_ROW_MODE;
    nodes[3] = on_glass(page_picture(UI_ART_ARROW_RIGHT, (MwuiCells){MODE_ARROW_RIGHT, MODE_Y + 4, 5, 10}, ARROW_ALPHA_IDLE), MWUI_HOLD_CENTRE);
    nodes[3].id = MATCH_ROW_MODE;
    nodes[4] = (MwuiNode){.kind = MWUI_BUTTON, .id = MATCH_ROW_CONFIRM, .bare = 1, .bar = MWUI_BAR_CURSOR, .strap = 1,
                          .say = MWUI_SAY_STRAP, .hold = MWUI_HOLD_LEFT, .step = &strap, .cells = {17, 104, 60, 14}};
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
}

/**
 * Names where the four directions lead from a map. Up from the head of a column is the mode, the foot of the first column leads on
 * to the second and the first column leads left to the strap. A list longer than the page goes on past both ends.
 * @param at The place of the map on show.
 * @return The steps.
 */
static MwuiStep map_step(int at) {
    const int first = match_state.map_first, count = match_state.map_count;
    const int column = at / MATCH_MAP_ROWS, row = at % MATCH_MAP_ROWS;
    const int beside = at + MATCH_MAP_ROWS < count ? at + MATCH_MAP_ROWS : count - 1;
    const bool before = at == 0 && match_state.category == MATCH_CATEGORY_PACK && first > 1;
    MwuiStep step = {.up = row > 0 ? entry_row(first + at - 1) : MATCH_ROW_MODE};
    step.down = first + at + 1 < match_state.map_end ? entry_row(first + at + 1) : 0;
    if (before) {
        step.up = entry_row(first - 1);
    }
    if (column == 0) {
        step.left = MATCH_ROW_CONFIRM;
        step.right = count > MATCH_MAP_ROWS ? entry_row(first + beside) : 0;
    } else {
        step.left = entry_row(first + at - MATCH_MAP_ROWS);
    }
    return step;
}

/**
 * Builds the maps of the mode in two columns, the chosen one bright wherever the cursor is, so its words are no part of the row. A list longer than the page has a button with no area for the
 * map before the first one on show and for the one after the last, so a cursor steps on to it.
 * @return The page that holds them.
 */
static MwuiNode maps_page(void) {
    static const char *const names[MATCH_MAPS_SHOWN] = {
        "match.map.0",  "match.map.1",  "match.map.2",  "match.map.3",  "match.map.4",  "match.map.5",
        "match.map.6",  "match.map.7",  "match.map.8",  "match.map.9",  "match.map.10", "match.map.11",
        "match.map.12", "match.map.13", "match.map.14", "match.map.15", "match.map.16", "match.map.17"};
    static MwuiNode nodes[2 * MATCH_MAPS_SHOWN + 2];
    static MwuiStep steps[MATCH_MAPS_SHOWN];
    const float opens = page_opens(), letters = 1.0f + (MAP_LETTERS - 1.0f) * opens;
    const int first = match_state.map_first, end = first + match_state.map_count;
    int count = 0;
    for (int i = 0; i < match_state.map_count; i++) {
        const int column = i / MATCH_MAP_ROWS;
        MwuiCells at = k_map_column[column];
        at.y += MAP_PITCH * (float)(i % MATCH_MAP_ROWS);
        at.x += MAP_IN[column] * opens;
        at.w -= MAP_IN[column] * opens;
        steps[i] = map_step(i);
        nodes[count++] = on_glass((MwuiNode){.kind = MWUI_BUTTON, .id = entry_row(first + i), .bare = 1, .bar = MWUI_BAR_CURSOR,
                                             .step = &steps[i], .cells = at},
                                  k_map_hold[column]);
        nodes[count++] = on_glass((MwuiNode){.kind = MWUI_LABEL, .text_key = names[i], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                                             .align = MWUI_ALIGN_LEFT, .letters = letters,
                                             .alpha = first + i == match_state.selection ? 0 : MAP_ALPHA_IDLE, .cells = at},
                                  k_map_hold[column]);
    }
    const bool before = match_state.category == MATCH_CATEGORY_PACK && first > 1;
    const bool after = end < match_state.map_end;
    const int past[2] = {before * (first - 1), after * end}; /* 0 for none */
    for (int i = 0; i < 2; i++) {
        if (past[i] > 0) {
            nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = entry_row(past[i]), .bare = 1,
                                        .cells = {k_map_column[i].x, k_map_column[i].y, 0, 0}};
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/* ---- match options, screen 21 ----------------------------------------------------------------------------------- */

/** The boxes of START GAME and GO BACK at the heights of the two actions on every page of the menu grid. Each is as high as the way
 * from one to the other, so they meet and never overlap. */
static constexpr float ACTION_H = (STEEL_GO_BACK - STEEL_CONTINUE) / STEEL_GRID_PX;
static constexpr float ACTION_START_Y = STEEL_CONTINUE / STEEL_GRID_PX - 0.5f * ACTION_H, ACTION_BACK_Y = ACTION_START_Y + ACTION_H;
#define ACTION_BUTTON(row, y)                                                                                           \
    {.kind = MWUI_BUTTON, .id = (row), .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {93, (y), 180, ACTION_H}}

/** A row of the options page is the box that takes the cursor. Its words carry the id of the row and light up with it. */
#define OPTION_ROW(row, y)                                                                                              \
    {.kind = MWUI_CHOICE, .id = (row), .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {93, (y), 180, 12}}
#define OPTION_BUTTON(row, y)                                                                                           \
    {.kind = MWUI_BUTTON, .id = (row), .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {93, (y), 180, 12}}
#define OPTION_WORDS(row, key, place, x, y, w)                                                                          \
    {.kind = MWUI_LABEL, .id = (row), .text_key = (key), .bare = 1, .align = (place), .cells = {(x), (y), (w), 12}}
#define OPTION_LIMIT(limit, x, y, label, value, unit)                                                                   \
    OPTION_WORDS(MATCH_ROW_LIMIT + (limit), label, MWUI_ALIGN_LEFT, x, y, 66),                                          \
        OPTION_WORDS(MATCH_ROW_LIMIT + (limit), value, MWUI_ALIGN_RIGHT, 194, y, 22),                                   \
        OPTION_WORDS(MATCH_ROW_LIMIT + (limit), unit, MWUI_ALIGN_LEFT, 221, y, 40)

/** A limit slot that holds a rule of a mode. Its value is wider than a limit, as a time shows minutes and seconds. */
#define OPTION_RULE(slot, y, label, value)                                                                              \
    {OPTION_WORDS(MATCH_ROW_LIMIT + (slot), label, MWUI_ALIGN_RIGHT, 103, y, 82),                                       \
     OPTION_WORDS(MATCH_ROW_LIMIT + (slot), value, MWUI_ALIGN_CENTRE, 190, y, 40)}
/** An arrow beside a value that turns, as bright as the idle words of its row. It lights up with the row. The left one names
 * the row it turns back. */
#define OPTION_ARROW(row, back, art, x, y)                                                                              \
    {.kind = MWUI_IMAGE, .id = (row), .turns_back = (back), .text_key = (art), .fit = MWUI_FIT_STRETCH, .alpha = 100,   \
     .cells = {(x), (y) + 2, 3.5f, 7}}

/* The words of each row, placed in the row at the top of the page. The build moves them to theirs. */
static const MwuiNode options_limits[MATCH_LIMIT_COUNT][3] = {
    {OPTION_LIMIT(MATCH_LIMIT_FRAG, 121, 0, "match.options.frag", "match.options.value.0", "match.options.frags")},
    {OPTION_LIMIT(MATCH_LIMIT_TIME, 123, 0, "match.options.time", "match.options.value.1", "match.options.min")},
    {OPTION_LIMIT(MATCH_LIMIT_TAG, 128, 0, "match.options.tag", "match.options.value.2", "match.options.tags")},
    {OPTION_LIMIT(MATCH_LIMIT_FLAG, 121, 0, "match.options.flag", "match.options.value.3", "match.options.flags")},
};
static const MwuiNode options_rules[MATCH_LIMIT_COUNT][2] = {
    OPTION_RULE(0, 0, "match.options.rule.0", "match.options.set.0"),
    OPTION_RULE(1, 0, "match.options.rule.1", "match.options.set.1"),
    OPTION_RULE(2, 0, "match.options.rule.2", "match.options.set.2"),
    OPTION_RULE(3, 0, "match.options.rule.3", "match.options.set.3"),
};
static const MwuiNode options_friend[] = {
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend", MWUI_ALIGN_LEFT, 121, 0, 68),
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend.value", MWUI_ALIGN_RIGHT, 195, 0, 22),
};

/* What stands on the page in every mode: the two buttons, and the name of the map under the glass. */
static const MwuiNode options_ends[] = {
    OPTION_WORDS(MATCH_ROW_START, "match.options.start", MWUI_ALIGN_LEFT, 151, ACTION_START_Y + 0.5f, 71),
    {.kind = MWUI_LABEL, .id = MATCH_ROW_BACK, .text_key = "match.back", .bare = 1, .thin = 1,
     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT, .cells = {166, ACTION_BACK_Y, 38, ACTION_H}},
    PAGE_WORDS("match.scenario.arena.value", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 105, 203, 160, 10),
};

/** The notice of a match whose fighters are all in one team, over START GAME, and the alpha of START GAME meanwhile. */
static const MwuiNode options_notice = {.kind = MWUI_LABEL, .text_key = "=ONE TEAM HOLDS EVERYONE", .bare = 1, .thin = 1,
                                        .bank = UI_FONT_STYLE_THIN_WHITE, .refusal = 1, .align = MWUI_ALIGN_CENTRE,
                                        .cells = {98, ACTION_START_Y - 10.0f, 170, 10}};
enum { START_REFUSED_ALPHA = 77 };

/** The rows of the settings: the middle of the group, the cells from one row to the next with few of them and with many, and how
 * many are few. */
static constexpr float OPTION_MIDDLE = 85.0f, OPTION_PITCH = 22.5f, OPTION_PITCH_MANY = 18.0f;
enum { OPTION_FEW = 3 };

/**
 * Tells whether the match is set to a Gauntlet, entry 0 of a category.
 * @return 1 for a Gauntlet, 0 for one arena.
 */
static int is_gauntlet(void) {
    return match_state.selection == 0;
}

/**
 * Tells whether the state names an entry of a category, and says what is wrong when it does not.
 * @return true for a known category and an entry of it.
 */
static bool selection_valid(void) {
    const bool pack = match_state.category == MATCH_CATEGORY_PACK;
    const bool known = pack || (unsigned)match_state.category < MATCH_CATEGORY_COUNT;
    const int first = pack ? 1 : 0; /* pack arenas have no Gauntlet */
    int end = 0;
    if (known) {
        end = pack ? match_state.packs + 1 : entry_count[match_state.category];
    }
    if (match_state.selection < first || match_state.selection >= end) {
        (void)fprintf(stderr, "match: category %d entry %d\n", match_state.category, match_state.selection);
        return false;
    }
    return true;
}

/**
 * Picks the lower bay: the arena, the head of a Gauntlet, or the plan of a pack arena.
 * @return The page of the bay.
 */
static MwuiNode bay_page(void) {
    if (match_state.category != MATCH_CATEGORY_PACK) {
        return bay_pages[is_gauntlet()];
    }
    return match_state.plan[0] == '\0' ? bay_pages[1] : (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(bay_plan)};
}

/**
 * Builds the multiplayer screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_multiplayer(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_QUICKMATCH;
    return &multiplayer_root;
}

/**
 * Builds the map page: the heads, the name of the mode and its maps. The chosen map is the one the cursor went to last.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_scenario(void *state, int *focus_id) {
    (void)state;
    if (Setup_Prepare() != MOTECH_OK || !selection_valid()) {
        return nullptr;
    }
    static MwuiNode pages[7];
    static MwuiNode root;
    if (*focus_id == 0) {
        *focus_id = entry_row(match_state.selection);
    }
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(arena_glass)};
    pages[1] = bay_page();
    pages[2] = heads_page();
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(arena_bar)};
    pages[4] = mode_page();
    pages[5] = maps_page();
    pages[6] = words_pages[is_gauntlet()];
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/* ---- the mode page of a pack arena, screen 20048 ------------------------------------------------------------------ */

/** The row of the first mode and the way to the next one. */
enum { KIND_FIRST_Y = 30, KIND_PITCH = 12 };

/* The words over the rows, the arena under them and the way back. */
static const MwuiNode modes_words[] = {
    PAGE_WORDS("=CHOOSE A GAME MODE", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 93, MODE_NAME_Y, 180, 10),
    PAGE_WORDS("match.scenario.arena.value", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 93, 203, 180, 10),
    ACTION_BUTTON(MATCH_ROW_BACK, ACTION_BACK_Y),
    {.kind = MWUI_LABEL, .id = MATCH_ROW_BACK, .text_key = "match.back", .bare = 1, .thin = 1,
     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .cells = {93, ACTION_BACK_Y, 180, ACTION_H}},
};
/* How to win the mode under the cursor, in the upper bay. */
static const MwuiNode modes_goal[MODE_GOAL_LINES] = {
    BAY_LINE("match.goal.0", 36), BAY_LINE("match.goal.1", 46), BAY_LINE("match.goal.2", 56), BAY_LINE("match.goal.3", 66)};

/**
 * Builds the mode page of a pack arena.
 * @param state The MatchState of the screens.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on the chosen mode.
 * @return The tree root, or nullptr for a state with no pack arena, no mode or more modes than the page has room for.
 */
static const MwuiNode *build_modes(void *state, int *focus_id) {
    static const char *const names[] = {"match.kind.0", "match.kind.1", "match.kind.2", "match.kind.3", "match.kind.4",
                                        "match.kind.5", "match.kind.6", "match.kind.7", "match.kind.8", "match.kind.9",
                                        "match.kind.10", "match.kind.11"};
    static_assert(sizeof names / sizeof names[0] == MATCH_KIND_ROWS, "each row has a name");
    static constexpr float LAST_MIDDLE = KIND_FIRST_Y + KIND_PITCH * (MATCH_KIND_ROWS - 1) + 6; /* a row is twelve cells high */
    static constexpr bool CLEAR = LAST_MIDDLE + STEEL_ACTIONS_CLEAR / STEEL_GRID_PX <= STEEL_GO_BACK / STEEL_GRID_PX;
    static_assert(CLEAR, "GO BACK stands clear of the last row");
    static MwuiNode rows[2 * MATCH_KIND_ROWS];
    static MwuiNode pages[5];
    static MwuiNode root;
    const MatchState *match = state;
    const int modes = match->kind_count, chosen = match->kind_chosen;

    if (match->category != MATCH_CATEGORY_PACK || !selection_valid()) {
        return nullptr;
    }
    const bool fits = modes >= 1 && modes <= MATCH_KIND_ROWS, listed = chosen >= 0 && chosen < modes;
    if (!fits || !listed) {
        (void)fprintf(stderr, "match: mode %d of %d on %s\n", chosen, modes, match->arena);
        return nullptr;
    }
    for (int i = 0; i < modes; i++) {
        const float y = (float)(KIND_FIRST_Y + KIND_PITCH * i);
        rows[2 * i] = (MwuiNode)OPTION_BUTTON(MATCH_ROW_KIND + i, y);
        rows[2 * i + 1] = (MwuiNode)OPTION_WORDS(MATCH_ROW_KIND + i, names[i], MWUI_ALIGN_CENTRE, 93, y, 180);
    }
    if (*focus_id == 0) {
        *focus_id = MATCH_ROW_KIND + chosen;
    }
    pages[0] = console_page;
    pages[1] = bay_page();
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .children = rows, .child_count = 2 * modes};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(modes_words)};
    pages[4] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(modes_goal)};
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/** The nodes of a table. */
#define NODES_OF(table) ((int)(sizeof(table) / sizeof(table)[0]))
/** The most settings of a page, the most words of one and the nodes the page has in every mode. */
enum {
    OPTION_SETTINGS = MATCH_LIMIT_COUNT + 1,
    OPTION_SETTING_NODES = NODES_OF(options_limits[0]) + 1,
    OPTION_NODES = OPTION_SETTINGS * OPTION_SETTING_NODES + NODES_OF(options_ends) + 3
};

/** The nodes of the options page as it is built. */
typedef struct OptionNodes {
    MwuiNode node[OPTION_NODES];
    int count;
} OptionNodes;

/**
 * Adds a setting: the box that takes the cursor and its words.
 * @param page The page.
 * @param row The box, its id and kind.
 * @param words Its words, placed for the top of the page.
 * @param count How many there are.
 * @param y The row of the setting.
 */
static void add_setting(OptionNodes *page, MwuiNode row, const MwuiNode *words, int count, float y) {
    row.cells.y = y;
    page->node[page->count++] = row;
    for (int i = 0; i < count; i++) {
        MwuiNode *node = &page->node[page->count++];
        *node = words[i];
        node->cells.y += y;
    }
}

/** Tells whether the page has a row for a limit: every rule of a mode past the four, and the limits the match type plays to. */
static bool limit_shown(const MatchOptions *options, int limit) {
    return !options->limit_off[limit];
}

/** Counts the settings the mode in force has. */
static int setting_count(const MatchOptions *options) {
    int count = !options->friend_off;
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        count += limit_shown(options, i);
    }
    return count;
}

/**
 * Builds the settings of the mode in force around the middle of the glass, START GAME and GO BACK under them and the name of the
 * map. While one team holds everyone START GAME is dim, refuses and has a notice over it.
 * @param options What the page shows.
 * @return The page that holds them.
 */
static MwuiNode option_page(const MatchOptions *options) {
    static OptionNodes page;
    const int settings = setting_count(options);
    const float pitch = settings > OPTION_FEW ? OPTION_PITCH_MANY : OPTION_PITCH;
    float y = OPTION_MIDDLE - 0.5f * pitch * (float)(settings - 1) - 6.0f; /* a row is twelve cells high */

    page.count = 0;
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        if (!limit_shown(options, i)) {
            continue;
        }
        const bool ruled = options->rule[i] != nullptr;
        const MwuiNode *words = ruled ? options_rules[i] : options_limits[i];
        const int count = ruled ? NODES_OF(options_rules[i]) : NODES_OF(options_limits[i]);
        add_setting(&page, (MwuiNode)OPTION_ROW(MATCH_ROW_LIMIT + i, 0), words, count, y);
        y += pitch;
    }
    if (!options->friend_off) {
        add_setting(&page, (MwuiNode)OPTION_ROW(MATCH_ROW_KILL_FRIEND, 0), options_friend, NODES_OF(options_friend), y);
    }
    MwuiNode start = ACTION_BUTTON(MATCH_ROW_START, ACTION_START_Y);
    start.say = options->one_holds_all ? MWUI_SAY_REFUSAL : MWUI_SAY_KIND;
    page.node[page.count++] = start;
    page.node[page.count++] = (MwuiNode)ACTION_BUTTON(MATCH_ROW_BACK, ACTION_BACK_Y);
    for (int i = 0; i < NODES_OF(options_ends); i++) {
        MwuiNode *node = &page.node[page.count++];
        *node = options_ends[i];
        if (node->id == MATCH_ROW_START && options->one_holds_all) {
            node->alpha = START_REFUSED_ALPHA;
        }
    }
    if (options->one_holds_all) {
        page.node[page.count++] = options_notice;
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = page.node, .child_count = page.count};
}

/** The lines of the name of a mode in the upper bay, the row of the first one of two and of three, and the rows of each. */
enum { NAME_LINES = 3, NAME_LINE_BYTES = 16, NAME_TWO_Y = 63, NAME_THREE_Y = 59, NAME_LINE_H = 12 };
static constexpr float NAME_LETTERS = 1.3f;

/**
 * Builds the upper bay of the options: under the head of the mode, which the game draws, its name with a word to a line. A mode
 * with no head of its own has the faint one.
 * @param options What the page shows.
 * @return The page that holds it.
 */
static MwuiNode name_page(const MatchOptions *options) {
    static char lines[NAME_LINES][NAME_LINE_BYTES];
    static MwuiNode nodes[NAME_LINES + 1];
    static char name[MODE_NAME_BYTES];
    const char *words = options->teamed ? team_name(options->mode, name) : ModeWords(options->mode);
    int count = 0, used = 0;
    while (words && *words != '\0' && used < NAME_LINES) {
        /* The last line takes the rest. THE goes with the word after it. */
        const bool article = strncmp(words, "THE ", 4) == 0 || strncmp(words, "OF ", 3) == 0;
        const size_t from = article ? strcspn(words, " ") + 1 : 0;
        const size_t length = used + 1 < NAME_LINES ? from + strcspn(words + from, " ") : strlen(words);
        (void)snprintf(lines[used++], NAME_LINE_BYTES, "=%.*s", (int)length, words);
        words += length;
        words += *words == ' ';
    }
    if (options->head < 0) {
        nodes[count++] = page_picture(UI_ASSETS_TOTEM_KEY,
                                      (MwuiCells){(float)BAY_HEAD_X - 0.5f * k_page_totem_side, (float)BAY_HEAD_Y - 0.5f * k_page_totem_side,
                                                  k_page_totem_side, k_page_totem_side}, HEAD_ALPHA);
    }
    for (int i = 0; i < used; i++) {
        const float y = (float)((used < NAME_LINES ? NAME_TWO_Y : NAME_THREE_Y) + NAME_LINE_H * i);
        nodes[count] = (MwuiNode)PAGE_WORDS(lines[i], UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, y, 66, NAME_LINE_H);
        nodes[count++].letters = NAME_LETTERS;
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/**
 * Builds the match options screen tree.
 * @param state The MatchState of the screens.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on START GAME.
 * @return The tree root.
 */
static const MwuiNode *build_options(void *state, int *focus_id) {
    const MatchState *match = state;
    static MwuiNode pages[4];
    static MwuiNode root;
    if (*focus_id == 0) {
        *focus_id = MATCH_ROW_START;
    }
    pages[0] = console_page;
    pages[1] = bay_page();
    pages[2] = name_page(&match->options);
    pages[3] = option_page(&match->options);
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/** One fixed word of a match setup screen. */
typedef struct MatchWord {
    const char *key;
    int rom_id;       /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text; /* the port label, only when rom_id is 0 */
} MatchWord;

static const MatchWord match_words[] = {
    {"match.back", ROM_TEXT_GO_BACK, nullptr},
    /* Port literals below: the cartridge has no Create Match or Quickmatch string. */
    /* Create Match row of the multiplayer menu. */
    {"match.multiplayer.versus", 0, "Create Match"},
    /* Quickmatch row of the multiplayer menu. */
    {"match.multiplayer.quickmatch", 0, "Quickmatch"},
    {"match.gauntlet.0", ROM_TEXT_THE_GAUNTLET, nullptr},
    {"match.gauntlet.1", ROM_TEXT_RANDOMLY, nullptr},
    {"match.gauntlet.2", ROM_TEXT_PLAYS_ALL, nullptr},
    {"match.gauntlet.3", ROM_TEXT_MAPS_IN_THE, nullptr},
    {"match.gauntlet.4", ROM_TEXT_MISSION_TREE, nullptr},
    {"match.gauntlet.5", ROM_TEXT_AS_A_SERIES, nullptr},
    {"match.prompt.select", ROM_TEXT_TO_SELECT, nullptr},
    {"match.prompt.map", ROM_TEXT_A_MAP, nullptr},
    {"match.options.frag", ROM_TEXT_FRAG_LIMIT, nullptr},
    {"match.options.time", ROM_TEXT_TIME_LIMIT, nullptr},
    {"match.options.tag", ROM_TEXT_TAG_LIMIT, nullptr},
    {"match.options.flag", ROM_TEXT_FLAG_LIMIT, nullptr},
    {"match.options.frags", ROM_TEXT_FRAGS, nullptr},
    {"match.options.min", ROM_TEXT_MIN, nullptr},
    {"match.options.tags", ROM_TEXT_TAGS, nullptr},
    {"match.options.flags", ROM_TEXT_FLAGS, nullptr},
    {"match.options.friend", ROM_TEXT_KILL_FRIEND, nullptr},
    {"match.options.start", ROM_TEXT_START_GAME, nullptr},
};

/**
 * Writes the prompt of the arena page over its two lines: PRESS with the keycap Player 1 confirms with, then the noun of
 * that input. With no key bound the first line says so and the second is empty.
 * @param first True for the first line.
 * @return The words, or nullptr when the input of Player 1 does not read.
 */
static const char *prompt_words(bool first) {
    static char press[PROMPT_LINE_BYTES + 8], noun[PROMPT_LINE_BYTES];
    char input[PROMPT_LINE_BYTES] = "";
    const int status = prompt_confirm_input(input, sizeof input);

    if (status == MOTECH_ERR_NOT_FOUND) {
        (void)snprintf(press, sizeof press, "%s", input);
        return first ? press : "";
    }
    if (status != MOTECH_OK) {
        return nullptr;
    }
    const char *mark = strrchr(input, MWUI_CAP_MARK[0]);
    if (!mark) {
        return nullptr;
    }
    (void)snprintf(press, sizeof press, "PRESS %.*s", (int)(mark - input) + 1, input);
    (void)snprintf(noun, sizeof noun, "%s", mark + 1 + strspn(mark + 1, " "));
    return first ? press : noun;
}

/**
 * Reads the number at the end of a key.
 * @param digits What stands there.
 * @param count How many there are.
 * @return The number, or -1 for other characters or a number past the last one.
 */
static int key_number(const char *digits, int count) {
    char *end = nullptr;
    const long number = strtol(digits, &end, 10);
    const bool whole = end != digits && *end == '\0';
    const bool known = number >= 0 && number < count;
    return whole && known ? (int)number : -1;
}

/**
 * Answers the name of a map on show.
 * @param match The state.
 * @param key The text key.
 * @return The name, or nullptr for another key or a place with no map.
 */
static const char *map_name(const MatchState *match, const char *key) {
    static const char head[] = "match.map.";
    if (strncmp(key, head, sizeof head - 1) != 0) {
        return nullptr;
    }
    const int place = key_number(key + sizeof head - 1, match->map_count < MATCH_MAPS_SHOWN ? match->map_count : MATCH_MAPS_SHOWN);
    return place >= 0 && memchr(match->map[place], '\0', sizeof match->map[place]) ? match->map[place] : nullptr;
}

/**
 * Answers the words of the mode page: the name of a row, or a line of how to win the chosen mode.
 * @param match The state.
 * @param key The text key.
 * @return The words, or nullptr for a key of another page or a row with no mode.
 */
static const char *kind_words(const MatchState *match, const char *key) {
    const bool name = strncmp(key, "match.kind.", 11) == 0, goal = strncmp(key, "match.goal.", 11) == 0;
    if (!name && !goal) {
        return nullptr;
    }
    const int number = key_number(key + 11, MATCH_KIND_ROWS);
    if (number < 0) {
        return nullptr;
    }
    const int place = name ? number : match->kind_chosen;
    if (place < 0 || place >= match->kind_count) {
        return nullptr;
    }
    const MatchKind *kind = &match->kind[place];
    if (goal) {
        return ModeGoal(kind->title, number);
    }
    /* The types of the cartridge have a name of their own in teams. */
    static char names[MATCH_KIND_ROWS][MODE_NAME_BYTES];
    return kind->sides && kind->type >= MATCH_CATEGORY_COUNT ? team_name(kind->title, names[number]) : ModeWords(kind->title);
}

/**
 * Reads the slot at the end of a key.
 * @param key The key.
 * @param head What stands before the slot.
 * @return The slot, or -1 for another key or a slot the page does not have.
 */
static int slot_of(const char *key, const char *head) {
    const size_t length = strlen(head);
    if (strncmp(key, head, length) != 0) {
        return -1;
    }
    const int slot = key[length] - '0';
    return slot >= 0 && slot < MATCH_LIMIT_COUNT && key[length + 1] == '\0' ? slot : -1;
}

/**
 * Answers the value of a rule of a mode: a time as minutes and seconds, where 0 is no limit, or the plain number.
 * @param options The rules.
 * @param slot The slot of the rule.
 * @return The words, or nullptr for a slot with no rule or a value that does not fit.
 */
static const char *rule_value(const MatchOptions *options, int slot) {
    static char values[MATCH_LIMIT_COUNT][24];
    const int value = options->limit[slot];
    const uint32_t kind = options->rule_kind[slot];

    if (!options->rule[slot]) {
        return nullptr;
    }
    const bool time = kind == MOTECH_GAME_RULE_SECONDS || kind == MOTECH_GAME_RULE_HOLD_SECONDS;
    if (time && value == 0) {
        return "OFF";
    }
    const int length = time ? snprintf(values[slot], sizeof values[slot], "%d:%02d", value / 60, value % 60)
                            : snprintf(values[slot], sizeof values[slot], "%d", value);
    return length > 0 && (size_t)length < sizeof values[slot] ? values[slot] : nullptr;
}

/**
 * Answers the words of a value of the match options screen.
 * @param options The rules.
 * @param key The text key after "match.options.".
 * @return The words, or nullptr for a key that names no value or a value out of range.
 */
static const char *option_value(const MatchOptions *options, const char *key) {
    /* Room for any int with its sign, so a number is never cut. */
    static char limits[MATCH_LIMIT_COUNT][12];

    const int limit = slot_of(key, "value."), rule = slot_of(key, "rule."), set = slot_of(key, "set.");
    if (limit >= 0) {
        (void)snprintf(limits[limit], sizeof limits[limit], "%d", options->limit[limit]);
        return limits[limit];
    }
    if (rule >= 0) {
        return ModeWords(options->rule[rule]);
    }
    if (set >= 0) {
        return rule_value(options, set);
    }
    if (strcmp(key, "friend.value") == 0) {
        return RomText(options->kill_friend ? ROM_TEXT_YES : ROM_TEXT_NO);
    }
    return nullptr;
}

/**
 * Answers the words of a strap: with the keycap of the input that presses it on Arena Select, or alone.
 * @param key The text key.
 * @return The words, or nullptr for another key or a keycap that does not read.
 */
static const char *strap_words(const char *key) {
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strcmp(key, "match.strap") == 0 || strcmp(key, "match.strap.title") == 0) {
        return RomText(ROM_TEXT_OPTIONS);
    }
    return nullptr;
}

/**
 * Answers the words of every match setup screen.
 * @param state The MatchState of the screens.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no screen of this slice names.
 */
static const char *match_text(void *state, const char *key) {
    const MatchState *match = state;

    if (!key) {
        return nullptr;
    }
    const char *strap = strap_words(key);
    if (strap) {
        return strap;
    }
    if (strcmp(key, "match.prompt.press") == 0 || strcmp(key, "match.prompt.input") == 0) {
        return prompt_words(strcmp(key, "match.prompt.press") == 0);
    }
    if (strncmp(key, "match.options.", 14) == 0) {
        const char *value = option_value(&match->options, key + 14);
        if (value) {
            return value;
        }
    }
    if (strcmp(key, "match.scenario.mode") == 0) {
        return mode_name(match);
    }
    const char *map = map_name(match, key);
    if (map) {
        return map;
    }
    const char *kind = kind_words(match, key);
    if (kind) {
        return kind;
    }
    if (strcmp(key, "match.scenario.arena.value") == 0) {
        return memchr(match->arena, '\0', sizeof match->arena) ? match->arena : nullptr;
    }
    for (size_t i = 0; i < sizeof match_words / sizeof match_words[0]; i++) {
        if (strcmp(key, match_words[i].key) == 0) {
            return match_words[i].rom_id ? RomText(match_words[i].rom_id) : match_words[i].text;
        }
    }
    return nullptr;
}

/**
 * Finds the box of a picture of the menu camera that stands a model on the left side of a page.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param middle The column of the middle of the picture.
 * @param down How far the picture stands below the page, in cells.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
static int model_picture(float target_w, float target_h, float middle, float down, MwuiRect *out) {
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    /* The camera's picture is 4:3 and as tall as the page. */
    const MwuiCells picture = {middle - 0.5f * (float)PICTURE_W, down, PICTURE_W, MWUI_PAGE_ROWS};
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_console_widen, picture, MWUI_HOLD_LEFT);
    return MOTECH_OK;
}

int UI_MatchHeadPicture(int category, float target_w, float target_h, MwuiRect *out) {
    if (category < 0 || category >= MATCH_CATEGORY_COUNT) {
        return MOTECH_ERR_INVALID;
    }
    return model_picture(target_w, target_h, head_middle(category, window_opens(target_w, target_h)), 0.0f, out);
}

int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera stands a head in the middle of the row of the heads. */
    return model_picture(target_w, target_h, BAY_HEAD_X, (float)BAY_HEAD_Y - ((float)HEAD_Y + 0.5f * (float)HEAD_H), out);
}

int UI_MatchMarkPicture(float target_w, float target_h, MwuiRect *out) {
    return model_picture(target_w, target_h, head_middle(MATCH_CATEGORY_COUNT, window_opens(target_w, target_h)), 0.0f, out);
}

/**
 * Registers one match setup screen and stops the process on a refusal.
 * @param def Screen descriptor.
 */
static void match_register(const UI_ScreenDef *def) {
    int status = UI_ScreenRegister(def);

    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "match screen %d refused with status %d\n", def->owner, status);
        abort();
    }
}

/** Registers scenario, arena, mode, match options and multiplayer screens. */
void UI_ScreensMatch(void) {
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_SCENARIO, .type = &UI_SCREEN_MAP,
                                         .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU,
                                         .name = "Scenario and arena setup", .build = build_scenario, .text = match_text,
                                         .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MODES, .type = &UI_SCREEN_CONSOLE,
                                         .backdrop = UI_BACKDROP_BLACK,
                                         .layer = UI_LAYER_MENU, .name = "Arena modes",
                                         .build = build_modes, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_OPTIONS, .type = &UI_SCREEN_CONSOLE,
                                         .backdrop = UI_BACKDROP_BLACK,
                                         .layer = UI_LAYER_MENU, .name = "Match options",
                                         .build = build_options, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MULTIPLAYER, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer",
                                         .build = build_multiplayer, .text = match_text, .state = &match_state});
}
