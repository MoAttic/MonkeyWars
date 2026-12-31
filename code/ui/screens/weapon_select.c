/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Weapon select. See weapon_select.h.
 */
#include "ui/screens/weapon_select.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_rack.h"
#include "ui/screens/select_state.h"
#include "ui/screens/steel_tile.h"
#include "ui/ui_screen.h"
#include "ui/weapon_icon.h"

/** The slots are the items of a player and OK. */
static_assert(UI_SELECT_EQUIP_ROWS == RACK_ROWS, "every row has a slot of the rack");

/* ---- the rack --------------------------------------------------------------------------------------------------- */

/** The lights under the tiles of a rack, column by column: the melee weapon, bullets, energy and explosives, as 0xRRGGBB. */
static const uint32_t k_ammunition[UI_SELECT_EQUIP_COLUMNS] = {STEEL_AMBER, 0x5C93D6, 0x5C93D6, 0x74B84E, 0x74B84E, 0xD0603C};
/** The darkness over the bay of a player who waits for the turn. */
enum { WAITING_DIM = 150 };
/** A weapon tile is narrower than its slot and stands at the inner edge of the rack. Its icon stands in the middle of it. */
static constexpr float TILE_WIDE = 30.0f, TILE_ICON_WIDE = 22.4f, TILE_ICON_HIGH = 8.6f;

/** What each place of a rack shows from the top down: an equipment column, UI_SELECT_EQUIP_COLUMNS for OK or PLACE_BARE. */
typedef struct RackPlaces {
    int slot[RACK_ROWS];
} RackPlaces;
/** A place that shows no column. It is covered and takes no cursor. */
enum { PLACE_BARE = -1 };

/**
 * Lays the columns of a loadout out on its rack. A packed one has its weapons from the top down, then the empty columns an owned weapon
 * could fill, and any other one has each column in its own slot. OK stands at the foot of both.
 * @param loadout The loadout.
 * @return The places.
 */
static RackPlaces rack_places(const UI_SelectLoadout *loadout) {
    RackPlaces places;
    int count = 0;
    for (int place = 0; place < RACK_ROWS; place++) {
        places.slot[place] = loadout->packed ? PLACE_BARE : place;
    }
    for (int column = 0; loadout->packed && column < UI_SELECT_EQUIP_COLUMNS; column++) {
        if (loadout->badge[column] >= 0) {
            places.slot[count++] = column;
        }
    }
    for (int column = 0; loadout->packed && column < UI_SELECT_EQUIP_COLUMNS; column++) {
        if (loadout->badge[column] < 0 && loadout->spare[column]) {
            places.slot[count++] = column;
        }
    }
    places.slot[UI_SELECT_EQUIP_COLUMNS] = UI_SELECT_EQUIP_COLUMNS;
    return places;
}

/**
 * Finds the place of a column on the rack of a loadout.
 * @param loadout The loadout.
 * @param column The column, UI_SELECT_EQUIP_COLUMNS for OK.
 * @return The place, or PLACE_BARE for a column the rack does not show.
 */
static int place_of(const UI_SelectLoadout *loadout, int column) {
    const RackPlaces places = rack_places(loadout);
    for (int place = 0; column >= 0 && place < RACK_ROWS; place++) {
        if (places.slot[place] == column) {
            return place;
        }
    }
    return PLACE_BARE;
}

/** The rack of a corner and whose it is. */
typedef struct WeaponRack {
    int corner, player;
    const UI_SelectLoadout *loadout;
    RackPlaces places;
    bool active; /* it is the turn of that player. The rack of one who waits is dark */
    RackFit fit;
} WeaponRack;

/** Finds the box of the tile at a place of a rack. */
static MwuiCells tile_cells(int corner, int place) {
    MwuiCells at = Rack_Slot(corner, place);
    at.x += Rack_CornerOf(corner).right ? 0.0f : at.w - TILE_WIDE;
    at.w = TILE_WIDE;
    return at;
}

/**
 * Adds the tile of a place: the shape of the weapon cut into steel over the light of its column, whoever brings the weapon. The one
 * under the cursor is framed in the colour of the player.
 * @param sheet The sheet.
 * @param rack The rack.
 * @param place The place, whose last one is OK.
 */
static void add_tile(Sheet *sheet, const WeaponRack *rack, int place) {
    static char keys[SELECT_CORNERS][UI_SELECT_EQUIP_COLUMNS][WEAPON_ICON_KEY];
    const UI_SelectLoadout *loadout = rack->loadout;
    const BayView inner = Rack_Inner(rack->corner, rack->fit);
    const int slot = rack->places.slot[place];
    const bool ok = slot == UI_SELECT_EQUIP_COLUMNS, under = rack->active && slot == loadout->column;
    /* once the player is done every tile is in force */
    const MwuiCells at = tile_cells(rack->corner, place);
    SteelTile tile = {.cells = at,
                      .shape = UI_ART_INK_OK,
                      .shape_cells = {at.x + 0.5f * (at.w - TILE_ICON_WIDE), at.y + 0.5f * (at.h - TILE_ICON_HIGH), TILE_ICON_WIDE,
                                      TILE_ICON_HIGH},
                      .lit = under || !loadout->choosing};
    if (!ok) {
        char *key = keys[rack->corner][slot];
        tile.glow = k_ammunition[slot];
        tile.shape = WeaponIcon_Key(loadout->badge[slot], key) ? key : nullptr;
    }
    MwuiNode nodes[STEEL_TILE_NODES], frame[STEEL_FRAME_NODES];
    const int count = SteelTile_Build(&tile, nodes);
    for (int i = 0; i < count; i++) {
        Sheet_Put(sheet, &inner, nodes[i]);
    }
    SteelTile_BuildFrame(tile.cells, Rack_CornerOf(rack->corner).colour, frame);
    for (int i = 0; under && i < STEEL_FRAME_NODES; i++) {
        Sheet_Put(sheet, &inner, frame[i]);
    }
}

/** Tells whether a place of a rack takes the cursor: OK does, and every column on show unless the rack is fixed. */
static bool has_row(const WeaponRack *rack, int place) {
    const int slot = rack->places.slot[place];
    const bool turns = slot != PLACE_BARE && !rack->loadout->fixed;
    return slot == UI_SELECT_EQUIP_COLUMNS || turns;
}

/** Tells whether a place of a rack has a tile: OK does, and every column with a row and a weapon. */
static bool has_tile(const WeaponRack *rack, int place) {
    const int slot = rack->places.slot[place];
    if (slot == UI_SELECT_EQUIP_COLUMNS) {
        return true;
    }
    return has_row(rack, place) && rack->loadout->badge[slot] >= 0;
}

/**
 * Finds the next row above or below a place of a rack.
 * @param rack The rack.
 * @param place The place.
 * @param step -1 to look up, 1 to look down.
 * @return The id of the row, or 0 at the end of the rack.
 */
static int row_beside(const WeaponRack *rack, int place, int step) {
    for (int at = place + step; at >= 0 && at < RACK_ROWS; at += step) {
        if (has_row(rack, at)) {
            return UI_SelectEquipRow(rack->corner, rack->places.slot[at]);
        }
    }
    return 0;
}

/**
 * Adds the row of a place, which takes the cursor of the player whose rack it is alone. Up and down walk the rows of the rack, past the
 * model of the item beside it. A row has the id of its column wherever it stands. A fixed rack has OK alone.
 * @param sheet The sheet.
 * @param rack The rack.
 * @param place The place.
 */
static void add_row(Sheet *sheet, const WeaponRack *rack, int place) {
    static MwuiStep steps[SELECT_CORNERS][RACK_ROWS];
    const BayView inner = Rack_Inner(rack->corner, rack->fit);
    const int slot = rack->places.slot[place];
    const bool ok = slot == UI_SELECT_EQUIP_COLUMNS;
    MwuiStep *step = &steps[rack->corner][place];
    *step = (MwuiStep){.up = row_beside(rack, place, -1), .down = row_beside(rack, place, 1)};
    Sheet_Put(sheet, &inner, (MwuiNode){.kind = ok ? MWUI_BUTTON : MWUI_CHOICE, .id = UI_SelectEquipRow(rack->corner, slot), .bare = 1,
                                        .seat = rack->player + 1, .step = step, .cells = Rack_Slot(rack->corner, place)});
}

/**
 * Adds the places of a rack. One with nothing in it is covered. A bay that closes still lies over them, so only their rows are there.
 * @param sheet The sheet.
 * @param rack The rack.
 */
static void add_slots(Sheet *sheet, const WeaponRack *rack) {
    const bool bare = rack->fit.percent <= BAY_WIDTH_CLASSIC;
    for (int place = 0; place < RACK_ROWS; place++) {
        if (bare && rack->loadout->seated && has_tile(rack, place)) {
            add_tile(sheet, rack, place);
        } else if (bare) {
            Rack_Cover(sheet, rack->corner, place, rack->fit);
        }
        if (rack->active && has_row(rack, place)) {
            add_row(sheet, rack, place);
        }
    }
}

/**
 * Builds the bays and the racks of the corners. The bay of a player who waits for the turn is dimmed.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_racks(const UI_SelectState *state) {
    static Sheet sheet;
    sheet.count = 0;
    const RackFit fit = Rack_Fit();
    const int turn = UI_SelectTurn(state);
    for (int i = 0; i < SELECT_CORNERS; i++) {
        const int player = UI_SelectRackPlayer(state, i);
        const UI_SelectLoadout *loadout = &state->loadout[player];
        const BayView bay = Rack_Bay(i, fit);
        if (loadout->seated && !state->waiting[i]) {
            Rack_Window(&sheet, UI_SELECT_ID_EQUIP_VIEW + i, &bay);
        } else {
            Rack_Free(&sheet, i, &bay);
        }
        if (loadout->seated && loadout->choosing && player != turn) {
            Sheet_Put(&sheet, &bay, (MwuiNode){.kind = MWUI_FILL, .alpha = WAITING_DIM, .cells = bay.cells});
        }
        if (loadout->seated) {
            Rack_Number(&sheet, i, &bay, player + 1);
        }
        add_slots(&sheet, &(const WeaponRack){i, player, loadout, rack_places(loadout), player == turn, fit});
    }
    return Sheet_Close(&sheet);
}

/* ---- the turning model and its wire ----------------------------------------------------------------------------- */

/** What stands between the consoles for each corner: the room its item turns in, the row of its name and that of its dot. */
static const struct {
    MwuiCells room;
    float name_y, dot_y;
} k_stands[SELECT_CORNERS] = {
    {{103, 8, 79, 45}, 53, 46}, {{103, 51, 79, 45}, 96, 88}, {{103, 92, 79, 45}, 137, 130}, {{103, 132, 79, 45}, 177, 170}};
/** The left side of the dots and how large they are, and the cells from a rack to the elbow of a wire. */
static constexpr float DOT_X = 138.0f, DOT_SIDE = 6.0f, ELBOW = 22.0f;
/** The width of the wire, and the alpha of the wire, the dots and the name of an item. */
static constexpr float LEAD_WIDE = 4.0f;
enum { STAND_ALPHA = 150 };

/** Finds the box of the dot of a corner. */
static MwuiCells dot_cells(int corner) {
    return (MwuiCells){DOT_X, k_stands[corner].dot_y, DOT_SIDE, DOT_SIDE};
}

int WeaponSelect_Wire(int corner, MwuiCells icon, float gives, MwuiNode out[WIRE_LEAD_NODES]) {
    const MwuiCells rack = Rack_Slot(corner, 0), dot = dot_cells(corner);
    const bool right = Rack_CornerOf(corner).right;
    const float edge = right ? rack.x : rack.x + rack.w;
    WirePen pen = {.node = out, .room = WIRE_LEAD_NODES, .look = WIRE_LOOK_LEAD, .size = 1.0f, .line = LEAD_WIDE, .alpha = STAND_ALPHA};
    WirePen_Lead(&pen, &(const WireLead){.from = {edge, icon.y + 0.5f * icon.h},
                                         .to = {dot.x + 0.5f * dot.w, dot.y + 0.5f * dot.h},
                                         .elbow = right ? edge - ELBOW : edge + ELBOW,
                                         .gives = gives});
    return pen.count;
}

/**
 * Builds what stands between the consoles: the anchor dot of every corner, and for the player whose turn it is the wire from the
 * place of the slot under the cursor to the dot, the room of the 3D item, which the pointer turns through the items, and its name. A fighter
 * with a fixed kit has the room of its own weapon and the name, with no wire and nothing to turn.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_items(const UI_SelectState *state) {
    static const char *const names[SELECT_CORNERS] = {"select.item.0", "select.item.1", "select.item.2", "select.item.3"};
    static MwuiStep back[SELECT_CORNERS];
    static Sheet sheet;
    sheet.count = 0;
    for (int i = 0; i < SELECT_CORNERS; i++) {
        const int player = UI_SelectRackPlayer(state, i);
        const UI_SelectLoadout *loadout = &state->loadout[player];
        const MwuiCells room = k_stands[i].room;
        Sheet_Put(&sheet, nullptr, Sheet_Image(UI_ART_DOT, dot_cells(i), STAND_ALPHA));
        const int place = place_of(loadout, loadout->column);
        const bool item = !loadout->fixed && place != PLACE_BARE && loadout->column < UI_SELECT_EQUIP_COLUMNS;
        if (player != UI_SelectTurn(state) || !(item || loadout->fixed)) {
            continue;
        }
        MwuiNode wire[WIRE_LEAD_NODES];
        const int pieces = item ? WeaponSelect_Wire(i, Rack_Icon(i, place), Rack_Fit().gives, wire) : 0;
        for (int piece = 0; piece < pieces; piece++) {
            Sheet_Put(&sheet, nullptr, wire[piece]);
        }
        Sheet_Put(&sheet, nullptr, (MwuiNode){.kind = MWUI_LABEL, .text_key = names[i], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                                              .align = MWUI_ALIGN_CENTRE, .alpha = STAND_ALPHA, .cells = {room.x, k_stands[i].name_y, room.w, 13}});
        Sheet_Put(&sheet, nullptr, (MwuiNode){.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_EQUIP_ITEM_VIEW + i, .cells = room});
        if (!item) {
            continue;
        }
        /* The model is a choice as its slot is: a press goes on to the next item, a secondary press goes back and a wheel does both. No
         * direction leads to it, and up and down lead from it back to its slot. */
        const int slot = UI_SelectEquipRow(i, loadout->column);
        back[i] = (MwuiStep){.up = slot, .down = slot};
        Sheet_Put(&sheet, nullptr, (MwuiNode){.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_ITEM_TURN + i, .bare = 1, .press = MWUI_PRESS_KEEPS,
                                              .seat = player + 1, .step = &back[i], .cells = room});
    }
    return Sheet_Close(&sheet);
}

/* ---- the straps ------------------------------------------------------------------------------------------------- */

/**
 * Builds the DEFAULT button of a strap, which belongs to the player whose turn it is.
 * @param side 0 for the left console, 1 for the right one.
 * @param turn The player whose turn it is, or SELECT_NOBODY.
 * @return The page.
 */
static MwuiNode build_default(int side, int turn) {
    static MwuiNode nodes[2][RACK_STRAP_NODES];
    const RackStrap strap = {.words = "select.default", .id = UI_SELECT_ID_EQUIP_DEFAULT, .seat = turn + 1};
    return Rack_Strap(&strap, side, nodes[side]);
}

/* ---- the page --------------------------------------------------------------------------------------------------- */

/**
 * Finds the slot the cursor of a player stands on. A player who confirmed keeps a cursor, which only takes the confirm back.
 * @param state The select state.
 * @param seat The player.
 * @return The row, or 0 for a player who has no seat and for one who waits for the turn.
 */
static int weapon_focus(void *state, int seat) {
    const UI_SelectState *select = state;
    if (seat < 0 || seat >= UI_SELECT_PLAYERS || !select->loadout[seat].seated) {
        return UI_SELECT_ID_NONE;
    }
    const UI_SelectLoadout *loadout = &select->loadout[seat];
    if (loadout->choosing && seat != UI_SelectTurn(select)) {
        return UI_SELECT_ID_NONE;
    }
    const int column = loadout->fixed ? UI_SELECT_EQUIP_COLUMNS : loadout->column;
    return place_of(loadout, column) != PLACE_BARE ? UI_SelectEquipRow(Rack_CornerOf(seat).index, column) : UI_SELECT_ID_NONE;
}

/**
 * Finds whose rack the input of a player turns. For one person every pad is that person's, as on Player Select. While a bot plays
 * Player 2 the first player chooses for it once the own choice stands.
 */
static int weapon_driven(void *state, int player) {
    const UI_SelectState *select = state;
    int people = 0;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        people += select->loadout[i].seated && !(select->second_is_bot && i == UI_SELECT_SECOND);
    }
    const int hand = people == 1 ? 0 : player;
    const bool for_bot = select->second_is_bot && hand == 0 && !select->loadout[0].choosing;
    return for_bot && select->loadout[UI_SELECT_SECOND].choosing ? UI_SELECT_SECOND : hand;
}

/**
 * Builds weapon select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *build_weapons(void *state, int *focus_id) {
    static MwuiNode pages[7];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_EQUIPMENT, select);
    Rack_Take(UI_SELECT_OWNER_EQUIPMENT, BAY_WIDTH_CLASSIC);
    *focus_id = weapon_focus(select, weapon_driven(select, 0));
    pages[0] = Rack_Glass(Rack_Fit());
    Rack_Consoles(Rack_Fit(), &pages[1]);
    pages[3] = build_racks(select);
    pages[4] = build_items(select);
    pages[5] = build_default(0, UI_SelectTurn(select));
    pages[6] = build_default(1, UI_SelectTurn(select));
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_rack_page, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(pages)};
    return &root;
}

/**
 * Answers the words of weapon select.
 * @param user The select state.
 * @param key Text key a node names.
 * @return The text, or nullptr for a key the page does not know.
 */
static const char *weapon_text(void *user, const char *key) {
    static const char item[] = "select.item.";
    const UI_SelectState *state = user;
    if (!state || !key) {
        return nullptr;
    }
    if (strcmp(key, "select.default") == 0) {
        return RomText(ROM_TEXT_DEFAULT);
    }
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strncmp(key, item, sizeof item - 1) != 0) {
        return Rack_Text(key);
    }
    const char *digit = key + sizeof item - 1;
    const int corner = digit[0] - '0';
    if (corner < 0 || corner >= SELECT_CORNERS || digit[1] != '\0') {
        return nullptr;
    }
    const char *name = state->loadout[UI_SelectRackPlayer(state, corner)].item;
    return memchr(name, '\0', UI_SELECT_TEXT) ? name : nullptr;
}

void WeaponSelect_Register(void) {
    const UI_ScreenDef def = {.owner = UI_SELECT_OWNER_EQUIPMENT,
                              .backdrop = UI_BACKDROP_BLACK,
                              .layer = UI_LAYER_MENU,
                              .name = "Equipment and weapon select",
                              .build = build_weapons,
                              .text = weapon_text,
                              .state = UI_SelectStateGet(),
                              .seat_focus = weapon_focus,
                              .seat_driven = weapon_driven,
                              .type = &UI_SCREEN_RACKS};
    (void)Rack_Register(&def);
}

/* ---- the boxes of the game -------------------------------------------------------------------------------------- */

bool WeaponSelect_View(int node_id, BayView *out) {
    const int fighter = UI_SelectIdPlace(node_id, UI_SELECT_ID_EQUIP_VIEW, SELECT_CORNERS);
    const int item = UI_SelectIdPlace(node_id, UI_SELECT_ID_EQUIP_ITEM_VIEW, SELECT_CORNERS);
    if (fighter >= 0) {
        *out = Rack_Bay(fighter, Rack_Fit());
        return true;
    }
    if (item >= 0) {
        *out = (BayView){.widen = &k_rack_page, .cells = k_stands[item].room, .hold = MWUI_HOLD_CENTRE};
        return true;
    }
    return false;
}

int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera's picture is 4:3 and as tall as the page, so it is 12 cells wider than the grid of 284. */
    static const BayView picture = {.widen = &k_rack_page,
                                    .cells = {-6, 0, (float)MWUI_PAGE_ROWS * 4.0f / 3.0f, MWUI_PAGE_ROWS},
                                    .hold = MWUI_HOLD_CENTRE};
    return BayView_Box(&picture, target_w, target_h, out);
}
