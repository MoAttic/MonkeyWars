/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pause slice screens as UI_Scene trees: the pause bay, the match menu
 * over the paused view, the cheats, the Rumble Pak notice of screen 25 and the two confirmations. A word is a
 * cartridge string that rom_text.c looks up by id, or a port word written in the word table.
 *
 * Every tree names ids and text keys and holds no position and no size: the solved MwuiBox places each row. A tree is
 * rebuilt from the game snapshot whenever its screen opens or refreshes, so a row that the game state turns off, locks or
 * drops is a property of the build, never a patch of the drawn rows.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/console_page.h"
#include "ui/screens/pause_ids.h"
#include "ui/prompt_line.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

/** One screen's storage. A tree and its boxes outlive the scene, so each screen keeps its nodes here. */
typedef struct PauseTree {
    PauseView view;
    MwuiNode rows[12];
    /* The placement of a pause panel: the panel between two spacers across, and that row between two spacers down. */
    MwuiNode across[3], down[3];
    MwuiNode root;
} PauseTree;

/** The width of a pause row in design units. With the pad of the backing the panel is 120 units wide, which is the 540
 * pixels it measures on a native frame at 1920 by 1080, with the rows at the pitch of every other menu. */
#define PAUSE_ROW_W 102.0f

static PauseTree s_root, s_match, s_rules, s_start, s_quit, s_skip;

/** The lines of the Rumble Pak notice above its prompt. */
enum { PAUSE_NOTICE_LINES = 5 };

/** The box of the Rumble Pak notice in design units, measured on a native frame at 1920 by 1080, where its glass is 847
 * by 656 pixels: the width that holds the longest line at the menu's font scale (157 archive pixels, 176.9 units), the pad
 * beside it and the blank room above the prompt. */
#define PAUSE_NOTICE_ROW_W 177.7f
#define PAUSE_NOTICE_PAD_X 5.25f
#define PAUSE_NOTICE_PAD_Y 12.0f
#define PAUSE_NOTICE_BLANK_H 22.05f

/**
 * One text key and the words it shows: the cartridge string id, or for a string rom_text.c does not number the words
 * themselves (rom_id 0).
 */
typedef struct PauseWord {
    const char *key;
    int rom_id;
    const char *words;
} PauseWord;

static const PauseWord k_words[] = {
    /* The rows of the pause root are the native menu's own words. The cartridge strings are longer, so these are
     * port words. */
    {"pause.resume", 0, "RESUME"},
    {"pause.options", 0, "OPTIONS"},
    {"pause.skip", ROM_TEXT_SKIP_MAP, nullptr},
    {"pause.quit", 0, "QUIT"},
    {"rumble.strap", ROM_TEXT_OPTIONS, nullptr},
    {"confirm.quit", ROM_TEXT_QUIT_GAME_ASK, nullptr},
    {"confirm.skip", ROM_TEXT_SKIP_MAP_ASK, nullptr},
    {"confirm.yes", ROM_TEXT_YES, nullptr},
    {"confirm.no", ROM_TEXT_NO, nullptr},
    {"match.flag", ROM_TEXT_FLAG_LIMIT, nullptr},
    {"match.players", ROM_TEXT_PLAYERS_EQ, nullptr},
    {"match.frag", ROM_TEXT_FRAG_LIMIT, nullptr},
    {"match.tag", ROM_TEXT_TAG_LIMIT, nullptr},
    {"match.count", ROM_TEXT_HOW_MANY_PLAYERS, nullptr},
    {"match.start", ROM_TEXT_START_GAME, nullptr},
    {"match.back", ROM_TEXT_GO_BACK, nullptr},
    {"rules.weapons", ROM_TEXT_ALL_WEAPONS, nullptr},
    {"rules.ammo", ROM_TEXT_UNLIMITED_AMMO, nullptr},
    {"rules.characters", ROM_TEXT_ALL_CHARACTERS, nullptr},
    {"rules.modes", ROM_TEXT_EXTRA_MODES, nullptr},
    {"rules.back", ROM_TEXT_GO_BACK, nullptr},
    {"rumble.line0", ROM_TEXT_RUMBLE_THIS_GAME, nullptr},
    {"rumble.line1", ROM_TEXT_RUMBLE_COMPATIBLE, nullptr},
    {"rumble.line2", ROM_TEXT_RUMBLE_INSERT, nullptr},
    {"rumble.line3", ROM_TEXT_RUMBLE_NOW_IF, nullptr},
    {"rumble.line4", ROM_TEXT_RUMBLE_WISH, nullptr},
    {"rumble.continue", ROM_TEXT_TO_CONTINUE, nullptr},
};

/**
 * Builds one node.
 * @param kind The node kind.
 * @param id The row id, 0 for a node the game never asks about.
 * @param text The text key.
 * @param value The value key of a choice or slider, or nullptr.
 * @return The node by value.
 */
static MwuiNode pause_node(MwuiKind kind, int id, const char *text, const char *value) {
    MwuiNode node = {.kind = kind, .id = id, .text_key = text, .value_key = value};
    return node;
}

/**
 * Builds a node that holds children.
 * @param kind MWUI_PANEL, MWUI_VBOX or MWUI_HBOX.
 * @param skin The skin it wears, MWUI_SKIN_NONE for the kind's own.
 * @param children The child array that outlives the scene.
 * @param count The child count.
 * @return The node by value.
 */
static MwuiNode pause_group(MwuiKind kind, MwuiSkin skin, const MwuiNode *children, int count) {
    MwuiNode node = {.kind = kind, .skin = skin, .children = children, .child_count = count, .weight = 1.0f};
    return node;
}

/**
 * Writes the root of a flat options screen: a panel over the first count rows at the theme row height.
 * @param tree The screen's storage.
 * @param count The rows written.
 * @return The root.
 */
static const MwuiNode *pause_panel(PauseTree *tree, int count) {
    tree->root = pause_group(MWUI_PANEL, MWUI_SKIN_NONE, tree->rows, count);
    tree->root.weight = 0.0f;
    return &tree->root;
}

/**
 * Makes a node that is only room: it takes a share of the free space and draws nothing.
 * @param weight The share.
 * @return The node by value.
 */
static MwuiNode pause_spacer(float weight) {
    MwuiNode node = {.kind = MWUI_SPACER, .weight = weight};
    return node;
}

/**
 * Writes the root of a pause screen: the rows at the theme row height in a backing panel centred in the window.
 * @param tree The screen's storage.
 * @param count The rows written.
 * @return The root.
 */
static const MwuiNode *pause_centred(PauseTree *tree, int count) {
    for (int i = 0; i < count; i++) {
        tree->rows[i].min_w = PAUSE_ROW_W;
    }
    tree->across[0] = pause_spacer(1.0f);
    tree->across[1] = pause_group(MWUI_PANEL, MWUI_SKIN_PAUSE_BACKING, tree->rows, count);
    tree->across[1].weight = 0.0f;
    tree->across[2] = pause_spacer(1.0f);
    tree->down[0] = pause_spacer(1.0f);
    tree->down[1] = pause_group(MWUI_HBOX, MWUI_SKIN_NONE, tree->across, 3);
    tree->down[1].weight = 0.0f;
    tree->down[2] = pause_spacer(1.0f);
    tree->root = pause_group(MWUI_VBOX, MWUI_SKIN_NONE, tree->down, 3);
    return &tree->root;
}

/**
 * Copies the game snapshot into a screen's storage. A snapshot the trees cannot show is refused and the storage keeps the
 * one it held, so no draw reads a value outside its range.
 * @param tree The screen's storage.
 * @return true when the snapshot was taken.
 */
static bool pause_snapshot(PauseTree *tree) {
    PauseView view = {0};
    G_PauseSnapshot(&view);
    const bool skip_known = view.skip_row >= PAUSE_SKIP_HIDDEN && view.skip_row <= PAUSE_SKIP_MAP;
    const bool notice_known = view.notice >= PAUSE_NOTICE_BOX && view.notice <= PAUSE_NOTICE_TRIAL;
    const bool fighters_in_range = view.fighters >= 1 && view.fighters <= CONSOLE_FRAME_FIGHTERS;
    const bool fighters_known = view.notice != PAUSE_NOTICE_TRIAL || fighters_in_range;
    if (!skip_known || !notice_known || !fighters_known) {
        (void)fprintf(stderr, "pause: snapshot skip %d notice %d fighters %d\n", view.skip_row, view.notice, view.fighters);
        return false;
    }
    tree->view = view;
    return true;
}

/**
 * Makes the room that stands above the actions at the foot of a flat page.
 * @return The node by value.
 */
static MwuiNode pause_actions_gap(void) {
    return (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP};
}

/**
 * Keeps the cursor over a rebuild of a flat page.
 * @param rows The rows written. One that is only room has no id.
 * @param count The rows written.
 * @param focus The row under the cursor, 0 for none.
 * @param fallback The default row.
 * @return focus when it names a row of the page the cursor can stand on, else fallback.
 */
static int pause_keep_focus(const MwuiNode *rows, int count, int focus, int fallback) {
    for (int i = 0; i < count; i++) {
        if (focus != 0 && rows[i].id == focus && !rows[i].disabled) {
            return focus;
        }
    }
    return fallback;
}

/**
 * Builds the pause bay root, screen 1.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_root(void *state, int *focus_id) {
    PauseTree *tree = state;
    int count = 0;
    if (!pause_snapshot(tree)) {
        return nullptr;
    }
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_RESUME, "pause.resume", nullptr);
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_OPTIONS, "pause.options", nullptr);
    if (tree->view.skip_row != PAUSE_SKIP_HIDDEN) {
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_SKIP, "pause.skip", nullptr);
    }
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_QUIT, "pause.quit", nullptr);
    *focus_id = PAUSE_ROW_RESUME;
    return pause_centred(tree, count);
}

/**
 * Builds a confirmation, screens 31 and 32. The focus starts on No so a stray accept keeps the match.
 * @param tree The screen's storage.
 * @param title The text key of the question.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_confirm(PauseTree *tree, const char *title, int *focus_id) {
    if (!pause_snapshot(tree)) {
        return nullptr;
    }
    tree->rows[0] = pause_node(MWUI_LABEL, 0, title, nullptr);
    /* NO stands above YES, so one step down then accept confirms. */
    tree->rows[1] = pause_node(MWUI_BUTTON, PAUSE_ROW_NO, "confirm.no", nullptr);
    tree->rows[2] = pause_node(MWUI_BUTTON, PAUSE_ROW_YES, "confirm.yes", nullptr);
    *focus_id = PAUSE_ROW_NO;
    return pause_centred(tree, 3);
}

/**
 * Builds the quit confirmation, screen 31.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the focus row.
 * @return The root.
 */
static const MwuiNode *pause_build_quit(void *state, int *focus_id) {
    return pause_build_confirm(state, "confirm.quit", focus_id);
}

/**
 * Builds the skip map confirmation, screen 32.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the focus row.
 * @return The root.
 */
static const MwuiNode *pause_build_skip(void *state, int *focus_id) {
    return pause_build_confirm(state, "confirm.skip", focus_id);
}

/**
 * Builds the match menu, screen 14. A numeric row the match kind does not use keeps its place and
 * is greyed.
 * @param state The screen's PauseTree.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open
 * starts on Start Game.
 * @return The root.
 */
static const MwuiNode *pause_build_match(void *state, int *focus_id) {
    PauseTree *tree = state;
    if (!pause_snapshot(tree)) {
        return nullptr;
    }
    tree->rows[0] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAPS, "match.flag", "value.laps");
    tree->rows[1] = pause_node(MWUI_CHOICE, PAUSE_ROW_PLAYERS, "match.players", "value.players");
    tree->rows[2] = pause_node(MWUI_CHOICE, PAUSE_ROW_OTHER, "match.frag", "value.other");
    tree->rows[3] = pause_node(MWUI_CHOICE, PAUSE_ROW_SCORE, "match.tag", "value.score");
    for (int i = 0; i < 4; i++) {
        tree->rows[i].disabled = tree->view.match_row_off[i];
    }
    tree->rows[4] = pause_node(MWUI_CHOICE, PAUSE_ROW_COUNT, "match.count", "value.count");
    tree->rows[5] = pause_actions_gap();
    tree->rows[6] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_START, "match.start", nullptr);
    tree->rows[7] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_BACK, "match.back", nullptr);
    *focus_id = pause_keep_focus(tree->rows, 8, *focus_id, PAUSE_ROW_MATCH_START);
    return pause_panel(tree, 8);
}

/**
 * Builds the rule toggles, screen 23. A cheat the achievements have not earned is greyed and cannot
 * be turned.
 * @param state The screen's PauseTree.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open
 * starts on the first open cheat, or on Go Back when none is open.
 * @return The root.
 */
static const MwuiNode *pause_build_rules(void *state, int *focus_id) {
    static const char *const labels[PAUSE_CHEAT_COUNT] = {"rules.characters", "rules.weapons", "rules.ammo",
                                                          "rules.modes"};
    static const char *const values[PAUSE_CHEAT_COUNT] = {"value.cheat0", "value.cheat1", "value.cheat2",
                                                          "value.cheat3"};
    PauseTree *tree = state;
    int first = -1;
    if (!pause_snapshot(tree)) {
        return nullptr;
    }
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        tree->rows[i] = pause_node(MWUI_CHOICE, PAUSE_ROW_CHEAT0 + i, labels[i], values[i]);
        tree->rows[i].disabled = tree->view.cheat_locked[i];
        if (first < 0 && !tree->view.cheat_locked[i]) {
            first = PAUSE_ROW_CHEAT0 + i;
        }
    }
    tree->rows[PAUSE_CHEAT_COUNT] = pause_actions_gap();
    tree->rows[PAUSE_CHEAT_COUNT + 1] = pause_node(MWUI_BUTTON, PAUSE_ROW_RULES_BACK, "rules.back", nullptr);
    *focus_id = pause_keep_focus(tree->rows, PAUSE_CHEAT_COUNT + 2, *focus_id,
                                 first > 0 ? first : PAUSE_ROW_RULES_BACK);
    return pause_panel(tree, PAUSE_CHEAT_COUNT + 2);
}

/** The text keys of the five Rumble Pak lines, in the order the cartridge shows them. */
static const char *const k_rumble_keys[PAUSE_NOTICE_LINES] = {"rumble.line0", "rumble.line1", "rumble.line2",
                                                              "rumble.line3", "rumble.line4"};

/** One line of the notice on its cartridge page, from the corner of its words to the narrow bar, at the light of an idle row.
 * Its one button is the prompt, which a click anywhere presses. */
#define NOTICE_LINE(node_kind, row, key, x, y)                                                                          \
    {.kind = (node_kind), .id = (row), .text_key = (key), .bare = 1, .caption = 1, .align = MWUI_ALIGN_LEFT,                    \
     .anywhere = (node_kind) == MWUI_BUTTON, .cells = {(x), (y), 262 - (x), 12}}

static const MwuiNode notice_left[] = {PAGE_SETUP_LEFT("rumble.strap")};
static const MwuiNode notice_console[] = {PAGE_SETUP_CONSOLE(notice_left)};
static const MwuiNode notice_arena[] = {PAGE_ARENA_BAY(PAUSE_VIEW_NOTICE_ARENA)};
static const MwuiNode notice_gauntlet[] = {PAGE_GAUNTLET_BAY};
static const MwuiNode notice_lines[] = {
    NOTICE_LINE(MWUI_LABEL, 0, "rumble.line0", 122, 65),  NOTICE_LINE(MWUI_LABEL, 0, "rumble.line1", 136, 78),
    NOTICE_LINE(MWUI_LABEL, 0, "rumble.line2", 125, 91),  NOTICE_LINE(MWUI_LABEL, 0, "rumble.line3", 128, 104),
    NOTICE_LINE(MWUI_LABEL, 0, "rumble.line4", 108, 118), NOTICE_LINE(MWUI_BUTTON, PAUSE_ROW_NOTICE_START, "rumble.press", 121, 156),
    NOTICE_LINE(MWUI_LABEL, 0, "rumble.continue", 146, 170),
};
static const MwuiNode notice_arena_pages[] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(notice_console)},
                                              {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(notice_arena)},
                                              {.kind = MWUI_PAGE, MWUI_CHILDREN(notice_lines)}};
static const MwuiNode notice_gauntlet_pages[] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(notice_console)},
                                                 {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(notice_gauntlet)},
                                                 {.kind = MWUI_PAGE, MWUI_CHILDREN(notice_lines)}};
static const MwuiNode notice_trial_strap[] = {PAGE_STRAP_WORDS("rumble.strap")};
static const MwuiNode notice_arena_root = PAGE_SETUP_ROOT(MWUI_CHILDREN(notice_arena_pages));
static const MwuiNode notice_gauntlet_root = PAGE_SETUP_ROOT(MWUI_CHILDREN(notice_gauntlet_pages));

/**
 * Builds the notice of a trial: the bays of the mission tree, a window on the turning fighter with the rack of their loadout,
 * and below it the arena of the trial or, in a trial for two, the second fighter with their rack.
 * @param view The snapshot, which gives the fighters and their loadouts.
 * @return The root.
 */
static const MwuiNode *pause_build_trial_notice(const PauseView *view) {
    static MwuiNode bays[1 + PAGE_ARENA_BAY_NODES + 2 * CONSOLE_RACK_NODES], pages[CONSOLE_FRAME_PAGES + 3], root;
    static_assert(sizeof notice_arena / sizeof notice_arena[0] == PAGE_ARENA_BAY_NODES);
    int count = 0;
    bays[count++] = ConsoleFrame_Bay(PAUSE_VIEW_NOTICE_FIGHTER, (MwuiCells)CONSOLE_BAY_FIGHTER);
    count = ConsoleFrame_Rack(bays, count, false, view->loadout[0].badge, view->loadout[0].badges);
    if (view->fighters == CONSOLE_FRAME_FIGHTERS) {
        bays[count++] = ConsoleFrame_Bay(PAUSE_VIEW_NOTICE_SECOND, (MwuiCells)CONSOLE_BAY_SECOND);
        count = ConsoleFrame_Rack(bays, count, true, view->loadout[1].badge, view->loadout[1].badges);
    } else {
        count = ConsoleFrame_BayParts(bays, count, notice_arena, PAGE_ARENA_BAY_NODES);
    }
    MwuiNode *page = pages + CONSOLE_FRAME_PAGES;
    ConsoleFrame_Console(false, pages);
    page[0] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(notice_trial_strap)};
    page[1] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bays, .child_count = count};
    page[2] = (MwuiNode){.kind = MWUI_PAGE, .grow = PAGE_MIDDLE_GROWS, MWUI_CHILDREN(notice_lines)};
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    root.square = PageConsoleWiden(view->fighters == CONSOLE_FRAME_FIGHTERS);
    return &root;
}

/** What is left of the Quickmatch notice once its box has folded away: the rock alone, with no row to press. */
static const MwuiNode notice_gone_room[] = {{.kind = MWUI_SPACER, .weight = 1.0f}};
static const MwuiNode notice_gone_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(notice_gone_room)};

/**
 * Builds the Rumble Pak notice, screen 25: the cartridge's five lines, a blank, then its press the A button prompt over to
 * continue, with the keycap of the input Player 1 confirms with. The prompt is the row the accept press and a click
 * anywhere on the screen land on, so the notice has no Back row, and it reads as a line of the notice: no line of it wears a
 * bar. A match set up by hand or a trial shows the lines where the cartridge has them, inside the steel console of the setup
 * pages. A box that leaves for its match gives way to the bare rock.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_start(void *state, int *focus_id) {
    PauseTree *tree = state;
    int count = 0;
    if (!pause_snapshot(tree)) {
        return nullptr;
    }
    if (tree->view.notice_leaves) {
        *focus_id = 0;
        return &notice_gone_root;
    }
    *focus_id = PAUSE_ROW_NOTICE_START;
    switch (tree->view.notice) {
    case PAUSE_NOTICE_ARENA:
        return &notice_arena_root;
    case PAUSE_NOTICE_GAUNTLET:
        return &notice_gauntlet_root;
    case PAUSE_NOTICE_TRIAL:
        return pause_build_trial_notice(&tree->view);
    default:
        break;
    }
    while (count < PAUSE_NOTICE_LINES) {
        tree->rows[count] = pause_node(MWUI_LABEL, 0, k_rumble_keys[count], nullptr);
        count++;
    }
    tree->rows[count] = pause_spacer(0.0f);
    tree->rows[count++].min_h = PAUSE_NOTICE_BLANK_H;
    tree->rows[count] = pause_node(MWUI_BUTTON, PAUSE_ROW_NOTICE_START, "rumble.press", nullptr);
    tree->rows[count++].anywhere = 1;
    tree->rows[count++] = pause_node(MWUI_LABEL, 0, "rumble.continue", nullptr);
    for (int i = 0; i < count; i++) {
        tree->rows[i].min_w = PAUSE_NOTICE_ROW_W;
        tree->rows[i].caption = tree->rows[i].kind != MWUI_SPACER;
    }
    (void)pause_panel(tree, count);
    tree->root.pad_x = PAUSE_NOTICE_PAD_X;
    tree->root.pad_y = PAUSE_NOTICE_PAD_Y;
    return &tree->root;
}

/**
 * Formats a number into one of a few rotating buffers, so a draw may hold several values at once.
 * @param value The number.
 * @return The text, valid until eight more calls.
 */
static const char *pause_number(int value) {
    static char ring[8][16];
    static unsigned next;
    char *out = ring[next++ % 8];
    Com_Text(out, sizeof ring[0], "%d", value);
    return out;
}

/**
 * Answers the words of a value key from the screen's snapshot.
 * @param view The snapshot.
 * @param key The value key after the value prefix.
 * @return The words, or nullptr for a key the screen does not show.
 */
static const char *pause_value(const PauseView *view, const char *key) {
    if (strcmp(key, "laps") == 0) {
        return pause_number(view->laps);
    }
    if (strcmp(key, "players") == 0) {
        return pause_number(view->players);
    }
    if (strcmp(key, "other") == 0) {
        return pause_number(view->other);
    }
    if (strcmp(key, "score") == 0) {
        return pause_number(view->score);
    }
    if (strcmp(key, "count") == 0) {
        return pause_number(view->count);
    }
    if (strncmp(key, "cheat", 5) == 0) {
        const int i = key[5] - '0';
        const bool listed = i >= 0 && i < PAUSE_CHEAT_COUNT;
        if (!listed || key[6] != '\0') {
            return nullptr;
        }
        return RomText(!view->cheat_locked[i] && view->cheat_on[i] ? ROM_TEXT_YES : ROM_TEXT_NO);
    }
    return nullptr;
}

/**
 * Answers the words of a text key for a pause screen.
 * @param state The screen's PauseTree.
 * @param key The text key.
 * @return The words, or nullptr for a key no pause screen holds.
 */
static const char *pause_text(void *state, const char *key) {
    const PauseTree *tree = state;
    if (!key) {
        return nullptr;
    }
    if (strncmp(key, "value.", 6) == 0) {
        return pause_value(&tree->view, key + 6);
    }
    if (strcmp(key, "rumble.press") == 0) {
        /* The line names the input Player 1 confirms with now, so it is read again at every draw. */
        static char ring[4][PROMPT_LINE_BYTES];
        static unsigned next;
        char *line = ring[next++ % 4];
        const int status = prompt_press_confirm(line, PROMPT_LINE_BYTES);
        return status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND ? line : nullptr;
    }
    for (size_t i = 0; i < sizeof k_words / sizeof k_words[0]; i++) {
        if (strcmp(k_words[i].key, key) == 0) {
            return k_words[i].rom_id != 0 ? RomText(k_words[i].rom_id) : k_words[i].words;
        }
    }
    return nullptr;
}

/**
 * Registers one pause screen or stops the process: a screen that fails to register is a defect, never skipped.
 * @param def The screen descriptor.
 */
static void pause_register(const UI_ScreenDef *def) {
    char why[96] = "";
    int status = UI_ScreenCheck(def, why, sizeof why);
    if (status == MOTECH_OK) {
        status = UI_ScreenRegister(def);
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "pause screen %d (%s) refused: status %d %s\n", def->owner, def->name, status, why);
        abort();
    }
}

/**
 * Registers the pause slice screens in the screen registry.
 * @behavior Each screen is one definition. A refused registration aborts the process, so a defect of this table shows at
 *           startup and is never replaced by a default.
 */
void UI_ScreensPause(void) {
    const UI_ScreenDef defs[] = {
        {PAUSE_SCREEN_ROOT, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.root", pause_build_root,
         pause_text, nullptr, &s_root, nullptr, nullptr, &UI_SCREEN_PAUSE, nullptr},
        {PAUSE_SCREEN_MATCH, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.match", pause_build_match,
         pause_text, nullptr, &s_match, nullptr, nullptr, &UI_SCREEN_MENU, nullptr},
        {PAUSE_SCREEN_RULES, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.rules", pause_build_rules,
         pause_text, nullptr, &s_rules, nullptr, nullptr, &UI_SCREEN_MENU, nullptr},
        /* The notice is a screen change of the menu that opened it: in the console of a setup page it takes that page's
         * place in its frame, and the box of a Quickmatch opens once the menu panel has closed. */
        {PAUSE_SCREEN_START, UI_BACKDROP_ROCK, UI_LAYER_MENU, "pause.start", pause_build_start,
         pause_text, nullptr, &s_start, nullptr, nullptr, &UI_SCREEN_NOTICE, &UI_SCREEN_NOTICE_STEEL},
        {PAUSE_SCREEN_QUIT, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.quit", pause_build_quit,
         pause_text, nullptr, &s_quit, nullptr, nullptr, &UI_SCREEN_PAUSE_DIALOG, nullptr},
        {PAUSE_SCREEN_SKIP, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.skip", pause_build_skip,
         pause_text, nullptr, &s_skip, nullptr, nullptr, &UI_SCREEN_PAUSE_DIALOG, nullptr},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        pause_register(&defs[i]);
    }
}
