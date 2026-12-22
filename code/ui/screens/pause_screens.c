/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pause slice screens as UI_Scene trees: the pause bay, the TAB console, the compact options page, the match
 * menu over the paused view, the rule toggles, the match start notice and the two confirmations.
 *
 * Every tree names ids and text keys and holds no position and no size: the solved MwuiBox places each row. A tree is
 * rebuilt from the game snapshot whenever its screen opens or refreshes, so a row that the game state turns off, locks or
 * drops is a property of the build, never a patch of the drawn rows.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

/** One screen's storage. A tree and its boxes outlive the scene, so each screen keeps its nodes here. */
typedef struct PauseTree {
    PauseView view;
    MwuiNode rows[12];
    MwuiNode bay[2];
    MwuiNode page[4];
    MwuiNode root;
} PauseTree;

/** The cartridge draws the pause panel 1.75 times its normal size: a design row of 12 becomes 21. */
#define PAUSE_ZOOM_ROW_H 21.0f

static PauseTree s_root, s_compact, s_match, s_tab, s_rules, s_start, s_quit, s_skip;

/** One text key and its words. */
typedef struct PauseWord {
    const char *key;
    const char *text;
} PauseWord;

static const PauseWord k_words[] = {
    {"pause.title", "PAUSED"},
    {"pause.resume", "Resume"},
    {"pause.options", "Options"},
    {"pause.skip", "Skip Map"},
    {"pause.shuffle", "Shuffle Match"},
    {"pause.quit", "Quit Game"},
    {"confirm.quit", "Quit this match?"},
    {"confirm.skip", "Skip to a new map?"},
    {"confirm.shuffle", "Shuffle the match?"},
    {"confirm.yes", "Yes"},
    {"confirm.no", "No"},
    {"tab.sound", "Sound"},
    {"tab.controls", "Controls"},
    {"tab.game", "Game"},
    {"tab.video", "Video"},
    {"tab.page.sound", "Sound Options"},
    {"tab.page.bindings", "Bindings"},
    {"tab.page.player", "Player Options"},
    {"tab.page.game", "Game Options"},
    {"tab.page.video", "Video Options"},
    {"tab.page.advanced", "Advanced Video"},
    {"tab.gamma", "Gamma"},
    {"tab.back", "Back"},
    {"compact.title", "OPTIONS"},
    {"compact.blood", "Blood"},
    {"compact.layout", "Two Player Screen"},
    {"compact.gamma", "Gamma"},
    {"compact.controls", "Control Options"},
    {"compact.back", "Back"},
    {"match.title", "MATCH"},
    {"match.laps", "Laps"},
    {"match.players", "Players"},
    {"match.other", "Other Limit"},
    {"match.score", "Score Limit"},
    {"match.count", "Player Count"},
    {"match.rule", "Rules"},
    {"match.rank", "Seating"},
    {"match.start", "Start Match"},
    {"match.seat", "Seat Players"},
    {"match.back", "Back"},
    {"rules.title", "EXTRA OPTIONS"},
    {"rules.cheat0", "Cheat One"},
    {"rules.cheat1", "Cheat Two"},
    {"rules.cheat2", "Cheat Three"},
    {"rules.cheat3", "Cheat Four"},
    {"rules.code", "Enter Code"},
    {"rules.back", "Back"},
    {"start.line0", "The match is ready."},
    {"start.line1", "Press accept to begin."},
    {"start.start", "Begin"},
    {"start.back", "Back"},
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
 * Writes the root of a flat screen: a panel over the first count rows.
 * @param tree The screen's storage.
 * @param count The rows written.
 * @param row_h The minimum row height in design units, 0 for the theme row height.
 * @return The root.
 */
static const MwuiNode *pause_panel(PauseTree *tree, int count, float row_h) {
    for (int i = 0; i < count; i++) {
        tree->rows[i].min_h = row_h;
    }
    tree->root = pause_group(MWUI_PANEL, MWUI_SKIN_NONE, tree->rows, count);
    tree->root.weight = 0.0f;
    return &tree->root;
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
    G_PauseSnapshot(&tree->view);
    tree->rows[count++] = pause_node(MWUI_LABEL, 0, "pause.title", nullptr);
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_RESUME, "pause.resume", nullptr);
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_OPTIONS, "pause.options", nullptr);
    if (tree->view.skip_row != PAUSE_SKIP_HIDDEN) {
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_SKIP,
                                         tree->view.skip_row == PAUSE_SKIP_SHUFFLE ? "pause.shuffle" : "pause.skip",
                                         nullptr);
    }
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_QUIT, "pause.quit", nullptr);
    *focus_id = PAUSE_ROW_RESUME;
    return pause_panel(tree, count, PAUSE_ZOOM_ROW_H);
}

/**
 * Builds a confirmation, screens 31 and 32. The focus starts on No so a stray accept keeps the match.
 * @param tree The screen's storage.
 * @param title The text key of the question.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_confirm(PauseTree *tree, const char *title, int *focus_id) {
    G_PauseSnapshot(&tree->view);
    tree->rows[0] = pause_node(MWUI_LABEL, 0, title, nullptr);
    tree->rows[1] = pause_node(MWUI_BUTTON, PAUSE_ROW_YES, "confirm.yes", nullptr);
    tree->rows[2] = pause_node(MWUI_BUTTON, PAUSE_ROW_NO, "confirm.no", nullptr);
    *focus_id = PAUSE_ROW_NO;
    return pause_panel(tree, 3, PAUSE_ZOOM_ROW_H);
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
 * Builds the skip map or shuffle confirmation, screen 32.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the focus row.
 * @return The root.
 */
static const MwuiNode *pause_build_skip(void *state, int *focus_id) {
    PauseTree *tree = state;
    G_PauseSnapshot(&tree->view);
    return pause_build_confirm(tree, tree->view.skip_row == PAUSE_SKIP_SHUFFLE ? "confirm.shuffle" : "confirm.skip",
                               focus_id);
}

/**
 * Builds the TAB console, screen 22: the tab selector over a bay viewport and the rows of the tab shown, with the slide
 * played by the scene's open fraction.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_tab(void *state, int *focus_id) {
    static const char *const names[PAUSE_TAB_COUNT] = {"tab.sound", "tab.controls", "tab.game", "tab.video"};
    PauseTree *tree = state;
    int pages = 0;
    G_PauseSnapshot(&tree->view);
    switch (tree->view.tab) {
    case PAUSE_TAB_SOUND:
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_SOUND, "tab.page.sound", nullptr);
        break;
    case PAUSE_TAB_CONTROLS:
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_BINDINGS, "tab.page.bindings", nullptr);
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_PLAYER, "tab.page.player", nullptr);
        break;
    case PAUSE_TAB_GAME:
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_GAME, "tab.page.game", nullptr);
        break;
    case PAUSE_TAB_VIDEO:
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_VIDEO, "tab.page.video", nullptr);
        tree->page[pages++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_ADVANCED, "tab.page.advanced", nullptr);
        tree->page[pages++] = pause_node(MWUI_SLIDER, PAUSE_ROW_TAB_GAMMA, "tab.gamma", "value.gamma");
        break;
    default:
        return nullptr;
    }
    tree->bay[0] = pause_node(MWUI_VIEWPORT, PAUSE_ROW_BAY_VIEW, nullptr, nullptr);
    tree->bay[0].weight = 1.0f;
    tree->bay[1] = pause_group(MWUI_VBOX, MWUI_SKIN_NONE, tree->page, pages);
    tree->rows[0] = pause_node(MWUI_TABS, PAUSE_ROW_TABS, names[tree->view.tab], nullptr);
    tree->rows[1] = pause_group(MWUI_HBOX, MWUI_SKIN_NONE, tree->bay, 2);
    tree->rows[2] = pause_node(MWUI_BUTTON, PAUSE_ROW_TAB_BACK, "tab.back", nullptr);
    tree->root = pause_group(MWUI_PANEL, MWUI_SKIN_CONSOLE, tree->rows, 3);
    *focus_id = PAUSE_ROW_TABS;
    return &tree->root;
}

/**
 * Builds the compact options page, screen 11.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_compact(void *state, int *focus_id) {
    PauseTree *tree = state;
    G_PauseSnapshot(&tree->view);
    tree->rows[0] = pause_node(MWUI_LABEL, 0, "compact.title", nullptr);
    tree->rows[1] = pause_node(MWUI_CHOICE, PAUSE_ROW_BLOOD, "compact.blood", "value.blood");
    tree->rows[2] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAYOUT, "compact.layout", "value.layout");
    tree->rows[3] = pause_node(MWUI_SLIDER, PAUSE_ROW_GAMMA, "compact.gamma", "value.gamma");
    tree->rows[4] = pause_node(MWUI_BUTTON, PAUSE_ROW_CONTROLS, "compact.controls", nullptr);
    tree->rows[5] = pause_node(MWUI_BUTTON, PAUSE_ROW_COMPACT_BACK, "compact.back", nullptr);
    *focus_id = PAUSE_ROW_BLOOD;
    return pause_panel(tree, 6, 0.0f);
}

/**
 * Builds the match menu, screen 14. A numeric row the match kind does not use keeps its place and is greyed.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_match(void *state, int *focus_id) {
    PauseTree *tree = state;
    G_PauseSnapshot(&tree->view);
    tree->rows[0] = pause_node(MWUI_LABEL, 0, "match.title", nullptr);
    tree->rows[1] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAPS, "match.laps", "value.laps");
    tree->rows[2] = pause_node(MWUI_CHOICE, PAUSE_ROW_PLAYERS, "match.players", "value.players");
    tree->rows[3] = pause_node(MWUI_CHOICE, PAUSE_ROW_OTHER, "match.other", "value.other");
    tree->rows[4] = pause_node(MWUI_CHOICE, PAUSE_ROW_SCORE, "match.score", "value.score");
    for (int i = 0; i < 4; i++) {
        tree->rows[1 + i].disabled = tree->view.match_row_off[i];
    }
    tree->rows[5] = pause_node(MWUI_CHOICE, PAUSE_ROW_COUNT, "match.count", "value.count");
    tree->rows[6] = pause_node(MWUI_CHOICE, PAUSE_ROW_RULE, "match.rule", "value.rule");
    tree->rows[7] = pause_node(MWUI_CHOICE, PAUSE_ROW_RANK, "match.rank", "value.rank");
    tree->rows[8] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_START, "match.start", nullptr);
    tree->rows[9] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_SEAT, "match.seat", nullptr);
    tree->rows[10] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_BACK, "match.back", nullptr);
    *focus_id = PAUSE_ROW_MATCH_START;
    return pause_panel(tree, 11, 0.0f);
}

/**
 * Builds the rule toggles, screen 23. A cheat the achievements have not earned is greyed and cannot be turned.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_rules(void *state, int *focus_id) {
    static const char *const labels[PAUSE_CHEAT_COUNT] = {"rules.cheat0", "rules.cheat1", "rules.cheat2",
                                                          "rules.cheat3"};
    static const char *const values[PAUSE_CHEAT_COUNT] = {"value.cheat0", "value.cheat1", "value.cheat2",
                                                          "value.cheat3"};
    PauseTree *tree = state;
    int first = -1;
    G_PauseSnapshot(&tree->view);
    tree->rows[0] = pause_node(MWUI_LABEL, 0, "rules.title", nullptr);
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        tree->rows[1 + i] = pause_node(MWUI_CHOICE, PAUSE_ROW_CHEAT0 + i, labels[i], values[i]);
        tree->rows[1 + i].disabled = tree->view.cheat_locked[i];
        if (first < 0 && !tree->view.cheat_locked[i]) {
            first = PAUSE_ROW_CHEAT0 + i;
        }
    }
    tree->rows[5] = pause_node(MWUI_BUTTON, PAUSE_ROW_CODE, "rules.code", nullptr);
    tree->rows[6] = pause_node(MWUI_BUTTON, PAUSE_ROW_RULES_BACK, "rules.back", nullptr);
    *focus_id = first > 0 ? first : PAUSE_ROW_CODE;
    return pause_panel(tree, 7, 0.0f);
}

/**
 * Builds the match start notice, screen 25.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_start(void *state, int *focus_id) {
    PauseTree *tree = state;
    G_PauseSnapshot(&tree->view);
    tree->rows[0] = pause_node(MWUI_LABEL, 0, "start.line0", nullptr);
    tree->rows[1] = pause_node(MWUI_LABEL, 0, "start.line1", nullptr);
    tree->rows[2] = pause_node(MWUI_BUTTON, PAUSE_ROW_NOTICE_START, "start.start", nullptr);
    tree->rows[3] = pause_node(MWUI_BUTTON, PAUSE_ROW_NOTICE_BACK, "start.back", nullptr);
    *focus_id = PAUSE_ROW_NOTICE_START;
    return pause_panel(tree, 4, PAUSE_ZOOM_ROW_H);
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
    (void)snprintf(out, sizeof ring[0], "%d", value);
    return out;
}

/**
 * Answers the words of a value key from the screen's snapshot.
 * @param view The snapshot.
 * @param key The value key after the value prefix.
 * @return The words, or nullptr for a key the screen does not show.
 */
static const char *pause_value(const PauseView *view, const char *key) {
    static const char *const cheat_on[2] = {"Off", "On"};
    if (strcmp(key, "blood") == 0) {
        return view->blood ? "Alternate" : "Standard";
    }
    if (strcmp(key, "layout") == 0) {
        return view->layout ? "Vertical" : "Horizontal";
    }
    if (strcmp(key, "gamma") == 0) {
        return pause_number(view->gamma * 100 / PAUSE_GAMMA_MAX);
    }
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
    if (strcmp(key, "rule") == 0) {
        return pause_number(view->rule + 1);
    }
    if (strcmp(key, "rank") == 0) {
        return pause_number(view->rank + 1);
    }
    if (strncmp(key, "cheat", 5) == 0 && key[5] >= '0' && key[5] < '0' + PAUSE_CHEAT_COUNT && key[6] == '\0') {
        int i = key[5] - '0';
        return view->cheat_locked[i] ? "Locked" : cheat_on[view->cheat_on[i] != 0];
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
    for (size_t i = 0; i < sizeof k_words / sizeof k_words[0]; i++) {
        if (strcmp(k_words[i].key, key) == 0) {
            return k_words[i].text;
        }
    }
    return nullptr;
}

/**
 * Answers the level of the gamma slider.
 * @param state The screen's PauseTree.
 * @param id The slider row.
 * @return 0 to 1 for a gamma row, 0 for any other id.
 */
static float pause_level(void *state, int id) {
    const PauseTree *tree = state;
    if (id == PAUSE_ROW_TAB_GAMMA || id == PAUSE_ROW_GAMMA) {
        return (float)tree->view.gamma / (float)PAUSE_GAMMA_MAX;
    }
    return 0.0f;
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
        fprintf(stderr, "pause screen %d (%s) refused: status %d %s\n", def->owner, def->name, status, why);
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
        {PAUSE_SCREEN_ROOT, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.root", pause_build_root, pause_text, pause_level, &s_root},
        {PAUSE_SCREEN_COMPACT, UI_BACKDROP_ROCK, UI_LAYER_MENU, "pause.compact", pause_build_compact, pause_text,
         pause_level, &s_compact},
        {PAUSE_SCREEN_MATCH, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.match", pause_build_match, pause_text, pause_level,
         &s_match},
        {PAUSE_SCREEN_TAB, UI_BACKDROP_ROCK, UI_LAYER_MENU, "pause.tab", pause_build_tab, pause_text, pause_level, &s_tab},
        {PAUSE_SCREEN_RULES, UI_BACKDROP_ROCK, UI_LAYER_MENU, "pause.rules", pause_build_rules, pause_text, pause_level,
         &s_rules},
        {PAUSE_SCREEN_START, UI_BACKDROP_LIVE, UI_LAYER_NOTICE, "pause.start", pause_build_start, pause_text,
         pause_level, &s_start},
        {PAUSE_SCREEN_QUIT, UI_BACKDROP_LIVE, UI_LAYER_NOTICE, "pause.quit", pause_build_quit, pause_text, pause_level,
         &s_quit},
        {PAUSE_SCREEN_SKIP, UI_BACKDROP_LIVE, UI_LAYER_NOTICE, "pause.skip", pause_build_skip, pause_text, pause_level,
         &s_skip},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        pause_register(&defs[i]);
    }
}
