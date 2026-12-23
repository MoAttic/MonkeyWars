/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pause slice screens as UI_Scene trees: the pause bay, the pause tabs page, the compact options page, the match
 * menu over the paused view, the cheats, the Rumble Pak notice of screen 25 and the two confirmations. A word is a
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
#include "ui/screens/pause_ids.h"
#include "ui/prompt_line.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

/** One screen's storage. A tree and its boxes outlive the scene, so each screen keeps its nodes here. */
typedef struct PauseTree {
    PauseView view;
    MwuiNode rows[12];
    /* The placement of a zoomed pause panel, innermost first: the panel between two spacers, that row between two spacers
     * in the 4:3 picture, the picture between two spacers in the window, and that row between two spacers down the window. */
    MwuiNode across[3], down[3], letter[3], shell[3];
    MwuiNode root;
} PauseTree;

/** The cartridge draws the pause panel 1.75 times its normal size (N64C_PAUSE_PANEL_ZOOM). */
#define PAUSE_ZOOM 1.75f

/** The least width of the pause tabs panel in design units: it leaves a slider caption 154 units. */
#define PAUSE_TAB_PANEL_W 300.0f

/** The pause panel's origin in the 284 by 222 grid of the cartridge's 4:3 picture, screen mode 1. */
enum { PAUSE_GRID_W = 284, PAUSE_GRID_H = 222, PAUSE_ORIGIN_X = 98, PAUSE_ORIGIN_Y = 69 };

/** Where a zoomed pause panel sits in the 4:3 picture. */
typedef enum { PAUSE_PLACE_ORIGIN, PAUSE_PLACE_CENTRE } PausePlace;

static PauseTree s_root, s_compact, s_match, s_tab, s_rules, s_start, s_quit, s_skip;

/** The lines of the Rumble Pak notice above its prompt. */
enum { PAUSE_NOTICE_LINES = 5 };

/**
 * One text key and the words it shows: the cartridge string id, or for a string rom_text.c does not number the words
 * themselves with the id of the US rev 1 menu archive in the comment (rom_id 0).
 */
typedef struct PauseWord {
    const char *key;
    int rom_id;
    const char *words;
} PauseWord;

static const PauseWord k_words[] = {
    /* The rows of the pause root are the words v1.0.40 shows there. The cartridge strings are longer, so these are
     * port words. */
    {"pause.resume", 0, "RESUME"},
    {"pause.options", 0, "OPTIONS"},
    {"pause.next", 0, "NEXT MATCH"},
    {"pause.skip", ROM_TEXT_SKIP_MAP, nullptr},
    {"pause.quit", 0, "QUIT"},
    {"confirm.quit", ROM_TEXT_QUIT_GAME_ASK, nullptr},
    {"confirm.skip", ROM_TEXT_SKIP_MAP_ASK, nullptr},
    {"confirm.yes", ROM_TEXT_YES, nullptr},
    {"confirm.no", ROM_TEXT_NO, nullptr},
    /* The tab names never repeat a row of their page: SOUND OPTIONS over the volumes, CONTROLLER: over CONTROL CONFIG and
     * PLAYER OPTIONS, OPTIONS over the blood and layout rows. The archive holds no word for the video tab. */
    {"tab.sound", ROM_TEXT_SOUND_OPTIONS, nullptr},
    {"tab.controls", 0, "CONTROLLER:"}, /* archive string 120 */
    {"tab.game", ROM_TEXT_OPTIONS, nullptr},
    {"tab.video", 0, "VIDEO"}, /* the archive has no video tab word: the video options page of this port names it */
    {"pause.music", 0, "MUSIC VOLUME:"},       /* archive string 79 */
    {"pause.sound_fx", 0, "SOUND FX VOLUME:"}, /* archive string 80 */
    {"tab.page.bindings", ROM_TEXT_CONTROL_CONFIG, nullptr},
    {"tab.page.player", ROM_TEXT_PLAYER_OPTIONS, nullptr},
    {"tab.page.video", ROM_TEXT_RESOLUTION, nullptr},
    {"tab.gamma", ROM_TEXT_BRIGHTNESS, nullptr},
    {"tab.back", ROM_TEXT_GO_BACK, nullptr},
    {"compact.blood", ROM_TEXT_BLOOD_COLOR, nullptr},
    {"compact.layout", ROM_TEXT_LAYOUT_2P, nullptr},
    {"compact.gamma", ROM_TEXT_BRIGHTNESS, nullptr},
    {"compact.controls", ROM_TEXT_CONTROL_CONFIG, nullptr},
    {"compact.back", ROM_TEXT_GO_BACK, nullptr},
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
 * The share the leading spacer takes of the room left around a panel, so the panel starts a given fraction of the room in.
 * The box lays two gaps of the theme between its three children, so the leading spacer's share is the room the panel
 * leaves less those gaps, with the first gap added back to the panel's start.
 * @param fraction The wanted start of the panel as a fraction of the room.
 * @param room The room along the axis, in design units.
 * @param panel The panel's size along the axis, in design units.
 * @param gap The theme gap inside the box that holds the panel, in design units.
 * @param outer The theme gap the picture's own box leaves at each end of the room, in design units, 0 for none.
 * @return The leading share from 0 to 1, or a value outside that range when the panel does not fit there.
 */
static float pause_lead_share(float fraction, float room, float panel, float gap, float outer) {
    return (fraction * room - outer - gap) / (room - 2.0f * outer - panel - 2.0f * gap);
}

/**
 * Writes the root of a zoomed pause screen: the rows in a backing panel placed inside the cartridge's 4:3 picture, and the
 * picture centred in the window. Every number is a share or a design size, never a pixel.
 * @param tree The screen's storage.
 * @param count The rows written.
 * @param row_w The row width in design units.
 * @param place Where the panel sits in the picture.
 * @return The root, or nullptr when the panel does not fit the picture at its origin.
 */
static const MwuiNode *pause_zoomed(PauseTree *tree, int count, float row_w, PausePlace place) {
    const MwuiTheme *theme = mwui_theme_shared();
    const float row_h = PAUSE_ZOOM * theme->spacing.row_h;
    const float gap = theme->spacing.gap;
    const MwuiSkinPad pad = theme->skin_pad[MWUI_SKIN_PAUSE_BACKING];
    const float picture_h = theme->design_h;
    const float picture_w = picture_h * 4.0f / 3.0f;
    for (int i = 0; i < count; i++) {
        tree->rows[i].min_w = row_w;
        tree->rows[i].min_h = row_h;
    }
    const float panel_w = row_w + 2.0f * pad.x;
    const float panel_h = (float)count * row_h + (float)(count - 1) * gap + 2.0f * pad.y;
    float lead_x = 0.5f, lead_y = 0.5f;
    if (place == PAUSE_PLACE_ORIGIN) {
        lead_x = pause_lead_share((float)PAUSE_ORIGIN_X / (float)PAUSE_GRID_W, picture_w, panel_w, gap, 0.0f);
        lead_y = pause_lead_share((float)PAUSE_ORIGIN_Y / (float)PAUSE_GRID_H, picture_h, panel_h, gap, gap);
    }
    if (!(lead_x > 0.0f && lead_x < 1.0f && lead_y > 0.0f && lead_y < 1.0f)) {
        return nullptr;
    }
    tree->across[0] = pause_spacer(lead_x);
    tree->across[1] = pause_group(MWUI_PANEL, MWUI_SKIN_PAUSE_BACKING, tree->rows, count);
    tree->across[1].weight = 0.0f;
    tree->across[2] = pause_spacer(1.0f - lead_x);
    tree->down[0] = pause_spacer(lead_y);
    tree->down[1] = pause_group(MWUI_HBOX, MWUI_SKIN_NONE, tree->across, 3);
    tree->down[1].weight = 0.0f;
    tree->down[2] = pause_spacer(1.0f - lead_y);
    tree->letter[0] = pause_spacer(1.0f);
    tree->letter[1] = pause_group(MWUI_VBOX, MWUI_SKIN_NONE, tree->down, 3);
    tree->letter[1].weight = 0.0f;
    tree->letter[1].min_w = picture_w;
    tree->letter[2] = pause_spacer(1.0f);
    tree->shell[0] = pause_spacer(1.0f);
    tree->shell[1] = pause_group(MWUI_HBOX, MWUI_SKIN_NONE, tree->letter, 3);
    tree->shell[1].weight = 0.0f;
    /* The root box lays a gap after the first spacer and before the last, so the picture row is the picture less those two
     * gaps. Then it fills the picture exactly in a window as tall as the design and sits centred in a taller one. */
    tree->shell[1].min_h = picture_h - 2.0f * gap;
    tree->shell[2] = pause_spacer(1.0f);
    tree->root = pause_group(MWUI_VBOX, MWUI_SKIN_NONE, tree->shell, 3);
    return &tree->root;
}

/** The width of a zoomed pause row: the theme's slider width at the zoom. */
static float pause_row_w(void) {
    return PAUSE_ZOOM * mwui_theme_shared()->spacing.slider_w;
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
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_RESUME, "pause.resume", nullptr);
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_OPTIONS, "pause.options", nullptr);
    if (tree->view.skip_row != PAUSE_SKIP_HIDDEN) {
        const char *words = tree->view.skip_row == PAUSE_SKIP_SHUFFLE ? "pause.next" : "pause.skip";
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_SKIP, words, nullptr);
    }
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_QUIT, "pause.quit", nullptr);
    *focus_id = PAUSE_ROW_RESUME;
    return pause_zoomed(tree, count, pause_row_w(), PAUSE_PLACE_ORIGIN);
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
    /* NO above YES as v1.0.40 lists them, so one step down then accept confirms. */
    tree->rows[1] = pause_node(MWUI_BUTTON, PAUSE_ROW_NO, "confirm.no", nullptr);
    tree->rows[2] = pause_node(MWUI_BUTTON, PAUSE_ROW_YES, "confirm.yes", nullptr);
    *focus_id = PAUSE_ROW_NO;
    return pause_zoomed(tree, 3, pause_row_w(), PAUSE_PLACE_ORIGIN);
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
    return pause_build_confirm(tree, "confirm.skip", focus_id);
}

/**
 * Builds the pause tabs page, screen 22: the tab selector, the rows of the tab shown and Back in one panel, with the slide
 * played by the scene's open fraction.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_tab(void *state, int *focus_id) {
    static const char *const names[PAUSE_TAB_COUNT] = {"tab.sound", "tab.controls", "tab.game", "tab.video"};
    PauseTree *tree = state;
    int count = 1;
    G_PauseSnapshot(&tree->view);
    switch (tree->view.tab) {
    case PAUSE_TAB_SOUND:
        tree->rows[count++] = pause_node(MWUI_SLIDER, PAUSE_ROW_TAB_MUSIC, "pause.music", "value.music");
        tree->rows[count++] = pause_node(MWUI_SLIDER, PAUSE_ROW_TAB_SOUND_FX, "pause.sound_fx", "value.sound_fx");
        break;
    case PAUSE_TAB_CONTROLS:
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_BINDINGS, "tab.page.bindings", nullptr);
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_PLAYER, "tab.page.player", nullptr);
        break;
    case PAUSE_TAB_GAME:
        tree->rows[count++] = pause_node(MWUI_CHOICE, PAUSE_ROW_BLOOD, "compact.blood", "value.blood");
        tree->rows[count++] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAYOUT, "compact.layout", "value.layout");
        break;
    case PAUSE_TAB_VIDEO:
        tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_PAGE_VIDEO, "tab.page.video", nullptr);
        tree->rows[count++] = pause_node(MWUI_SLIDER, PAUSE_ROW_TAB_GAMMA, "tab.gamma", "value.gamma");
        break;
    default:
        return nullptr;
    }
    tree->rows[0] = pause_node(MWUI_TABS, PAUSE_ROW_TABS, names[tree->view.tab], nullptr);
    tree->rows[count++] = pause_node(MWUI_BUTTON, PAUSE_ROW_TAB_BACK, "tab.back", nullptr);
    tree->root = pause_group(MWUI_PANEL, MWUI_SKIN_PANEL, tree->rows, count);
    tree->root.weight = 0.0f;
    tree->root.min_w = PAUSE_TAB_PANEL_W;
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
    tree->rows[0] = pause_node(MWUI_CHOICE, PAUSE_ROW_BLOOD, "compact.blood", "value.blood");
    tree->rows[1] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAYOUT, "compact.layout", "value.layout");
    tree->rows[2] = pause_node(MWUI_SLIDER, PAUSE_ROW_GAMMA, "compact.gamma", "value.gamma");
    tree->rows[3] = pause_node(MWUI_BUTTON, PAUSE_ROW_CONTROLS, "compact.controls", nullptr);
    tree->rows[4] = pause_node(MWUI_BUTTON, PAUSE_ROW_COMPACT_BACK, "compact.back", nullptr);
    *focus_id = PAUSE_ROW_BLOOD;
    return pause_panel(tree, 5);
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
    tree->rows[0] = pause_node(MWUI_CHOICE, PAUSE_ROW_LAPS, "match.flag", "value.laps");
    tree->rows[1] = pause_node(MWUI_CHOICE, PAUSE_ROW_PLAYERS, "match.players", "value.players");
    tree->rows[2] = pause_node(MWUI_CHOICE, PAUSE_ROW_OTHER, "match.frag", "value.other");
    tree->rows[3] = pause_node(MWUI_CHOICE, PAUSE_ROW_SCORE, "match.tag", "value.score");
    for (int i = 0; i < 4; i++) {
        tree->rows[i].disabled = tree->view.match_row_off[i];
    }
    tree->rows[4] = pause_node(MWUI_CHOICE, PAUSE_ROW_COUNT, "match.count", "value.count");
    tree->rows[5] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_START, "match.start", nullptr);
    tree->rows[6] = pause_node(MWUI_BUTTON, PAUSE_ROW_MATCH_BACK, "match.back", nullptr);
    *focus_id = PAUSE_ROW_MATCH_START;
    return pause_panel(tree, 7);
}

/**
 * Builds the rule toggles, screen 23. A cheat the achievements have not earned is greyed and cannot be turned.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_rules(void *state, int *focus_id) {
    static const char *const labels[PAUSE_CHEAT_COUNT] = {"rules.weapons", "rules.ammo", "rules.characters",
                                                          "rules.modes"};
    static const char *const values[PAUSE_CHEAT_COUNT] = {"value.cheat0", "value.cheat1", "value.cheat2",
                                                          "value.cheat3"};
    PauseTree *tree = state;
    int first = -1;
    G_PauseSnapshot(&tree->view);
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        tree->rows[i] = pause_node(MWUI_CHOICE, PAUSE_ROW_CHEAT0 + i, labels[i], values[i]);
        tree->rows[i].disabled = tree->view.cheat_locked[i];
        if (first < 0 && !tree->view.cheat_locked[i]) {
            first = PAUSE_ROW_CHEAT0 + i;
        }
    }
    tree->rows[PAUSE_CHEAT_COUNT] = pause_node(MWUI_BUTTON, PAUSE_ROW_RULES_BACK, "rules.back", nullptr);
    *focus_id = first > 0 ? first : PAUSE_ROW_RULES_BACK;
    return pause_panel(tree, PAUSE_CHEAT_COUNT + 1);
}

/** The text keys of the five Rumble Pak lines, in the order the cartridge shows them. */
static const char *const k_rumble_keys[PAUSE_NOTICE_LINES] = {"rumble.line0", "rumble.line1", "rumble.line2",
                                                              "rumble.line3", "rumble.line4"};

/**
 * Builds the Rumble Pak notice, screen 25: the cartridge's five lines, then its press the A button prompt over to
 * continue, naming the input Player 1 confirms with. The prompt row is the one the accept press lands on, so the notice has no Back row.
 * @param state The screen's PauseTree.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *pause_build_start(void *state, int *focus_id) {
    PauseTree *tree = state;
    G_PauseSnapshot(&tree->view);
    for (int i = 0; i < PAUSE_NOTICE_LINES; i++) {
        tree->rows[i] = pause_node(MWUI_LABEL, 0, k_rumble_keys[i], nullptr);
    }
    tree->rows[PAUSE_NOTICE_LINES] = pause_node(MWUI_BUTTON, PAUSE_ROW_NOTICE_START, "rumble.press", nullptr);
    tree->rows[PAUSE_NOTICE_LINES + 1] = pause_node(MWUI_LABEL, 0, "rumble.continue", nullptr);
    *focus_id = PAUSE_ROW_NOTICE_START;
    /* The notice has seven rows and its lines are long: it takes the theme's least panel width and sits centred, as seven
     * zoomed rows cannot start at the origin of the four row pause bay. */
    return pause_zoomed(tree, PAUSE_NOTICE_LINES + 2, mwui_theme_shared()->spacing.panel_min_w, PAUSE_PLACE_CENTRE);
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
    if (strcmp(key, "blood") == 0) {
        return RomText(view->blood ? ROM_TEXT_BLOOD_BLUE : ROM_TEXT_BLOOD_RED);
    }
    if (strcmp(key, "layout") == 0) {
        return pause_number(view->layout + 1);
    }
    if (strcmp(key, "gamma") == 0) {
        return pause_number(view->gamma * 100 / PAUSE_GAMMA_MAX);
    }
    if (strcmp(key, "music") == 0) {
        return pause_number(view->music * 100 / PAUSE_VOLUME_MAX);
    }
    if (strcmp(key, "sound_fx") == 0) {
        return pause_number(view->sound_fx * 100 / PAUSE_VOLUME_MAX);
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
    if (strncmp(key, "cheat", 5) == 0 && key[5] >= '0' && key[5] < '0' + PAUSE_CHEAT_COUNT && key[6] == '\0') {
        int i = key[5] - '0';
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
    if (id == PAUSE_ROW_TAB_MUSIC) {
        return (float)tree->view.music / (float)PAUSE_VOLUME_MAX;
    }
    if (id == PAUSE_ROW_TAB_SOUND_FX) {
        return (float)tree->view.sound_fx / (float)PAUSE_VOLUME_MAX;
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
        {PAUSE_SCREEN_ROOT, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.root", pause_build_root, pause_text, pause_level,
         &s_root},
        {PAUSE_SCREEN_COMPACT, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.compact", pause_build_compact, pause_text,
         pause_level, &s_compact},
        {PAUSE_SCREEN_MATCH, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.match", pause_build_match, pause_text, pause_level,
         &s_match},
        {PAUSE_SCREEN_TAB, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.tab", pause_build_tab, pause_text, pause_level, &s_tab},
        {PAUSE_SCREEN_RULES, UI_BACKDROP_LIVE, UI_LAYER_MENU, "pause.rules", pause_build_rules, pause_text, pause_level,
         &s_rules},
        {PAUSE_SCREEN_START, UI_BACKDROP_PAUSE, UI_LAYER_NOTICE, "pause.start", pause_build_start, pause_text,
         pause_level, &s_start},
        {PAUSE_SCREEN_QUIT, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.quit", pause_build_quit, pause_text, pause_level,
         &s_quit},
        {PAUSE_SCREEN_SKIP, UI_BACKDROP_PAUSE, UI_LAYER_MENU, "pause.skip", pause_build_skip, pause_text, pause_level,
         &s_skip},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        pause_register(&defs[i]);
    }
}
