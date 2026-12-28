/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scenario, arena, match options, multiplayer and quickmatch setup screens as UI_Scene trees.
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
#include "ui/screens/team_select.h"
#include "ui/ui_assets.h"
#include "ui/ui_screen.h"

static MatchState match_state = {.players = 1};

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
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode multiplayer_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(multiplayer_rows)};

static const MwuiNode players_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode players_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(players_rows)};

static const MwuiNode quickmatch_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_FOUR_BOTS, .text_key = "match.quickmatch.bots4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode quickmatch_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(quickmatch_rows)};

/* ---- scenario and arena, screen 20 ------------------------------------------------------------------------------ */

/** The entries of each category, its Gauntlet included. */
static const int entry_count[MATCH_CATEGORY_COUNT] = {17, 11, 7, 5};
/** The links of one column. The longer chain of the first category turns back up in a second column on its left. */
enum { CHAIN_COLUMN_LINKS = 10, CHAIN_LINKS_MAX = 16, LINK_PARTS = 4, HEAD_PARTS = 9 };
/** The alpha of a chain and of the entry the cursor is on. */
enum { CHAIN_ALPHA = 65, CHAIN_ALPHA_CHOSEN = 250 };
/* The chains and their heads stay with the left console, TREE_SHIFT cells left of where the cartridge hangs them, which
 * leaves 64 pixels of 1920 between the console and the first chain. */
enum { TREE_SHIFT = -8 };
/** The cells from one chain to the next, and the link of the first entry of the last chain before the shift. */
enum { CHAIN_PITCH_X = 34, CHAIN_LAST_X = 133 + CHAIN_PITCH_X * (MATCH_CATEGORY_COUNT - 1) };
/** The width of the picture of the menu camera in cells: it is 4:3 and as tall as the page. */
enum { PICTURE_W = MWUI_PAGE_ROWS * 4 / 3 };
/** The column of the chain of the pack arenas, the fifth column, one pitch past the last of the four, and the width of a
 * chain. */
enum { PACK_CHAIN_X = CHAIN_LAST_X + CHAIN_PITCH_X + TREE_SHIFT, CHAIN_W = 16 };

/** The chrome of the arena and match options pages: the glass, the left console and the narrow bar. */
static const MwuiNode match_left[] = {PAGE_SETUP_LEFT("match.strap.title")};
/* Arena Select's strap is a button, so its words name the input that presses it. */
static const MwuiNode arena_left[] = {PAGE_SETUP_LEFT("match.strap")};
static const MwuiNode match_console[] = {PAGE_SETUP_CONSOLE(match_left)};
static const MwuiNode console_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(match_console)};
/* The arena page builds the same chrome in two parts, so that the bar is drawn over the ghost chains and they tint no pixel of
 * its bevel. */
static const MwuiNode arena_glass[] = {PAGE_SETUP_GLASS, {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(arena_left)}};
static const MwuiNode arena_bar[] = {PAGE_CONSOLE_BAR};

/** The row of the name of the mode, in the black bar over the glass. */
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
/* What the page says under its chains and in the upper bay: how to choose a map, or what a Gauntlet is. */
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
 * Builds the name of the arena, centred under the four chains, the button on the strap, and the mode of the chosen column over
 * the heads, or how many modes a pack arena plays.
 * @return The page that holds them.
 */
static MwuiNode words_around_chains(void) {
    static MwuiNode nodes[3];
    nodes[0] = (MwuiNode)PAGE_WORDS("match.scenario.arena.value", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE,
                                    103 + TREE_SHIFT, 203, 160, 10);
    nodes[0].hold = MWUI_HOLD_LEFT;
    nodes[0].pane = 1;
    nodes[1] = (MwuiNode){.kind = MWUI_BUTTON, .id = MATCH_ROW_CONFIRM, .bare = 1, .strap = 1, .say = MWUI_SAY_STRAP, .hold = MWUI_HOLD_LEFT,
                          .cells = {17, 104, 60, 14}};
    nodes[2] = (MwuiNode)PAGE_WORDS("match.scenario.mode", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 103 + TREE_SHIFT,
                                    MODE_NAME_Y, 160, 10);
    nodes[2].hold = MWUI_HOLD_LEFT;
    nodes[2].pane = 1;
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
}

/**
 * Places the link of an entry.
 * @param category The category.
 * @param entry The entry, 1 or more.
 * @return The box of the link in cells.
 */
static MwuiCells link_cells(int category, int entry) {
    const float x = (float)(133 + CHAIN_PITCH_X * category) + TREE_SHIFT;
    const int link = entry - 1;
    if (link < CHAIN_COLUMN_LINKS) {
        return (MwuiCells){x, (float)(58 + 14 * link), 16, 12};
    }
    return (MwuiCells){x - 18, (float)(184 - 14 * (link - CHAIN_COLUMN_LINKS)), 16, 12};
}

/**
 * Builds one picture of a chain.
 * @param key The picture.
 * @param cells Its box.
 * @param alpha The draw alpha.
 * @return The node.
 */
static MwuiNode chain_picture(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells};
}

/**
 * Builds the two halves of a chain link.
 * @param out Receives the two nodes.
 * @param x The left edge of the link in cells.
 * @param y The top of the link in cells.
 * @param alpha The draw alpha.
 * @return The number of nodes built.
 */
static int link_halves(MwuiNode *out, float x, float y, int alpha) {
    out[0] = chain_picture(UI_ART_LINK_LEFT, (MwuiCells){x, y, 7, 12}, alpha);
    out[1] = chain_picture(UI_ART_LINK_RIGHT, (MwuiCells){x + 9, y, 7, 12}, alpha);
    return 2;
}

/**
 * Builds the page of a live chain, which stays with the left console. Its nodes are on the glass: hidden while the doors
 * move, though held to their side.
 * @param nodes The nodes of the chain.
 * @param count The number of nodes.
 * @return The page that holds them.
 */
static MwuiNode live_chain(MwuiNode *nodes, int count) {
    for (int i = 0; i < count; i++) {
        nodes[i].pane = 1;
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/**
 * Builds the row of a Gauntlet, which the game draws a head on, and the chain below it. The chosen Gauntlet wears a mark in
 * each corner. Every entry is a row of its own, so the four directions walk the chains as they hang.
 * @param category The category.
 * @param chosen The row of the entry the match is set to.
 * @return The page that holds them.
 */
static MwuiNode chain_page(int category, int chosen) {
    static MwuiNode nodes[MATCH_CATEGORY_COUNT][HEAD_PARTS + CHAIN_LINKS_MAX * LINK_PARTS];
    MwuiNode *out = nodes[category];
    int count = 0;
    const int first = MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE;
    const float head = (float)(124 + CHAIN_PITCH_X * category) + TREE_SHIFT;
    /* The two strokes of each corner, from the corner of the head's box. */
    static const MwuiCells marks[HEAD_PARTS - 1] = {{0, 0, 1, 5},   {1, 0, 4, 1},   {33, 0, 1, 5},  {29, 0, 4, 1},
                                                    {0, 30, 1, 5},  {1, 34, 4, 1},  {33, 29, 1, 5}, {30, 34, 4, 1}};

    out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = first, .bare = 1, .cells = {head, 21, 34, 35}};
    for (int i = 0; chosen == first && i < HEAD_PARTS - 1; i++) {
        out[count++] = chain_picture(UI_ART_LINK_BAR, (MwuiCells){head + marks[i].x, 21 + marks[i].y, marks[i].w, marks[i].h},
                                     CHAIN_ALPHA_CHOSEN);
    }
    for (int entry = 1; entry < entry_count[category]; entry++) {
        const MwuiCells at = link_cells(category, entry);
        const int alpha = chosen == first + entry ? CHAIN_ALPHA_CHOSEN : CHAIN_ALPHA;
        out[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = first + entry, .bare = 1, .cells = at};
        if (entry == CHAIN_COLUMN_LINKS + 1) { /* the bar that turns into the second column */
            out[count++] = chain_picture(UI_ART_LINK_BAR, (MwuiCells){at.x + 15, at.y + 4, 3, 3}, CHAIN_ALPHA);
        } else { /* the upright to the entry before it: above a link that hangs, below one that climbs */
            const float y = entry > CHAIN_COLUMN_LINKS ? at.y + 10 : at.y - 4;
            out[count++] = chain_picture(UI_ART_LINK_UPRIGHT, (MwuiCells){at.x + 6, y, 3, 6}, CHAIN_ALPHA);
        }
        count += link_halves(&out[count], at.x, at.y, alpha);
    }
    return live_chain(out, count);
}

/** The links of a ghost chain, the column of its box and the nodes of one: two halves a link and an upright between two. */
enum { GHOST_LINKS = CHAIN_COLUMN_LINKS, GHOST_NODES = GHOST_LINKS * 3 - 1 };

/**
 * Makes a node of a ghost chain show only while its whole chain has room in the window.
 * @param node The node.
 * @param x The column of the chain.
 */
static void ghost_part(MwuiNode *node, float x) {
    node->spare = 1;
    node->pane = 1;
    node->reach = x + CHAIN_W - node->cells.x - node->cells.w;
}

/**
 * Gives the column of a ghost chain, which stands past the chain of the pack arenas while there is one.
 * @param column The ghost chain, 0 for the one next to the live chains.
 * @return Its left edge in cells.
 */
static float ghost_x(int column) {
    const int past = column + 1 + (match_state.packs > 0 ? 1 : 0);
    return (float)(CHAIN_LAST_X + CHAIN_PITCH_X * past) + TREE_SHIFT;
}

/**
 * Builds the ghost chains that carry the four on toward the right edge, from the pictures of a live chain with no head and no
 * upright above the first link. A window gets those it has room for, each whole. With no pack arena a veiled totem stands
 * over each of the first ones, drawn after the chains and under the turning heads and the bar.
 * @return The page that holds them.
 */
static MwuiNode ghost_page(void) {
    static MwuiNode nodes[PAGE_GHOSTS * GHOST_NODES + PAGE_TOTEMS];
    int count = 0;
    for (int column = 0; column < PAGE_GHOSTS; column++) {
        const float x = ghost_x(column);
        const int alpha = PageGhostAlpha(column, CHAIN_ALPHA);
        for (int link = 0; link < GHOST_LINKS; link++) {
            const float y = (float)(58 + 14 * link);
            const int first = count;
            if (link > 0) {
                nodes[count++] = chain_picture(UI_ART_LINK_UPRIGHT, (MwuiCells){x + 6, y - 4, 3, 6}, alpha);
            }
            count += link_halves(&nodes[count], x, y, alpha);
            for (int i = first; i < count; i++) {
                ghost_part(&nodes[i], x);
            }
        }
    }
    for (int column = 0; match_state.packs == 0 && column < PAGE_TOTEMS; column++) {
        const float x = ghost_x(column);
        const MwuiCells at = {x + (CHAIN_W - k_page_totem_side) * 0.5f, k_page_totem_top, k_page_totem_side,
                              k_page_totem_side};
        nodes[count] = chain_picture(UI_ASSETS_TOTEM_KEY, at, k_page_totem_alpha[column]);
        ghost_part(&nodes[count++], x);
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/** The links the chain of the pack arenas shows at once. */
enum { PACK_CHAIN_LINKS = 10 };

/**
 * Builds the chain of the pack arenas under the question mark, which the game draws over it. It shows ten links around the
 * chosen one, so the arena before and after it is always a row.
 * @param chosen The row of the entry the match is set to.
 * @return The page that holds it.
 */
static MwuiNode pack_page(int chosen) {
    static MwuiNode nodes[PACK_CHAIN_LINKS * LINK_PARTS];
    const int most = match_state.packs > PACK_CHAIN_LINKS ? match_state.packs - PACK_CHAIN_LINKS : 0;
    const int around = chosen >= MATCH_ROW_PACK ? chosen - MATCH_ROW_PACK - PACK_CHAIN_LINKS / 2 : 0;
    int first = 0;
    if (around >= 0)
        first = around > most ? most : around;
    int count = 0;

    for (int i = 0; i < PACK_CHAIN_LINKS && first + i < match_state.packs; i++) {
        const MwuiCells at = {PACK_CHAIN_X, (float)(58 + 14 * i), 16, 12};
        const int row = MATCH_ROW_PACK + first + i;
        const int alpha = chosen == row ? CHAIN_ALPHA_CHOSEN : CHAIN_ALPHA;
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = row, .bare = 1, .cells = at};
        /* The one above the first link is the post the question mark stands on. */
        nodes[count++] = chain_picture(UI_ART_LINK_UPRIGHT, (MwuiCells){at.x + 6, at.y - 4, 3, 6}, CHAIN_ALPHA);
        count += link_halves(&nodes[count], at.x, at.y, alpha);
    }
    return live_chain(nodes, count);
}

/* ---- match options, screen 21 ----------------------------------------------------------------------------------- */

/** A row of the options page is the box that takes the cursor. Its words carry the id of the row and light up with it. */
#define OPTION_ROW(row, y) {.kind = MWUI_CHOICE, .id = (row), .bare = 1, .cells = {93, (y), 180, 12}}
#define OPTION_BUTTON(row, y) {.kind = MWUI_BUTTON, .id = (row), .bare = 1, .cells = {93, (y), 180, 12}}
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

/* The build switches off the limits the match type does not use: the cursor skips them and they look as the others do. The
 * limits come first, in MatchLimit order. */
static const MwuiNode options_rows[] = {
    OPTION_ROW(MATCH_ROW_LIMIT + MATCH_LIMIT_FRAG, 43),
    OPTION_ROW(MATCH_ROW_LIMIT + MATCH_LIMIT_TIME, 58),
    OPTION_ROW(MATCH_ROW_LIMIT + MATCH_LIMIT_TAG, 73),
    OPTION_ROW(MATCH_ROW_LIMIT + MATCH_LIMIT_FLAG, 88),
    OPTION_ROW(MATCH_ROW_KILL_FRIEND, 103),
    OPTION_ROW(MATCH_ROW_BOTS, 117),
    OPTION_ROW(MATCH_ROW_BOT_SKILL, 131),
    OPTION_BUTTON(MATCH_ROW_BOT_CONFIG, 146),
    OPTION_BUTTON(MATCH_ROW_START, 170),
    OPTION_BUTTON(MATCH_ROW_BACK, 182),
};

/* The four limits of the cartridge, and what stands in their slots for a mode past its four. */
static const MwuiNode options_limits[] = {
    OPTION_LIMIT(MATCH_LIMIT_FRAG, 121, 43, "match.options.frag", "match.options.value.0", "match.options.frags"),
    OPTION_LIMIT(MATCH_LIMIT_TIME, 123, 58, "match.options.time", "match.options.value.1", "match.options.min"),
    OPTION_LIMIT(MATCH_LIMIT_TAG, 128, 73, "match.options.tag", "match.options.value.2", "match.options.tags"),
    OPTION_LIMIT(MATCH_LIMIT_FLAG, 121, 88, "match.options.flag", "match.options.value.3", "match.options.flags"),
};
static const MwuiNode options_rules[MATCH_LIMIT_COUNT][2] = {
    OPTION_RULE(0, 43, "match.options.rule.0", "match.options.set.0"),
    OPTION_RULE(1, 58, "match.options.rule.1", "match.options.set.1"),
    OPTION_RULE(2, 73, "match.options.rule.2", "match.options.set.2"),
    OPTION_RULE(3, 88, "match.options.rule.3", "match.options.set.3"),
};

/* The titles of the modes are too wide for the menu font on a 4:3 screen, where the glass ends at cell 277. */
static const MwuiNode options_mode[] = {
    OPTION_WORDS(MATCH_ROW_MODE, "=GAME MODE", MWUI_ALIGN_RIGHT, 99, 28, 82),
    {.kind = MWUI_LABEL, .id = MATCH_ROW_MODE, .text_key = "match.options.mode", .bare = 1, .thin = 1,
     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .cells = {186.25f, 28, 84.5f, 12}},
    /* The arrows last: a mode that stands alone has none. */
    OPTION_ARROW(MATCH_ROW_MODE, MATCH_ROW_MODE, UI_ART_ARROW_LEFT, 182.75f, 28),
    OPTION_ARROW(MATCH_ROW_MODE, 0, UI_ART_ARROW_RIGHT, 270.75f, 28),
};
static const MwuiNode options_teams[] = {
    OPTION_WORDS(MATCH_ROW_TEAMS, "=TEAMS:", MWUI_ALIGN_RIGHT, 103, 88, 82),
    OPTION_WORDS(MATCH_ROW_TEAMS, "match.options.teams", MWUI_ALIGN_CENTRE, 194, 88, 22),
    OPTION_ARROW(MATCH_ROW_TEAMS, MATCH_ROW_TEAMS, UI_ART_ARROW_LEFT, 189, 88),
    OPTION_ARROW(MATCH_ROW_TEAMS, 0, UI_ART_ARROW_RIGHT, 217, 88),
};
static const MwuiNode options_mode_row = OPTION_ROW(MATCH_ROW_MODE, 28);
static const MwuiNode options_team_row = OPTION_ROW(MATCH_ROW_TEAMS, 88);

static const MwuiNode options_words[] = {
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend", MWUI_ALIGN_LEFT, 121, 103, 68),
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend.value", MWUI_ALIGN_RIGHT, 195, 103, 22),
    OPTION_WORDS(MATCH_ROW_BOTS, "match.options.bots", MWUI_ALIGN_LEFT, 151, 117, 39),
    OPTION_WORDS(MATCH_ROW_BOTS, "match.options.bots.value", MWUI_ALIGN_RIGHT, 190, 117, 22),
    OPTION_WORDS(MATCH_ROW_BOT_SKILL, "match.options.skill", MWUI_ALIGN_LEFT, 126, 131, 64),
    OPTION_WORDS(MATCH_ROW_BOT_SKILL, "match.options.skill.value", MWUI_ALIGN_LEFT, 194, 131, 60),
    OPTION_WORDS(MATCH_ROW_BOT_CONFIG, "match.options.config", MWUI_ALIGN_LEFT, 127, 146, 117),
    OPTION_WORDS(MATCH_ROW_START, "match.options.start", MWUI_ALIGN_LEFT, 151, 171, 71),
    {.kind = MWUI_LABEL, .id = MATCH_ROW_BACK, .text_key = "match.back", .bare = 1, .thin = 1,
     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT, .cells = {166, 182, 38, 12}},
};

/**
 * Tells whether the match is set to a Gauntlet, entry 0 of a category.
 * @return 1 for a Gauntlet, 0 for one arena.
 */
static int is_gauntlet(void) {
    return match_state.selection == 0;
}

/**
 * Tells whether the state names an entry the chains hang, and says what is wrong when it does not.
 * @return true for a known category and an entry of it.
 */
static bool selection_valid(void) {
    const bool pack = match_state.category == MATCH_CATEGORY_PACK;
    if (pack ? match_state.selection < 1 || match_state.selection > match_state.packs
             : match_state.category < 0 || match_state.category >= MATCH_CATEGORY_COUNT || match_state.selection < 0 ||
                   match_state.selection >= entry_count[match_state.category]) {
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
 * Builds the multiplayer player count screen tree.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open
 * starts on 1 player.
 * @return The tree root.
 */
static const MwuiNode *build_players(void *state, int *focus_id) {
    (void)state;
    const int kept = *focus_id;
    *focus_id = MATCH_ROW_PLAYERS_1;
    for (int i = 0; i < players_root.child_count; i++) {
        if (players_rows[i].id == kept) {
            *focus_id = kept;
        }
    }
    return &players_root;
}

/**
 * Builds the quickmatch player count screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_quickmatch(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_HUMANS_1;
    return &quickmatch_root;
}

/**
 * Builds the scenario and arena screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_scenario(void *state, int *focus_id) {
    (void)state;
    if (Setup_Prepare() != MOTECH_OK || !selection_valid()) {
        return nullptr;
    }
    static MwuiNode pages[MATCH_CATEGORY_COUNT + 7];
    static MwuiNode root;
    const int chosen = match_state.category == MATCH_CATEGORY_PACK
                           ? MATCH_ROW_PACK + match_state.selection - 1
                           : MATCH_ROW_ENTRY + match_state.category * MATCH_ENTRY_STRIDE + match_state.selection;
    if (*focus_id == 0) {
        *focus_id = chosen;
    }
    int count = 0;
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(arena_glass)};
    pages[count++] = bay_page();
    pages[count++] = ghost_page();
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(arena_bar)};
    for (int i = 0; i < MATCH_CATEGORY_COUNT; i++) {
        pages[count++] = chain_page(i, chosen);
    }
    if (match_state.packs > 0) {
        pages[count++] = pack_page(chosen);
    }
    pages[count++] = words_pages[is_gauntlet()];
    pages[count++] = words_around_chains();
    root = (MwuiNode)PAGE_SETUP_ROOT(.children = pages, .child_count = count);
    return &root;
}

/* ---- the mode page of a pack arena, screen 20048 ------------------------------------------------------------------ */

/** The row of the first mode and the way to the next one. */
enum { KIND_FIRST_Y = 32, KIND_PITCH_Y = 14 };

/* The words over the rows, the arena under them and the way back. */
static const MwuiNode modes_words[] = {
    PAGE_WORDS("=CHOOSE A GAME MODE", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 93, MODE_NAME_Y, 180, 10),
    PAGE_WORDS("match.scenario.arena.value", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 93, 203, 180, 10),
    OPTION_BUTTON(MATCH_ROW_BACK, 182),
    {.kind = MWUI_LABEL, .id = MATCH_ROW_BACK, .text_key = "match.back", .bare = 1, .thin = 1,
     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .cells = {93, 182, 180, 12}},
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
                                        "match.kind.5", "match.kind.6", "match.kind.7", "match.kind.8", "match.kind.9"};
    static_assert(sizeof names / sizeof names[0] == MATCH_KIND_ROWS, "each row has a name");
    static_assert(KIND_FIRST_Y + KIND_PITCH_Y * MATCH_KIND_ROWS <= 182, "the last row stands over GO BACK");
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
        const float y = (float)(KIND_FIRST_Y + KIND_PITCH_Y * i);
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

/** The nodes of a table, and the most rows and words the options page has. */
#define NODES_OF(table) ((int)(sizeof(table) / sizeof(table)[0]))
enum {
    OPTION_ROWS_MOST = NODES_OF(options_rows) + 1,
    OPTION_WORDS_MOST = NODES_OF(options_limits) + NODES_OF(options_mode) + NODES_OF(options_teams) + NODES_OF(options_words) +
                        TEAM_SELECT_OPTION_SWATCHES + 1
};

/**
 * Adds nodes to a list.
 * @param list The list, with room for them.
 * @param count The nodes it holds, which grows.
 * @param nodes The nodes to add.
 * @param more How many.
 */
static void add_nodes(MwuiNode *list, int *count, const MwuiNode *nodes, int more) {
    memcpy(&list[*count], nodes, (size_t)more * sizeof *nodes);
    *count += more;
}

/**
 * Builds the rows the cursor goes to. TEAMS stands in the last limit slot, which no mode with teams fills with a rule.
 * @param options What the page shows.
 * @return The page that holds them.
 */
static MwuiNode option_rows(const MatchOptions *options) {
    static MwuiNode rows[OPTION_ROWS_MOST];
    int count = 0;
    add_nodes(rows, &count, options_rows, NODES_OF(options_rows));
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        rows[i].disabled = options->limit_off[i];
    }
    for (int i = 0; i < count; i++) {
        if (rows[i].id == MATCH_ROW_KILL_FRIEND) {
            rows[i].disabled = options->friend_off;
        } else if (rows[i].id == MATCH_ROW_START && options->one_holds_all) {
            rows[i].say = MWUI_SAY_REFUSAL;
        }
    }
    if (options->team_row) {
        rows[MATCH_LIMIT_FLAG] = options_team_row;
        rows[MATCH_LIMIT_FLAG].say = MWUI_SAY_PRESS; /* a press opens the TEAMS page */
    }
    if (options->mode) {
        rows[count] = options_mode_row;
        rows[count++].disabled = options->modes < 2;
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = rows, .child_count = count};
}

/**
 * Builds the words of the rows: the mode, its rules or the limits of the cartridge, the teams with their swatches, and the
 * notice over a dim START GAME while one team holds everyone.
 * @param options What the page shows.
 * @return The page that holds them.
 */
static MwuiNode option_words(const MatchOptions *options) {
    static MwuiNode words[OPTION_WORDS_MOST];
    int count = 0;
    bool ruled = false;

    if (options->mode) {
        add_nodes(words, &count, options_mode, NODES_OF(options_mode) - (options->modes < 2 ? 2 : 0));
    }
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        if (options->rule[i]) {
            add_nodes(words, &count, options_rules[i], NODES_OF(options_rules[i]));
            ruled = true;
        }
    }
    if (!ruled) {
        /* Capture the Flag, the one type with a flag limit, shows no tag limit. */
        const bool flags = !options->limit_off[MATCH_LIMIT_FLAG];
        for (int i = 0; i < NODES_OF(options_limits); i++) {
            if (!flags || options_limits[i].id != MATCH_ROW_LIMIT + MATCH_LIMIT_TAG) {
                add_nodes(words, &count, &options_limits[i], 1);
            }
        }
    }
    if (options->team_row) {
        MwuiNode swatches[TEAM_SELECT_OPTION_SWATCHES];
        add_nodes(words, &count, options_teams, NODES_OF(options_teams));
        add_nodes(words, &count, swatches, TeamSelect_OptionSwatches(swatches, options->teams));
    }
    for (int i = 0; i < NODES_OF(options_words); i++) {
        MwuiNode *node = &words[count];
        add_nodes(words, &count, &options_words[i], 1);
        if (node->id == MATCH_ROW_KILL_FRIEND) {
            node->disabled = options->friend_off;
        } else if (node->id == MATCH_ROW_START && options->one_holds_all) {
            node->alpha = TEAM_SELECT_REFUSED_ALPHA;
        }
    }
    if (options->one_holds_all) {
        words[count++] = TEAM_SELECT_OPTION_NOTICE;
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = words, .child_count = count};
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
    pages[2] = option_rows(&match->options);
    pages[3] = option_words(&match->options);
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
    /* Port literals below: the cartridge has no Create Match, Quickmatch or bots only string. */
    /* Create Match row of the multiplayer menu. */
    {"match.multiplayer.versus", 0, "Create Match"},
    /* Quickmatch row of the multiplayer menu. */
    {"match.multiplayer.quickmatch", 0, "Quickmatch"},
    {"match.players.row", ROM_TEXT_PLAYERS_EQ, nullptr},
    {"match.quickmatch.humans1", ROM_TEXT_PLAYER_1, nullptr},
    {"match.quickmatch.humans2", ROM_TEXT_PLAYER_2, nullptr},
    {"match.quickmatch.humans3", ROM_TEXT_PLAYER_3, nullptr},
    {"match.quickmatch.humans4", ROM_TEXT_PLAYER_4, nullptr},
    /* Last row of the Quickmatch player count. */
    {"match.quickmatch.bots4", 0, "Four Bots"},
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
    {"match.options.bots", ROM_TEXT_BOTS, nullptr},
    {"match.options.skill", ROM_TEXT_BOT_SKILL, nullptr},
    {"match.options.config", ROM_TEXT_BOT_CONFIGURATION, nullptr},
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
 * Answers the mode over the heads of the arena page: that of the chosen column, or how many a pack arena plays.
 * @param match The state.
 * @return The words, or nullptr for a category with no mode.
 */
static const char *mode_over_chains(const MatchState *match) {
    static const char *const columns[MATCH_CATEGORY_COUNT] = {"mode_blood_lust", "mode_team_blood_lust", "mode_frag_tag",
                                                              "mode_capture_the_flag"};
    static char count[32];
    if (match->category == MATCH_CATEGORY_PACK) {
        const int length = snprintf(count, sizeof count, "%d GAME MODE%s", match->kind_count, match->kind_count == 1 ? "" : "S");
        const bool whole = length > 0 && (size_t)length < sizeof count;
        return whole && match->kind_count > 0 ? count : nullptr;
    }
    return match->category >= 0 && match->category < MATCH_CATEGORY_COUNT ? ModeWords(columns[match->category]) : nullptr;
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
    const int digit = key[11] - '0', place = name ? digit : match->kind_chosen;
    const bool one_digit = digit >= 0 && digit <= 9;
    if (!one_digit || key[12] != '\0') {
        return nullptr;
    }
    if (place < 0 || place >= match->kind_count) {
        return nullptr;
    }
    return name ? ModeWords(match->kind[place].title) : ModeGoal(match->kind[place].title, digit);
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
 * @param options The rules and bots.
 * @param key The text key after "match.options.".
 * @return The words, or nullptr for a key that names no value or a value out of range.
 */
static const char *option_value(const MatchOptions *options, const char *key) {
    static const int skills[MATCH_SKILL_COUNT] = {ROM_TEXT_NOVICE, ROM_TEXT_EASY, ROM_TEXT_NORMAL, ROM_TEXT_VETERAN,
                                                  ROM_TEXT_EXPERT};
    /* Room for any int with its sign, so a number is never cut. */
    static char limits[MATCH_LIMIT_COUNT][12];
    static char bots[12];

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
    if (strcmp(key, "mode") == 0) {
        return ModeWords(options->mode);
    }
    if (strcmp(key, "teams") == 0) {
        return TeamSelect_OptionValue(options->teams);
    }
    if (strcmp(key, "friend.value") == 0) {
        return RomText(options->kill_friend ? ROM_TEXT_YES : ROM_TEXT_NO);
    }
    if (strcmp(key, "bots.value") == 0) {
        (void)snprintf(bots, sizeof bots, "%d", options->bots);
        return bots;
    }
    if (strcmp(key, "skill.value") == 0 && options->skill >= 0 && options->skill < MATCH_SKILL_COUNT) {
        return RomText(skills[options->skill]);
    }
    return nullptr;
}

/**
 * Answers the words of a strap: with the keycap of the input that presses it on Arena Select, or alone.
 * @param key The text key.
 * @return The words, or nullptr for another key or a keycap that does not read.
 */
static const char *strap_words(const char *key) {
    if (strcmp(key, "match.strap") == 0) {
        static char strap[PROMPT_LINE_BYTES];
        return prompt_strap(RomText(ROM_TEXT_OPTIONS), strap, sizeof strap) == MOTECH_OK ? strap : nullptr;
    }
    if (strcmp(key, "match.strap.title") == 0) {
        return RomText(ROM_TEXT_OPTIONS);
    }
    return nullptr;
}

/**
 * Answers the words of every match setup screen, formatting the live counts into fixed buffers.
 * @param state The MatchState of the screens.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no screen of this slice names.
 */
static const char *match_text(void *state, const char *key) {
    static char players[16];
    const MatchState *match = state;

    if (!key) {
        return nullptr;
    }
    const char *strap = strap_words(key);
    if (strap) {
        return strap;
    }
    if (strcmp(key, "match.players.value") == 0) {
        (void)snprintf(players, sizeof players, "%d", match->players);
        return players;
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
        return mode_over_chains(match);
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
 * Finds the box of a picture of the menu camera that stands a model over a column of the arena page.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param x The left of the picture in cells.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
static int column_picture(float target_w, float target_h, float x, MwuiRect *out) {
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    /* The camera's picture is 4:3 and as tall as the page, so it is 12 cells wider than the grid. */
    const MwuiCells picture = {x, 0, PICTURE_W, MWUI_PAGE_ROWS};
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_console_widen, picture, MWUI_HOLD_LEFT);
    return MOTECH_OK;
}

int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out) {
    return column_picture(target_w, target_h, -6 + TREE_SHIFT, out);
}

int UI_MatchMarkPicture(float target_w, float target_h, MwuiRect *out) {
    /* The middle of the picture is the middle of the chain. */
    return column_picture(target_w, target_h, PACK_CHAIN_X + (CHAIN_W - PICTURE_W) / 2, out);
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

/** Registers scenario, arena, mode, match options, multiplayer and quickmatch setup screens. */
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
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_PLAYERS, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer player count",
                                         .build = build_players, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MULTIPLAYER, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer",
                                         .build = build_multiplayer, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_QUICKMATCH, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Quickmatch player count",
                                         .build = build_quickmatch, .text = match_text, .state = &match_state});
}
