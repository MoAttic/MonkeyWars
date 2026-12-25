/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character select (7), equipment select (8) and join options (12) as UI_Scene trees.
 *
 * Character and equipment select are cartridge pages: two steel consoles, the glass between them and a bay and a rack for
 * each of four seats. Every box is in cells of the menu grid, read from pages 7 and 8 of the menu resource archive. The game
 * renders the 3D characters and items into the MWUI_VIEWPORT nodes.
 */
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/mwui_menu.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"

static UI_SelectState s_state;

/** The slots of a rack, and the most nodes one page of a select tree builds. */
enum { RACK_SLOTS = 6, PAGE_NODES_MAX = 120 };
/** The alpha of a badge out of the cursor, of one under it and of the name of an item. */
enum { BADGE_ALPHA_IDLE = 35, BADGE_ALPHA_CHOSEN = 255, ITEM_NAME_ALPHA = 150 };
/** Seats 1 and 3 have the right console. */
static bool seat_is_right(int seat) {
    return seat % 2 != 0;
}

/** Seats 2 and 3 have the lower bays. */
static bool seat_is_lower(int seat) {
    return seat >= 2;
}

/** A page a build fills, its nodes kept as long as its scene. */
typedef struct PageNodes {
    MwuiNode node[PAGE_NODES_MAX];
    int count;
} PageNodes;

/** The bay of each seat. */
static const MwuiCells k_bay[UI_SELECT_PLAYERS] = {{18, 15, 34, 79}, {232, 15, 35, 79}, {18, 128, 34, 79}, {232, 128, 35, 79}};
/** The words of a free seat. */
static const MwuiCells k_free[UI_SELECT_PLAYERS] = {{26, 47, 21, 12}, {241, 47, 21, 12}, {26, 160, 21, 12}, {242, 160, 21, 12}};
/** The room the item of each seat turns in, above its name. */
static const MwuiCells k_item[UI_SELECT_PLAYERS] = {{103, 8, 79, 45}, {103, 51, 79, 45}, {103, 92, 79, 45}, {103, 132, 79, 45}};
static const float k_item_name_y[UI_SELECT_PLAYERS] = {53, 96, 137, 177};
static const float k_dot_y[UI_SELECT_PLAYERS] = {46, 88, 130, 170};

/** The steel and the glass both pages share. */
#define SELECT_CONSOLES                                                                                                 \
    PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217), PAGE_PICTURE(UI_ART_CONSOLE_RIGHT, 182, 2, 100, 217)

static const MwuiNode k_glass[] = {
    PAGE_SCREEN_GLASS(90, 105),
};

static const MwuiNode k_consoles[] = {
    SELECT_CONSOLES,
    PAGE_PICTURE(UI_ART_RACK_LEFT_UPPER, 52, 13, 33, 83),
    PAGE_PICTURE(UI_ART_RACK_LEFT_LOWER, 52, 126, 33, 81),
    PAGE_PICTURE(UI_ART_RACK_RIGHT_UPPER, 199, 13, 33, 83),
    PAGE_PICTURE(UI_ART_RACK_RIGHT_LOWER, 199, 126, 33, 81),
};

/**
 * Adds a node to a page. A page with no room left is a defect of the tables above and stops the build.
 * @param page The page.
 * @param node The node.
 */
static void add(PageNodes *page, MwuiNode node) {
    if (page->count < PAGE_NODES_MAX) {
        page->node[page->count] = node;
    }
    page->count++;
}

/**
 * Builds a stretched picture.
 * @param key The archive picture.
 * @param cells Its box.
 * @param alpha The draw alpha.
 * @return The node.
 */
static MwuiNode picture(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells};
}

/**
 * Finds the box of a rack slot.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 * @return The box of the plate that covers the slot.
 */
static MwuiCells slot_cells(int seat, int slot) {
    static const float upper[RACK_SLOTS + 1] = {13, 27, 40, 53, 67, 81, 95}, lower[RACK_SLOTS + 1] = {126, 139, 153, 166, 180, 194, 208};
    const float *y = seat_is_lower(seat) ? lower : upper;
    return (MwuiCells){seat_is_right(seat) ? 199.0f : 52.0f, y[slot], 33, y[slot + 1] - y[slot]};
}

/**
 * Finds the box of the badge in a rack slot.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 * @return The box.
 */
static MwuiCells badge_cells(int seat, int slot) {
    const MwuiCells at = slot_cells(seat, slot);
    return (MwuiCells){seat_is_right(seat) ? 201.0f : 57.0f, at.y + 2, 26, 10};
}

/**
 * Covers a rack slot with its steel plate.
 * @param page The page.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 */
static void add_plate(PageNodes *page, int seat, int slot) {
    static const char *const plates[UI_SELECT_PLAYERS][RACK_SLOTS] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_RIGHT_UPPER,
                                                                      UI_ART_PLATES_LEFT_LOWER, UI_ART_PLATES_RIGHT_LOWER};
    add(page, picture(plates[seat][slot], slot_cells(seat, slot), 0));
}

/**
 * Adds the bay of a seat: the box the game draws the character into, or the glass and the dots of a free seat.
 * @param page The page.
 * @param seat The seat.
 * @param seated Whether a player has the seat.
 * @param view The id of the 3D box of seat 0.
 */
static void add_bay(PageNodes *page, int seat, bool seated, int view) {
    if (seated) {
        add(page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = view + seat, .window = 1, .cells = k_bay[seat]});
        return;
    }
    const MwuiCells bay = k_bay[seat];
    const MwuiNode glass[] = {PAGE_BAY_GLASS(bay.x, bay.y, bay.w, bay.h)};
    for (size_t i = 0; i < sizeof glass / sizeof glass[0]; i++) {
        add(page, glass[i]);
    }
    add(page, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.free", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                         .align = MWUI_ALIGN_LEFT, .cells = k_free[seat]});
}

/**
 * Closes a page over its nodes.
 * @param page The page.
 * @return The node, or a node with no kind the layout takes when the page ran out of room.
 */
static MwuiNode page_of(const PageNodes *page) {
    if (page->count > PAGE_NODES_MAX) {
        (void)fprintf(stderr, "select: a page of %d nodes is past %d\n", page->count, PAGE_NODES_MAX);
        return (MwuiNode){.kind = MWUI_GRID}; /* a grid with no columns does not solve */
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = page->node, .child_count = page->count};
}

/* ---- character select, owner 7 ---------------------------------------------------------------------------------- */

/** One character of the grid, in roster order: its picture and the cell it stands in. */
static const struct {
    const char *portrait;
    float x, y;
} k_roster[UI_SELECT_ROSTER] = {
    {"0035", 33, 34},  {"0022", 2, 68},  {"0029", 33, 0},   {"0026", 64, 0},   {"0020", 64, 102}, {"0032", 64, 68},
    {"0023", 64, 34},  {"0027", 33, 102}, {"0025", 2, 136}, {"0024", 2, 0},    {"0028", 2, 34},   {"0033", 33, 136},
    {"0034", 2, 170},  {"0031", 33, 170}, {"0021", 64, 170}, {"0030", 2, 102}, {"0036", 64, 136},
};
/** The corner of the portrait grid, its columns and rows. */
enum { GRID_X = 96, GRID_Y = 10, GRID_COLUMNS = 3, GRID_ROWS = 6, GRID_CELL_W = 31, GRID_CELL_H = 34, PORTRAIT_W = 27, PORTRAIT_H = 30 };

static const MwuiNode k_character_straps[] = {
    PAGE_WORDS("select.skins", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 30, 108, 33, 9),
    PAGE_WORDS("select.skins", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 33, 9),
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_COSTUME, .bare = 1, .cells = {28, 104, 50, 14}},
};

/**
 * Builds the portrait grid: its empty cells, a portrait for every character the player may choose, the question mark and
 * the cursor of each seat, on its character or on the question mark.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_grid(const UI_SelectState *state) {
    static const char *const cursors[UI_SELECT_PLAYERS] = UI_ART_CURSORS;
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < GRID_COLUMNS * GRID_ROWS; i++) {
        const int column = i % GRID_COLUMNS;
        const int row = i / GRID_COLUMNS;
        add(&page, picture(UI_ART_CELL,
                           (MwuiCells){(float)(GRID_X + GRID_CELL_W * column), (float)(GRID_Y - 2 + GRID_CELL_H * row),
                                       GRID_CELL_W, GRID_CELL_H},
                           80));
    }
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        if (!state->open[i]) {
            continue;
        }
        const MwuiCells at = {GRID_X + k_roster[i].x, GRID_Y + k_roster[i].y, PORTRAIT_W, PORTRAIT_H};
        add(&page, picture(k_roster[i].portrait, at, 0));
        add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_CELL + i, .bare = 1, .cells = at});
    }
    const MwuiCells random = {GRID_X + 33, GRID_Y + 68, PORTRAIT_W, PORTRAIT_H};
    add(&page, picture(UI_ART_PORTRAIT_RANDOM, random, 0));
    add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_RANDOM, .bare = 1, .cells = random});
    for (int i = UI_SELECT_PLAYERS - 1; i >= 0; i--) {
        const UI_SelectSeat *seat = &state->seat[i];
        if (seat->seated && seat->cell >= 0 && seat->cell < UI_SELECT_ROSTER) {
            const bool asks = state->cursor[i] == UI_SELECT_ID_CHARACTER_RANDOM;
            const float x = asks ? random.x : GRID_X + k_roster[seat->cell].x;
            const float y = asks ? random.y : GRID_Y + k_roster[seat->cell].y;
            add(&page, picture(cursors[i], (MwuiCells){x - 2, y - 2, GRID_CELL_W, GRID_CELL_H}, 0));
        }
    }
    return page_of(&page);
}

/**
 * Builds the bays and the racks of the seats. The badges of the costumes a seat may wear stand at the end of its rack next
 * to the strap and every other slot is covered.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_seats(const UI_SelectState *state) {
    static const char *const badges[UI_SELECT_PLAYERS][UI_SELECT_COSTUMES] = UI_ART_COSTUMES;
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectSeat *seat = &state->seat[i];
        add_bay(&page, i, seat->seated, UI_SELECT_ID_CHARACTER_VIEW);
        for (int slot = 0; slot < RACK_SLOTS; slot++) {
            const int costume = seat_is_lower(i) ? slot : RACK_SLOTS - 1 - slot;
            if (!seat->seated || costume >= seat->costumes || costume >= UI_SELECT_COSTUMES) {
                add_plate(&page, i, slot);
                continue;
            }
            add(&page, picture(badges[i][costume], badge_cells(i, slot),
                               costume == seat->costume ? BADGE_ALPHA_CHOSEN : BADGE_ALPHA_IDLE));
        }
    }
    return page_of(&page);
}

/**
 * Finds the row the cursor of a player stands on. A player who confirmed keeps a cursor, which only takes the confirm back.
 * @param state The select state.
 * @param seat The player.
 * @return The row, or 0 for a player who has no seat.
 */
static int character_focus(void *state, int seat) {
    const UI_SelectState *select = state;
    if (seat < 0 || seat >= UI_SELECT_PLAYERS || !select->seat[seat].seated) {
        return UI_SELECT_ID_NONE;
    }
    return select->cursor[seat] != UI_SELECT_ID_NONE ? select->cursor[seat]
                                                     : UI_SELECT_ID_CHARACTER_CELL + select->seat[seat].cell;
}

/**
 * Builds character select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_character(void *state, int *focus_id) {
    static MwuiNode pages[5];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_CHARACTER, select);
    *focus_id = character_focus(select, 0);
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    pages[1] = build_grid(select);
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_consoles)};
    pages[3] = build_seats(select);
    pages[4] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_character_straps)};
    root = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(pages)};
    return &root;
}

/* ---- equipment select, owner 8 ---------------------------------------------------------------------------------- */

/** The wire from a rack slot to the item: a straight piece at the rack and the slope to the item. */
typedef struct Wire {
    MwuiCells straight;
    const char *slope; /* nullptr for a wire that runs straight */
    MwuiCells bent;
} Wire;

static const Wire k_wires[UI_SELECT_PLAYERS][UI_SELECT_EQUIP_COLUMNS] = {
    {{{85, 19, 23, 4}, "0040", {107, 19, 35, 32}},
     {{85, 32, 23, 4}, "0064", {108, 33, 34, 17}},
     {{85, 45, 22, 4}, "0186", {107, 45, 34, 4}},
     {{85, 59, 23, 4}, "0089", {107, 48, 34, 13}},
     {{85, 72, 23, 4}, "0052", {107, 48, 34, 26}}},
    {{{177, 19, 22, 4}, "0017", {142, 19, 35, 72}},
     {{177, 32, 22, 4}, "0018", {142, 32, 35, 58}},
     {{177, 46, 22, 4}, "0037", {142, 47, 35, 44}},
     {{177, 59, 22, 4}, "0050", {144, 60, 34, 30}},
     {{177, 72, 22, 4}, "0065", {144, 73, 35, 17}}},
    {{{85, 132, 54, 4}, nullptr, {0}},
     {{85, 145, 23, 4}, "0068", {107, 132, 35, 15}},
     {{85, 158, 23, 4}, "0049", {108, 130, 35, 30}},
     {{85, 172, 23, 4}, "0038", {107, 132, 35, 43}},
     {{85, 185, 23, 4}, "0019", {107, 131, 35, 56}}},
    {{{175, 132, 23, 4}, "0039", {141, 133, 35, 42}},
     {{176, 145, 22, 4}, "0051", {142, 146, 35, 28}},
     {{176, 159, 22, 4}, "0076", {142, 160, 35, 14}},
     {{142, 172, 56, 4}, nullptr, {0}},
     {{176, 186, 22, 4}, "0066", {141, 173, 35, 15}}},
};

/** The image keys of the badges, four digits and an end mark each. */
static char s_badge_keys[UI_SELECT_PLAYERS][UI_SELECT_EQUIP_COLUMNS][8];

static const MwuiNode k_equip_straps[] = {
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 19, 108, 44, 9),
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 44, 9),
};

/**
 * Builds the bays and the racks of the seats: the badge of the item in each column and OK in the last slot. The rack of a
 * player who chooses takes the cursor of that player alone.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_racks(const UI_SelectState *state) {
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectLoadout *loadout = &state->loadout[i];
        add_bay(&page, i, loadout->seated, UI_SELECT_ID_EQUIP_VIEW);
        for (int slot = 0; slot < RACK_SLOTS; slot++) {
            const bool ok = slot == UI_SELECT_EQUIP_COLUMNS;
            if (!loadout->seated || (loadout->fixed && !ok)) {
                add_plate(&page, i, slot);
                continue;
            }
            const char *key = UI_ART_OK;
            if (!ok) {
                (void)snprintf(s_badge_keys[i][slot], sizeof s_badge_keys[i][slot], "%04d", loadout->badge[slot]);
                key = s_badge_keys[i][slot];
            }
            const MwuiCells at = badge_cells(i, slot);
            add(&page, (MwuiNode){.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = at});
            add(&page, picture(key, at, slot == loadout->column || !loadout->choosing ? BADGE_ALPHA_CHOSEN : BADGE_ALPHA_IDLE));
            if (loadout->choosing) {
                add(&page, (MwuiNode){.kind = ok ? MWUI_BUTTON : MWUI_CHOICE, .id = UI_SelectEquipRow(i, slot), .bare = 1,
                                      .seat = i + 1, .cells = slot_cells(i, slot)});
            }
        }
    }
    return page_of(&page);
}

/**
 * Builds what stands between the consoles: the dot of a seat with no item in hand, and for a player who chooses the wire
 * from the slot under the cursor, the room of the 3D item and its name.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_items(const UI_SelectState *state) {
    static const char *const names[UI_SELECT_PLAYERS] = {"select.item.0", "select.item.1", "select.item.2", "select.item.3"};
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectLoadout *loadout = &state->loadout[i];
        if (!loadout->choosing || loadout->fixed || loadout->column < 0 || loadout->column >= UI_SELECT_EQUIP_COLUMNS) {
            add(&page, picture(UI_ART_DOT, (MwuiCells){138, k_dot_y[i], 6, 6}, ITEM_NAME_ALPHA));
            continue;
        }
        const Wire *wire = &k_wires[i][loadout->column];
        add(&page, picture(UI_ART_WIRE, wire->straight, ITEM_NAME_ALPHA));
        if (wire->slope) {
            add(&page, picture(wire->slope, wire->bent, ITEM_NAME_ALPHA));
        }
        add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = names[i], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                              .align = MWUI_ALIGN_CENTRE, .alpha = ITEM_NAME_ALPHA, .cells = {103, k_item_name_y[i], 79, 13}});
        add(&page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_EQUIP_ITEM_VIEW + i, .cells = k_item[i]});
    }
    return page_of(&page);
}

/**
 * Finds the slot the cursor of a player stands on. A player who confirmed keeps a cursor, which only takes the confirm back.
 * @param state The select state.
 * @param seat The player.
 * @return The row, or 0 for a player who has no seat.
 */
static int equipment_focus(void *state, int seat) {
    const UI_SelectState *select = state;
    if (seat < 0 || seat >= UI_SELECT_PLAYERS || !select->loadout[seat].seated) {
        return UI_SELECT_ID_NONE;
    }
    const UI_SelectLoadout *loadout = &select->loadout[seat];
    return UI_SelectEquipRow(seat, loadout->fixed ? UI_SELECT_EQUIP_COLUMNS : loadout->column);
}

/**
 * Builds equipment select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_equipment(void *state, int *focus_id) {
    static MwuiNode pages[5];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_EQUIPMENT, select);
    *focus_id = equipment_focus(select, 0);
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_consoles)};
    pages[2] = build_racks(select);
    pages[3] = build_items(select);
    pages[4] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_equip_straps)};
    root = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(pages)};
    return &root;
}

/* ---- join options, owner 12 ------------------------------------------------------------------------------------- */

static const MwuiNode k_join_body[] = {
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_JOIN_BOT, .text_key = "select.join.bot", .value_key = "select.bot"},
    {.kind = MWUI_CHOICE, .id = UI_SELECT_ID_JOIN_MODEL, .text_key = "select.join.model", .value_key = "select.model"},
    {.kind = MWUI_LABEL, .text_key = "select.rank"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_RANDOM, .text_key = "select.join.random"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_ACCEPT, .text_key = "select.confirm"},
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_BACK, .text_key = "select.back"},
};

static const MwuiNode k_join_root = {.kind = MWUI_PANEL, .weight = 1.0f, MWUI_CHILDREN(k_join_body)};

/**
 * Builds the join options, which keep the row under the cursor over a refresh.
 * @param state The select state.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root.
 */
static const MwuiNode *select_build_join(void *state, int *focus_id) {
    G_SelectSnapshot(UI_SELECT_OWNER_JOIN, state);
    if (*focus_id == 0) {
        *focus_id = UI_SELECT_ID_JOIN_BOT;
    }
    return &k_join_root;
}

/* ---- words ------------------------------------------------------------------------------------------------------- */

typedef struct {
    const char *key;
    int rom_id;        /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text;  /* the port label, only when rom_id is 0 */
} SelectWord;

/* The words below with rom_id 0 are port words: the cartridge's string table holds no such text for the join options. */
static const SelectWord k_words[] = {
    {"select.back", ROM_TEXT_GO_BACK, nullptr},     {"select.confirm", 0, "CONFIRM"},
    {"select.skins", ROM_TEXT_SKINS, nullptr},      {"select.default", ROM_TEXT_DEFAULT, nullptr},
    {"select.free", ROM_TEXT_FREE_SEAT, nullptr},   {"select.join.bot", 0, "BOT"},
    {"select.join.model", 0, "CHARACTER"},          {"select.join.random", 0, "RANDOMIZE"},
};

/**
 * Answers the words of a select text key.
 * @param user The select state.
 * @param key Text key a node names.
 * @return The text, or nullptr for a key the select screens do not know.
 */
static const char *select_text(void *user, const char *key) {
    const UI_SelectState *state = user;
    static const char item[] = "select.item.";
    if (!state || !key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof(k_words) / sizeof(k_words[0]); i++) {
        if (strcmp(key, k_words[i].key) == 0) {
            return k_words[i].rom_id ? RomText(k_words[i].rom_id) : k_words[i].text;
        }
    }
    if (strncmp(key, item, sizeof item - 1) == 0) {
        const int seat = key[sizeof item - 1] - '0';
        return seat >= 0 && seat < UI_SELECT_PLAYERS && key[sizeof item] == '\0' ? state->loadout[seat].item : nullptr;
    }
    if (strcmp(key, "select.bot") == 0) {
        return state->join_bot;
    }
    if (strcmp(key, "select.rank") == 0) {
        return state->join_rank;
    }
    if (strcmp(key, "select.model") == 0) {
        return state->join_model;
    }
    return nullptr;
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_state;
}

int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    static const struct {
        int first;
        const MwuiCells *cells;
    } views[] = {{UI_SELECT_ID_CHARACTER_VIEW, k_bay}, {UI_SELECT_ID_EQUIP_VIEW, k_bay}, {UI_SELECT_ID_EQUIP_ITEM_VIEW, k_item}};
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        if (node_id < views[i].first || node_id >= views[i].first + UI_SELECT_PLAYERS) {
            continue;
        }
        *out = mwui_page_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, views[i].cells[node_id - views[i].first]);
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Registers one select screen and names a refusal.
 * @param owner Screen owner.
 * @param name Screen name.
 * @param build Tree builder.
 * @param seat_focus Finds the cursor of each player, or nullptr for a screen with one cursor.
 * @return MOTECH_OK or the registry refusal.
 */
static int select_register(int owner, const char *name, const MwuiNode *(*build)(void *, int *),
                           int (*seat_focus)(void *, int)) {
    const UI_ScreenDef def = {.owner = owner,
                              .backdrop = UI_BACKDROP_ROCK,
                              .layer = UI_LAYER_MENU,
                              .name = name,
                              .build = build,
                              .text = select_text,
                              .state = &s_state,
                              .seat_focus = seat_focus};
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
    (void)select_register(UI_SELECT_OWNER_CHARACTER, "Character select", select_build_character, character_focus);
    (void)select_register(UI_SELECT_OWNER_EQUIPMENT, "Equipment and weapon select", select_build_equipment, equipment_focus);
    (void)select_register(UI_SELECT_OWNER_JOIN, "Bot configuration", select_build_join, nullptr);
}
