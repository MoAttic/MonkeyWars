/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scenario, arena, match options, multiplayer and quickmatch setup screens as UI_Scene trees.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match_ids.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

static MatchState match_state = {.players = 1};

static int s_overlay_active;
static int s_overlay_tick;
static int s_overlay_winner = -1;
static char s_overlay_name[MATCH_RESULTS_NAME_CAPACITY];

static const MwuiNode *build_results_overlay(void);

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

/** The chrome of the arena and match options pages: the glass, the left console and the narrow bar. */
static const MwuiNode match_console[] = {
    PAGE_SCREEN_GLASS(90, 187),
    PAGE_BAY_GLASS(18, 15, 66, 80),
    PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217),
    PAGE_PICTURE(UI_ART_CONSOLE_BAR, 264, 5, 26, 209),
    PAGE_WORDS("match.strap", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 17, 108, 33, 9),
};
static const MwuiNode console_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(match_console)};

/* The lower bay is a window on the arena, or for a Gauntlet, which has no one arena, glass with the head of its category in
 * front of it. The game draws both. */
static const MwuiNode bay_arena[] = {
    {.kind = MWUI_VIEWPORT, .id = MATCH_VIEW_ARENA, .window = 1, .cells = {18, 128, 66, 79}},
};
static const MwuiNode bay_gauntlet[] = {PAGE_BAY_GLASS(18, 128, 66, 79)};
static const MwuiNode bay_pages[2] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(bay_arena)},
                                      {.kind = MWUI_PAGE, MWUI_CHILDREN(bay_gauntlet)}};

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
static const MwuiNode words_pages[2] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(words_arena)},
                                        {.kind = MWUI_PAGE, MWUI_CHILDREN(words_gauntlet)}};
static const MwuiNode scenario_words[] = {
    PAGE_WORDS("match.scenario.arena.value", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 107, 203, 160, 10),
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_CONFIRM, .bare = 1, .cells = {17, 104, 60, 14}},
};

/**
 * Places the link of an entry.
 * @param category The category.
 * @param entry The entry, 1 or more.
 * @return The box of the link in cells.
 */
static MwuiCells link_cells(int category, int entry) {
    const float x = (float)(133 + 34 * category);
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
    const float head = (float)(124 + 34 * category);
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
        out[count++] = chain_picture(UI_ART_LINK_LEFT, (MwuiCells){at.x, at.y, 7, 12}, alpha);
        out[count++] = chain_picture(UI_ART_LINK_RIGHT, (MwuiCells){at.x + 9, at.y, 7, 12}, alpha);
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = out, .child_count = count};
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

/* The build switches off the limits the match type does not use: the cursor skips them and they look as the others do. The
 * limits come first, in MatchLimit order. */
static MwuiNode options_rows[] = {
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

static const MwuiNode options_words[] = {
    OPTION_LIMIT(MATCH_LIMIT_FRAG, 121, 43, "match.options.frag", "match.options.value.0", "match.options.frags"),
    OPTION_LIMIT(MATCH_LIMIT_TIME, 123, 58, "match.options.time", "match.options.value.1", "match.options.min"),
    OPTION_LIMIT(MATCH_LIMIT_TAG, 128, 73, "match.options.tag", "match.options.value.2", "match.options.tags"),
    OPTION_LIMIT(MATCH_LIMIT_FLAG, 121, 88, "match.options.flag", "match.options.value.3", "match.options.flags"),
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
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_players(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_PLAYERS_1;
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
    if (Setup_Prepare() != MOTECH_OK) {
        return nullptr;
    }
    if (s_overlay_active) {
        *focus_id = MATCH_ROW_RESULTS_QUIT;
        return build_results_overlay();
    }
    static MwuiNode pages[MATCH_CATEGORY_COUNT + 4];
    static MwuiNode root;
    const int chosen = MATCH_ROW_ENTRY + match_state.category * MATCH_ENTRY_STRIDE + match_state.selection;
    if (*focus_id == 0) {
        *focus_id = chosen;
    }
    for (int i = 0; i < MATCH_CATEGORY_COUNT; i++) {
        pages[2 + i] = chain_page(i, chosen);
    }
    pages[0] = console_page;
    pages[1] = bay_pages[is_gauntlet()];
    pages[MATCH_CATEGORY_COUNT + 2] = words_pages[is_gauntlet()];
    pages[MATCH_CATEGORY_COUNT + 3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(scenario_words)};
    root = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(pages)};
    return &root;
}

/**
 * Builds the match options screen tree.
 * @param state The MatchState of the screens.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on START GAME.
 * @return The tree root.
 */
static const MwuiNode *build_options(void *state, int *focus_id) {
    const MatchState *match = state;
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        options_rows[i].disabled = match->options.limit_off[i];
    }
    static MwuiNode pages[4];
    static MwuiNode root;
    if (*focus_id == 0) {
        *focus_id = MATCH_ROW_START;
    }
    pages[0] = console_page;
    pages[1] = bay_pages[is_gauntlet()];
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(options_rows)};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(options_words)};
    root = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(pages)};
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
    {"match.players.row", ROM_TEXT_PLAYERS_EQ, nullptr},
    {"match.quickmatch.humans1", ROM_TEXT_PLAYER_1, nullptr},
    {"match.quickmatch.humans2", ROM_TEXT_PLAYER_2, nullptr},
    {"match.quickmatch.humans3", ROM_TEXT_PLAYER_3, nullptr},
    {"match.quickmatch.humans4", ROM_TEXT_PLAYER_4, nullptr},
    {"match.strap", ROM_TEXT_OPTIONS, nullptr},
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
    {"match.results.tie", 0, "TIE"},
    {"match.results.quit", ROM_TEXT_QUIT_GAME, nullptr},
};

int Match_BannerAlpha(int tick) {
    if (tick < MATCH_RESULTS_BANNER_FRAME) {
        return 0;
    }
    if (tick <= MATCH_RESULTS_FADE_FRAME) {
        return 255;
    }
    const int alpha = 255 - MATCH_RESULTS_FADE_STEP * (tick - MATCH_RESULTS_FADE_FRAME);
    return alpha > 0 ? alpha : 0;
}

void Match_ResultsOverlayBegin(int winner, const char *name) {
    s_overlay_active = 1;
    s_overlay_tick = 0;
    s_overlay_winner = winner;
    s_overlay_name[0] = '\0';
    if (winner >= 0 && name) {
        snprintf(s_overlay_name, sizeof s_overlay_name, "%s", name);
    }
}

void Match_ResultsOverlayEnd(void) {
    s_overlay_active = 0;
    s_overlay_tick = 0;
    s_overlay_winner = -1;
}

int Match_ResultsOverlayActive(void) {
    return s_overlay_active;
}

int Match_ResultsOverlayStep(void) {
    int steps = 0;

    if (!s_overlay_active) {
        return 0;
    }
    s_overlay_tick++;
    if (s_overlay_winner >= 0 && s_overlay_tick == MATCH_RESULTS_BANNER_FRAME) {
        steps |= MATCH_RESULTS_STEP_VOICE | MATCH_RESULTS_STEP_REFRESH;
    }
    if (s_overlay_winner >= 0 && s_overlay_tick > MATCH_RESULTS_FADE_FRAME && Match_BannerAlpha(s_overlay_tick) == 0 &&
        Match_BannerAlpha(s_overlay_tick - 1) > 0) {
        steps |= MATCH_RESULTS_STEP_REFRESH;
    }
    return steps;
}

int Match_ResultsOverlayBannerAlpha(void) {
    return s_overlay_winner >= 0 ? Match_BannerAlpha(s_overlay_tick) : 0;
}

/**
 * Builds the screen 20 results overlay: four character model panels, the tie label or the winner banner, and QUIT GAME.
 * The banner exists from its first frame until its alpha reaches 0, and the tie label while no winner is set.
 * @return The root of the overlay tree.
 */
static const MwuiNode *build_results_overlay(void) {
    static MwuiNode panels[MATCH_RESULTS_PANELS];
    static MwuiNode children[3];
    static MwuiNode quit_row = {.kind = MWUI_BUTTON, .id = MATCH_ROW_RESULTS_QUIT, .text_key = "match.results.quit"};
    static MwuiNode root;
    int count = 0;

    for (int i = 0; i < MATCH_RESULTS_PANELS; i++) {
        panels[i] = (MwuiNode){.kind = MWUI_VIEWPORT, .id = MATCH_VIEW_RESULTS_1 + i, .weight = 1.0f, .stretch = 1,
                                .alpha = MATCH_RESULTS_PANEL_ALPHA};
    }
    children[count++] = (MwuiNode){.kind = MWUI_HBOX, .weight = 1.0f, MWUI_CHILDREN(panels)};
    if (s_overlay_winner < 0) {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "match.results.tie"};
    } else if (Match_ResultsOverlayBannerAlpha() > 0) {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "match.results.banner",
                                         .alpha = Match_ResultsOverlayBannerAlpha()};
    }
    children[count++] = quit_row;
    root = (MwuiNode){.kind = MWUI_VBOX, .children = children, .child_count = count};
    return &root;
}

/**
 * Writes the prompt of the arena page over its two lines: PRESS with the keycap Player 1 confirms with, then the noun of
 * that input. With no key bound the first line says so and the second is empty.
 * @param first True for the first line.
 * @return The words, or nullptr when the input of Player 1 does not read.
 */
static const char *prompt_words(bool first) {
    static char press[PROMPT_LINE_BYTES + 8], noun[PROMPT_LINE_BYTES];
    char input[PROMPT_LINE_BYTES];
    const int status = prompt_confirm_input(input, sizeof input);

    if (status == MOTECH_ERR_NOT_FOUND) {
        snprintf(press, sizeof press, "%s", input);
        return first ? press : "";
    }
    const char *mark = strrchr(input, MWUI_CAP_MARK[0]);
    if (status != MOTECH_OK || !mark) {
        return nullptr;
    }
    snprintf(press, sizeof press, "PRESS %.*s", (int)(mark - input) + 1, input);
    snprintf(noun, sizeof noun, "%s", mark + 1 + strspn(mark + 1, " "));
    return first ? press : noun;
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
    static char limits[MATCH_LIMIT_COUNT][8];
    static char bots[8];

    if (strncmp(key, "value.", 6) == 0) {
        const int limit = key[6] - '0';
        if (limit < 0 || limit >= MATCH_LIMIT_COUNT || key[7] != '\0') {
            return nullptr;
        }
        snprintf(limits[limit], sizeof limits[limit], "%d", options->limit[limit]);
        return limits[limit];
    }
    if (strcmp(key, "friend.value") == 0) {
        return RomText(options->kill_friend ? ROM_TEXT_YES : ROM_TEXT_NO);
    }
    if (strcmp(key, "bots.value") == 0) {
        snprintf(bots, sizeof bots, "%d", options->bots);
        return bots;
    }
    if (strcmp(key, "skill.value") == 0 && options->skill >= 0 && options->skill < MATCH_SKILL_COUNT) {
        return RomText(skills[options->skill]);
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
    static char banner[MATCH_RESULTS_NAME_CAPACITY + 16];
    const MatchState *match = state;

    if (strcmp(key, "match.results.banner") == 0) {
        snprintf(banner, sizeof banner, "%s %s", s_overlay_name, RomText(ROM_TEXT_WINS));
        return banner;
    }
    if (strcmp(key, "match.players.value") == 0) {
        snprintf(players, sizeof players, "%d", match->players);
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
    if (strcmp(key, "match.scenario.arena.value") == 0) {
        return match->arena;
    }
    for (size_t i = 0; i < sizeof match_words / sizeof match_words[0]; i++) {
        if (strcmp(key, match_words[i].key) == 0) {
            return match_words[i].rom_id ? RomText(match_words[i].rom_id) : match_words[i].text;
        }
    }
    return nullptr;
}

/**
 * Registers one match setup screen and stops the process on a refusal.
 * @param def Screen descriptor.
 */
static void match_register(const UI_ScreenDef *def) {
    int status = UI_ScreenRegister(def);

    if (status != MOTECH_OK) {
        fprintf(stderr, "match screen %d refused with status %d\n", def->owner, status);
        abort();
    }
}

/** Registers scenario, arena, match options, multiplayer and quickmatch setup screens. */
void UI_ScreensMatch(void) {
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_SCENARIO, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Scenario and arena setup",
                                         .build = build_scenario, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_OPTIONS, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Match options",
                                         .build = build_options, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_PLAYERS, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer player count",
                                         .build = build_players, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MULTIPLAYER, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer",
                                         .build = build_multiplayer, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_QUICKMATCH, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Quickmatch player count",
                                         .build = build_quickmatch, .text = match_text, .state = &match_state});
}
