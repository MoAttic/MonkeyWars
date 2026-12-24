/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character select (7), equipment select (8) and join options (12) as UI_Scene trees.
 *
 * Character and equipment select hold their previews in MWUI_VIEWPORT nodes that the game renders into, placed on the bays
 * of the Machine Console Frame. Every position comes from the solved MwuiBox, the trees name ids, skins and text keys only.
 */
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/mwui_menu.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"

/** Ids of the per player ready bars, after the ready buttons. */
static constexpr int SELECT_ID_READY_BAR = UI_SELECT_ID_CHARACTER_READY + UI_SELECT_PLAYERS;
/** Ids of the per column level bars of the equipment page. */
static constexpr int SELECT_ID_EQUIP_BAR = 240;

static UI_SelectState s_state;

/*
 * Character select (7) and weapon loadout (8) wear the symmetric Machine Console Frame. Each tree is a box of the panel
 * that holds the rows, which sits in the screen between the consoles, then the 3D bays as MWUI_VIEWPORT nodes. The bays
 * take the frame's openings in tree order (see UI_ConsoleSolve) and wear the inset skin.
 */

/* ---- character select, owner 7 ---------------------------------------------------------------------------------- */

/* The game draws the portraits before the menu, so each bay is a window in the wallpaper. */
#define SELECT_BAY(p)                                                                                                   \
    {.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_CHARACTER_VIEW + (p), .skin = MWUI_SKIN_FRAME_INSET, .window = 1}

#define SELECT_ROWS(p, view_key, choice_key, ready_key)                                                                 \
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_CHARACTER_CHOICE + (p), .text_key = (choice_key), .value_key = (view_key)}, \
    {.kind = MWUI_BAR, .id = SELECT_ID_READY_BAR + (p)},                                                                \
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_READY + (p), .text_key = (ready_key)}

static const MwuiNode k_character_rows[] = {
    SELECT_ROWS(0, "select.name.0", "select.player.0", "select.phase.0"),
    SELECT_ROWS(1, "select.name.1", "select.player.1", "select.phase.1"),
    SELECT_ROWS(2, "select.name.2", "select.player.2", "select.phase.2"),
    SELECT_ROWS(3, "select.name.3", "select.player.3", "select.phase.3"),
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_BACK, .text_key = "select.back"},
};

static const MwuiNode k_character_body[] = {
    {.kind = MWUI_PANEL, .weight = 1.0f, .stretch = 1, MWUI_CHILDREN(k_character_rows)},
    SELECT_BAY(0),
    SELECT_BAY(1),
    SELECT_BAY(2),
    SELECT_BAY(3),
};

static const MwuiNode k_character_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_character_body)};

/* ---- equipment select, owner 8 ---------------------------------------------------------------------------------- */

static const MwuiNode k_equip_rows[UI_SELECT_EQUIP_COLUMNS] = {
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_CHOICE + 0, .text_key = "select.equip.column.0", .value_key = "select.equip.0"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_CHOICE + 1, .text_key = "select.equip.column.1", .value_key = "select.equip.1"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_CHOICE + 2, .text_key = "select.equip.column.2", .value_key = "select.equip.2"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_CHOICE + 3, .text_key = "select.equip.column.3", .value_key = "select.equip.3"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_CHOICE + 4, .text_key = "select.equip.column.4", .value_key = "select.equip.4"},
};

static const MwuiNode k_equip_bars[UI_SELECT_EQUIP_COLUMNS] = {
    {.kind = MWUI_BAR, .id = SELECT_ID_EQUIP_BAR + 0},
    {.kind = MWUI_BAR, .id = SELECT_ID_EQUIP_BAR + 1},
    {.kind = MWUI_BAR, .id = SELECT_ID_EQUIP_BAR + 2},
    {.kind = MWUI_BAR, .id = SELECT_ID_EQUIP_BAR + 3},
    {.kind = MWUI_BAR, .id = SELECT_ID_EQUIP_BAR + 4},
};

static const MwuiNode k_equip_rows_all[] = {
    {.kind = MWUI_LABEL, .text_key = "select.equip.player"},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(k_equip_rows)},
    {.kind = MWUI_GRID, .columns = UI_SELECT_EQUIP_COLUMNS, MWUI_CHILDREN(k_equip_bars)},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_EQUIP_CONFIRM, .text_key = "select.confirm"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_EQUIP_BACK, .text_key = "select.back"},
};

static const MwuiNode k_equip_body[] = {
    {.kind = MWUI_PANEL, .weight = 1.0f, .stretch = 1, MWUI_CHILDREN(k_equip_rows_all)},
    {.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_EQUIP_VIEW, .skin = MWUI_SKIN_FRAME_INSET},
};

static const MwuiNode k_equip_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_equip_body)};

/* ---- join options, owner 12 ------------------------------------------------------------------------------------- */

static const MwuiNode k_join_body[] = {
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_JOIN_RANK, .text_key = "select.join.rank", .value_key = "select.rank"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_JOIN_MODEL, .text_key = "select.join.model", .value_key = "select.model"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_RANDOM, .text_key = "select.join.random"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_ACCEPT, .text_key = "select.confirm"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_BACK, .text_key = "select.back"},
};

static const MwuiNode k_join_root = {.kind = MWUI_PANEL, .weight = 1.0f, MWUI_CHILDREN(k_join_body)};

/* ---- words and levels ------------------------------------------------------------------------------------------- */

typedef struct {
    const char *key;
    int rom_id;        /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text;  /* the port label, only when rom_id is 0 */
} SelectWord;

/* The words below with rom_id 0 are port words: the cartridge's string table holds no such text. Weapon loadout (8) has no
 * CONFIRM, ARMOR, UTILITY, PRIMARY WEAPON, SECONDARY WEAPON or GADGET string and join options (12) has no BOT RANK, BOT
 * MODEL or RANDOMIZE string. The closest cartridge strings (CONTINUE, RANDOMLY, SCENARIO) say something else. */
static const SelectWord k_words[] = {
    {"select.back", ROM_TEXT_GO_BACK, nullptr},
    {"select.confirm", 0, "CONFIRM"},
    {"select.player.0", ROM_TEXT_PLAYER_1, nullptr},
    {"select.player.1", ROM_TEXT_PLAYER_2, nullptr},
    {"select.player.2", ROM_TEXT_PLAYER_3, nullptr},
    {"select.player.3", ROM_TEXT_PLAYER_4, nullptr},
    {"select.equip.column.0", 0, "ARMOR"},
    {"select.equip.column.1", 0, "UTILITY"},
    {"select.equip.column.2", 0, "PRIMARY WEAPON"},
    {"select.equip.column.3", 0, "SECONDARY WEAPON"},
    {"select.equip.column.4", 0, "GADGET"},
    {"select.join.rank", 0, "BOT RANK"},
    {"select.join.model", 0, "BOT MODEL"},
    {"select.join.random", 0, "RANDOMIZE"},
};

/**
 * Reads the digit that ends a key such as select.name.2 once its prefix matched.
 * @param key Full text key.
 * @param prefix Prefix with its trailing dot.
 * @param count Number of valid indices.
 * @return The index, or -1 when the prefix or the digit does not match.
 */
static int select_key_index(const char *key, const char *prefix, int count) {
    const size_t length = strlen(prefix);
    if (strncmp(key, prefix, length) != 0 || key[length] < '0' || key[length + 1] != '\0') {
        return -1;
    }
    const int index = key[length] - '0';
    return index < count ? index : -1;
}

/**
 * Answers the words of a select text key.
 * @param user The select state.
 * @param key Text key a node names.
 * @return The text, or nullptr for a key the select screens do not know.
 */
static const char *select_text(void *user, const char *key) {
    const UI_SelectState *state = user;
    if (!state || !key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof(k_words) / sizeof(k_words[0]); i++) {
        if (strcmp(key, k_words[i].key) == 0) {
            return k_words[i].rom_id ? RomText(k_words[i].rom_id) : k_words[i].text;
        }
    }
    if (strcmp(key, "select.equip.player") == 0) {
        static const int players[UI_SELECT_PLAYERS] = {ROM_TEXT_PLAYER_1, ROM_TEXT_PLAYER_2, ROM_TEXT_PLAYER_3,
                                                       ROM_TEXT_PLAYER_4};
        return state->player >= 0 && state->player < UI_SELECT_PLAYERS ? RomText(players[state->player]) : nullptr;
    }
    int index = select_key_index(key, "select.name.", UI_SELECT_PLAYERS);
    if (index >= 0) {
        return state->character_name[index];
    }
    index = select_key_index(key, "select.phase.", UI_SELECT_PLAYERS);
    if (index >= 0) {
        return state->character_phase[index];
    }
    index = select_key_index(key, "select.equip.", UI_SELECT_EQUIP_COLUMNS);
    if (index >= 0) {
        return state->equip_name[index];
    }
    if (strcmp(key, "select.rank") == 0) {
        return state->join_rank;
    }
    if (strcmp(key, "select.model") == 0) {
        return state->join_model;
    }
    return nullptr;
}

/**
 * Answers the level of a bar node.
 * @param user The select state.
 * @param id Node id of the bar.
 * @return Level from 0 to 1, 0 for an id that is no bar.
 */
static float select_level(void *user, int id) {
    const UI_SelectState *state = user;
    if (!state) {
        return 0.0f;
    }
    if (id >= SELECT_ID_READY_BAR && id < SELECT_ID_READY_BAR + UI_SELECT_PLAYERS) {
        return state->ready[id - SELECT_ID_READY_BAR];
    }
    if (id >= SELECT_ID_EQUIP_BAR && id < SELECT_ID_EQUIP_BAR + UI_SELECT_EQUIP_COLUMNS) {
        return state->equip_level[id - SELECT_ID_EQUIP_BAR];
    }
    return 0.0f;
}

/* ---- builds ----------------------------------------------------------------------------------------------------- */

/**
 * Picks the row a build focuses. An open passes no row and starts on the first one, a refresh passes the row under the
 * cursor and keeps it.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @param first The row an open starts on.
 */
static void select_keep_focus(int *focus_id, int first) {
    if (*focus_id == 0) {
        *focus_id = first;
    }
}

static const MwuiNode *select_build_character(void *state, int *focus_id) {
    (void)state;
    select_keep_focus(focus_id, UI_SELECT_ID_CHARACTER_CHOICE);
    return &k_character_root;
}

static const MwuiNode *select_build_equipment(void *state, int *focus_id) {
    (void)state;
    select_keep_focus(focus_id, UI_SELECT_ID_EQUIP_CHOICE);
    return &k_equip_root;
}

static const MwuiNode *select_build_join(void *state, int *focus_id) {
    (void)state;
    select_keep_focus(focus_id, UI_SELECT_ID_JOIN_RANK);
    return &k_join_root;
}

/**
 * The tree an owner of this slice builds, for the viewport query.
 * @param owner Screen owner.
 * @return The root, or nullptr for an owner the slice does not hold.
 */
static const MwuiNode *select_root(int owner) {
    switch (owner) {
    case UI_SELECT_OWNER_CHARACTER:
        return &k_character_root;
    case UI_SELECT_OWNER_EQUIPMENT:
        return &k_equip_root;
    default:
        return nullptr;
    }
}

/**
 * The one select state both sides share.
 * @return The state, never null.
 */
UI_SelectState *UI_SelectStateGet(void) {
    return &s_state;
}

/**
 * Solves the tree of a select screen and answers where one node lies.
 * @param owner Screen owner of this slice.
 * @param node_id Id of the node to find.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the node rectangle in target pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_INVALID.
 */
int UI_SelectViewportRect(int owner, int node_id, float target_w, float target_h, MwuiRect *out) {
    const MwuiNode *root = select_root(owner);
    if (!out || target_w <= 0.0f || target_h <= 0.0f) {
        return MOTECH_ERR_INVALID;
    }
    if (!root) {
        return MOTECH_ERR_NOT_FOUND;
    }
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    float scale = 0.0f;
    const MwuiTheme *theme = mwui_theme_shared();
    const int count = UI_ConsoleSolve(root, theme, theme->design_h, true, target_w, target_h, boxes, UI_SCENE_MAX_BOXES,
                                      &scale);
    if (count < 0) {
        return MOTECH_ERR_INVALID;
    }
    for (int i = 0; i < count; i++) {
        if (boxes[i].node->kind == MWUI_VIEWPORT && boxes[i].node->id == node_id) {
            *out = boxes[i].rect;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Registers one select screen and stops the whole registration on the first refusal.
 * @param owner Screen owner.
 * @param name Screen name.
 * @param build Tree builder.
 * @return MOTECH_OK or the registry refusal.
 */
static int select_register(int owner, int backdrop, const char *name, const MwuiNode *(*build)(void *, int *)) {
    const UI_ScreenDef def = {.owner = owner,
                              .backdrop = backdrop,
                              .layer = UI_LAYER_MENU,
                              .name = name,
                              .build = build,
                              .text = select_text,
                              .level = select_level,
                              .state = &s_state};
    char why[96];
    int status = UI_ScreenCheck(&def, why, sizeof(why));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "select screen %d refused: %s\n", owner, why);
        return status;
    }
    status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "select screen %d not registered: status %d\n", owner, status);
    }
    return status;
}

/** Registers character select, equipment select and join options. */
void UI_ScreensSelect(void) {
    s_state.owner = UI_SELECT_OWNER_CHARACTER;
    (void)select_register(UI_SELECT_OWNER_CHARACTER, UI_BACKDROP_CONSOLE_WIDE, "Character select",
                          select_build_character);
    (void)select_register(UI_SELECT_OWNER_EQUIPMENT, UI_BACKDROP_CONSOLE_WIDE, "Equipment and weapon select",
                          select_build_equipment);
    (void)select_register(UI_SELECT_OWNER_JOIN, UI_BACKDROP_ROCK, "Alternate player setup", select_build_join);
}
