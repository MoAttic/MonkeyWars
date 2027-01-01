/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character select (7) and the items of a Trials run (20049) as UI_Scene trees. Weapon select is in weapon_select.c.
 *
 * Both are cartridge pages in the steel of select_rack.h: two consoles, the glass between them and a bay and a rack for
 * each of four corners. Character select seats eight fighters, two to a corner (select_corners.h). Every box is in cells of the menu grid, read from page 7 of the menu resource archive. The game
 * renders the 3D characters and items into the MWUI_VIEWPORT nodes.
 *
 * Both pages are square pages: the consoles keep the shape of their pictures at every window shape and stand at the two edges
 * of the window. The grid keeps its three columns in the middle, and columns of empty squares run on beside it until they
 * pass behind the consoles, the last one cut at the edge of the glass under the steel. A veil alone fades
 * them, so no column is dimmed twice. With no pack character on show it deepens from the grid out to each console. With pack
 * characters it lies only past the last whole column, beside the steel.
 *
 * Character select is a ring of columns of six squares (select_ring.h): the three of the grid and after them those of the pack
 * characters the grid has no square to spare for (select_slots.h). A window that holds every column shows them around the
 * grid with nothing to turn it. A narrower one shows part of the ring to all players at once, and the next column on each side runs
 * on behind the steel. It turns with the cursors, the tabs at its sides (scroll_arrows.h), the wheel and a swipe, the squares slide
 * with it, and a pin at its edge stands for each seat past it. The question mark stands in the middle of the grid at every turn, and
 * what slides under it on one side comes out on the other.
 *
 * The options input turns the category of the portraits on show (select_category.h). The straps of both consoles are off, so their steel is
 * unbroken. UI_SelectState.category_straps shows the category on them, as DEFAULT stands on those of weapon select. A fighter who is ready
 * or past the choice of its character stays who it is when its portrait goes.
 *
 * The bays of the fighters have a width of their own on every menu. They stand twice as wide on
 * character select and cover the rack beside them. The change from one menu to the next is a motion of bay_motion.h, and the
 * steel, the rack, the badge of the player and the 3D box all follow the one width it holds. On character select the bay of a bot
 * stays empty until its turn. What is chosen after the character stands on a floating glass panel, one thing at a time (select_step.h,
 * glass_panel.h): in the middle of the screen while one fighter alone is chosen for, else in the bay of each. While one stands open the bays of
 * the fighters who are ready are dark, and behind the one in the middle the grid is too. The 3D under the dark goes on. A press outside the
 * panel closes it as back does. A bay shows the bust of the cartridge, which has one skin, and the match wears the skin that is chosen. The one somebody chooses for has its corner to itself,
 * and the windows of a corner two fighters share follow corner_split.h.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"
#include "ui/corner_split.h"
#include "ui/mwui_menu.h"
#include "ui/portrait_key.h"
#include "ui/prompt_line.h"
#include "ui/ui_scene.h"
#include "ui/screens/badge_grid.h"
#include "ui/screens/bay_view.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/glass_panel.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/screens/seat_badge.h"
#include "ui/screens/select_rack.h"
#include "ui/screens/select_state.h"
#include "ui/screens/steel_tile.h"
#include "ui/screens/trial_matchup.h"
#include "ui/screens/weapon_select.h"

static UI_SelectState s_state = {.named = -1};
/** How the two fighters of each corner of character select share its bay. */
static CornerSplit s_splits[SELECT_CORNERS];
/** The panel of what is chosen for each seat after its character. */
static GlassPanel s_panels[UI_SELECT_SEATS];

/** A dark that comes and goes: how far it is in and where it goes, 0 or 1. */
typedef struct Dark {
    float at, to;
} Dark;
/** The dark over the window of each fighter who is ready, and the one over the grid behind the panel in the middle. */
static Dark s_dark[UI_SELECT_SEATS], s_dark_grid;

/** Moves a dark by a time, over as long as a panel takes to fold. True while it changes. */
static bool step_dark(Dark *dark, double seconds) {
    if (dark->at == dark->to) {
        return false;
    }
    const float by = (float)(seconds / menu_anim_seconds(&MENU_ANIM_FOLD_OUT));
    dark->at = dark->to > dark->at ? fminf(dark->at + by, dark->to) : fmaxf(dark->at - by, dark->to);
    return true;
}

/** Gives the alpha of the black of a dark now, 0 for none. */
static int dark_alpha(const Dark *dark) {
    return (int)lroundf((float)WAITING_DIM * dark->at);
}

/** The columns beside each side of the grid the character page was last built for. */
static int s_sides;
/** The cells between the steel and the first whole portrait it was built for. */
static float s_tab_room;
/** Where the characters of the page that is built stand. */
static SelectSlots s_slots;
static_assert(PACK_CHARACTER_LAST - PACK_CHARACTER_FIRST < SELECT_SLOTS_CAST, "every pack character has a place");

/** The most columns of empty squares on each side of the portrait grid, and the side of a square of it. */
enum { RINGS_MAX = 20, GRID_CELL = 34 };
/** The page with three columns of squares between the consoles, wider by one column on each side at a time. */
enum { PAGE_THREE_COLUMNS = 306, PAGE_STEP = 2 * GRID_CELL };
static_assert(PAGE_THREE_COLUMNS + PAGE_STEP * RINGS_MAX == RACK_PAGE_MOST, "the widest page holds every column");

/** The least width of the window of a fighter that is drawn, and of one that has its badge and its foot, in cells. */
static constexpr float SEAT_WINDOW_LEAST = 1.0f, SEAT_DRESSED_LEAST = 16.0f;

/** Finds the share of its corner the first fighter of it has now. The bay of a corner nobody stood in yet is its own. */
static float seat_split(int seat) {
    const CornerSplit *split = &s_splits[Rack_CornerOf(seat).index];
    return split->known ? corner_split_at(split) : 1.0f;
}

/**
 * Finds the window of a fighter: the part of the bay of its corner it has now.
 * @param seat The seat. The second one of a corner stands on the right.
 * @param fit The width of the bays.
 * @return The window, with no width for one the other fighter has pushed out.
 */
static BayView seat_window(int seat, RackFit fit) {
    const float split = seat_split(seat);
    const bool second = seat >= SELECT_CORNERS;
    BayView window = Rack_Bay(seat, fit);
    window.cells = SelectShare_Cells(window.cells, split, second);
    window.grow = SelectShare_Grow(window.grow, split, second);
    return window;
}

/** Finds what stands in the middle of a window and moves with it. */
static BayView middle_of(const BayView *window) {
    BayView middle = *window;
    middle.grow = (MwuiGrow){.x = window->grow.x + 0.5f * window->grow.w};
    return middle;
}

/** The rim of an emblem, and the pale colour of the rim and of the sign. */
static constexpr float TEAM_RIM = 0.7f;
enum { TEAM_PALE = 0xDCE0E2 };

/**
 * Builds the emblem of a team: its colour in a pale rim, and the sign of the cartridge for a team that has one.
 * @param cells Its box.
 * @param team The team.
 * @param out Receives the nodes.
 * @return How many there are.
 */
static int build_emblem(MwuiCells cells, int team, MwuiNode out[GLASS_PANEL_SIGN_NODES]) {
    const TeamLook look = Team_Look((uint32_t)team);
    const MwuiCells inner = {cells.x + TEAM_RIM, cells.y + TEAM_RIM, cells.w - 2.0f * TEAM_RIM, cells.h - 2.0f * TEAM_RIM};
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_FILL, .rgb = TEAM_PALE, .alpha = SHEET_SOLID, .cells = cells};
    out[count++] = (MwuiNode){.kind = MWUI_FILL, .rgb = look.rgb, .alpha = SHEET_SOLID, .cells = inner};
    if (look.sign != nullptr) {
        out[count] = Sheet_Image(look.sign, inner, SHEET_SOLID);
        out[count++].rgb = TEAM_PALE;
    }
    return count;
}

/** The height of the plate along the foot of a portrait in cells, and the side of the emblem on it. */
static constexpr float PLATE_HIGH = 13.0f, TEAM_SIDE = 9.0f;

/** Gives the name of a fighter in capitals. */
static const char *name_word(const UI_SelectSeat *entry, int seat) {
    static char words[UI_SELECT_SEATS][UI_SELECT_TEXT];
    Com_Text(words[seat], sizeof words[seat], "%c%s", MWUI_LITERAL_PREFIX, entry->name);
    for (char *letter = words[seat]; *letter != '\0'; letter++) {
        *letter = (char)toupper((unsigned char)*letter);
    }
    return words[seat];
}

/**
 * Adds the plate at the foot of a fighter, which takes no press: the emblem of the team of one who is ready, else its name.
 * @param page The page.
 * @param seat The seat.
 * @param window The window the portrait stands in.
 * @param entry The fighter.
 * @param teams The teams of the match.
 */
static void add_plate(Sheet *page, int seat, const BayView *window, const UI_SelectSeat *entry, int teams) {
    const MwuiCells bay = window->cells, bar = {bay.x, bay.y + bay.h - PLATE_HIGH, bay.w, PLATE_HIGH};
    const bool signs = teams > 0 && !entry->choosing;
    MwuiNode plate[STEEL_NAME_NODES], emblem[GLASS_PANEL_SIGN_NODES];
    const int plates = SteelTile_BuildName(bar, signs ? nullptr : name_word(entry, seat), plate);
    for (int i = 0; i < plates; i++) {
        Sheet_Put(page, window, plate[i]);
    }
    const BayView middle = middle_of(window);
    const MwuiCells box = {bar.x + 0.5f * (bar.w - TEAM_SIDE), bar.y + 0.5f * (bar.h - TEAM_SIDE), TEAM_SIDE, TEAM_SIDE};
    const int parts = signs ? build_emblem(box, entry->team, emblem) : 0;
    for (int i = 0; i < parts; i++) {
        Sheet_Put(page, &middle, emblem[i]);
    }
}

/**
 * Builds what a panel says of one step of a fighter: its name over the skin, the team or the level that is chosen now.
 * @param entry The fighter.
 * @param step The step.
 * @param sign The box of an emblem on the panel.
 * @param words Room for the words of the value.
 * @return The row.
 */
static GlassPanelRow panel_row(const UI_SelectSeat *entry, int step, MwuiCells sign, char words[UI_SELECT_TEXT]) {
    static const char *const levels[UI_SELECT_LEVELS] = {"select.level.0", "select.level.1", "select.level.2"};
    if (step == SELECT_STEP_LEVEL) {
        return (GlassPanelRow){.heading = "select.head.level", .value = levels[entry->level]};
    }
    if (step == SELECT_STEP_TEAM) {
        GlassPanelRow row = {.heading = "select.head.team"};
        row.signs = build_emblem(sign, entry->team, row.sign);
        return row;
    }
    Com_Text(words, UI_SELECT_TEXT, "%c%d OF %d", MWUI_LITERAL_PREFIX, entry->costume + 1, entry->costumes);
    return (GlassPanelRow){.heading = "select.head.skin", .value = words};
}

/* ---- character select, owner 7 ---------------------------------------------------------------------------------- */

/** The picture of each character of the grid, in roster order. */
static const char *const k_portraits[UI_SELECT_ROSTER] = {"0035", "0022", "0029", "0026", "0020", "0032", "0023", "0027", "0025",
                                                          "0024", "0028", "0033", "0034", "0031", "0021", "0030", "0036"};
/** The square of the question mark. */
static const SelectSquare k_random = {SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW};
/** The corner of the portrait grid, its columns and rows, and the frame around the portrait in a square of it. */
enum { GRID_X = 91, GRID_Y = 8, GRID_COLUMNS = 3, GRID_ROWS = 6, GRID_FRAME = 2, GRID_ALPHA = 80 };
static_assert(GRID_COLUMNS == SELECT_RING_HOME && GRID_ROWS == SELECT_RING_ROWS, "the ring turns the grid");
/** The box of a pin, its bar on the side it points to and the rows from the pin of a seat to the next. */
enum { PIN_WIDTH = 13, PIN_HEIGHT = 8, PIN_BAR = 3, PIN_STEP = 8 };

/**
 * Builds a picture that stands on the grid. It fades in once the doors have shut, as the portraits and the cursors do.
 * @param key The image key.
 * @param cells Its box.
 * @return The node.
 */
static MwuiNode grid_picture(const char *key, MwuiCells cells) {
    MwuiNode node = Sheet_Image(key, cells, 0);
    node.late = 1;
    return node;
}

/**
 * Finds a square of the portrait grid.
 * @param column The column, 0 to 2 in the grid itself, less on its left and more on its right.
 * @param row The row.
 * @return Its box.
 */
static MwuiCells square_cells(int column, int row) {
    return (MwuiCells){(float)(GRID_X + GRID_CELL * column), (float)(GRID_Y + GRID_CELL * row), GRID_CELL, GRID_CELL};
}

/**
 * Finds the box of the portrait in a square.
 * @param column The column.
 * @param row The row.
 * @return The square less its frame.
 */
static MwuiCells portrait_cells(int column, int row) {
    const MwuiCells at = square_cells(column, row);
    return (MwuiCells){at.x + (float)GRID_FRAME, at.y + (float)GRID_FRAME, at.w - (float)(2 * GRID_FRAME), at.h - (float)(2 * GRID_FRAME)};
}

/**
 * Veils the glass beside the grid on both sides, from the last column that keeps its light to the console. It is drawn under
 * the consoles, which clip it to the glass. A window with no room past that column gives it no width.
 * @param page The page.
 * @param clear The columns beside each side of the grid that keep their light.
 * @param ends The pane it is a layer of.
 */
static void add_veils(Sheet *page, int clear, MwuiSoft ends) {
    const float out = (float)(GRID_CELL * clear), left = (float)GRID_X, right = (float)(GRID_X + GRID_CELL * GRID_COLUMNS);
    const MwuiNode veils[] = {
        {.text_key = UI_SHADE_VEIL_LEFT, .hold = MWUI_HOLD_LEFT_CENTRE,
         .cells = {left, ends.top, -out, ends.bottom - ends.top}},
        {.text_key = UI_SHADE_VEIL_RIGHT, .hold = MWUI_HOLD_CENTRE_RIGHT,
         .cells = {right + out, ends.top, -out, ends.bottom - ends.top}},
    };
    for (size_t i = 0; i < sizeof veils / sizeof veils[0]; i++) {
        MwuiNode veil = veils[i];
        veil.kind = MWUI_IMAGE;
        veil.fit = MWUI_FIT_STRETCH;
        veil.soft = ends;
        Sheet_Put(page, nullptr, veil);
    }
}

/**
 * Builds the empty squares of the portrait grid, the columns that run on beside it to the consoles and the veils that fade
 * them. The squares slide with the ring and the veils stand still.
 * @param clear The columns beside each side of the grid that keep their light.
 * @param aside How far right of its place the ring stands, in columns.
 * @return The page.
 */
static MwuiNode build_grid(int clear, float aside) {
    static Sheet page;
    page.count = 0;
    /* The squares run the whole height of the glass, so they clear at its two ends with it. */
    const MwuiSoft ends = {RACK_GLASS_TOP, RACK_GLASS_FOOT, PAGE_SOFT_ROWS};
    /* All columns look alike, so whole columns of the slide change nothing and the rest moves them by half of one at most. */
    const float part = (aside - roundf(aside)) * (float)GRID_CELL;
    /* One more on each side than the widest page has room for covers that half and stands behind the steel. */
    for (int i = -1 - RINGS_MAX; i <= GRID_COLUMNS + RINGS_MAX; i++) {
        /* One column of squares: the picture of a square repeats down it, a square to its 34 rows. */
        MwuiCells column = square_cells(i, 0);
        column.x += part;
        column.h = GRID_CELL * GRID_ROWS;
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_CELL, .fit = MWUI_FIT_TILE_DOWN, .cut = 1,
                              .alpha = GRID_ALPHA, .cells = column, .soft = ends});
    }
    add_veils(&page, clear, ends);
    return Sheet_Close(&page);
}

/* The cells of the ring: the roster rows, then the question mark, then the pack characters in the order of the cast. */
enum { CELL_RANDOM = UI_SELECT_ROSTER, CELL_PACK = UI_SELECT_ROSTER + 1 };
/** The most cells a window shows, and the most that stand outside it: two edges of a column and five for each seat. */
enum {
    RING_SHOWN_MAX = (SELECT_RING_HOME + 2 * SELECT_RING_SIDES_MAX) * SELECT_RING_ROWS,
    RING_UNSEEN_MAX = 2 * SELECT_RING_ROWS + 5 * UI_SELECT_SEATS
};

/** The alpha of the portrait of a character that may not be chosen here. */
enum { SHUT_ALPHA = 70 };

/** The title under the grid. It widens with the page, so a long title has room. */
static const MwuiCells k_pack_title = {91, 212, 102, 10};
/**
 * Finds the id of the button of a cell.
 * @param cell The cell.
 * @return The id.
 */
static int cell_id(int cell) {
    if (cell < UI_SELECT_ROSTER) {
        return UI_SELECT_ID_CHARACTER_CELL + cell;
    }
    return cell == CELL_RANDOM ? UI_SELECT_ID_CHARACTER_RANDOM : UI_SELECT_ID_PACK_CELL + cell - CELL_PACK;
}

/**
 * Finds the cell of a button id.
 * @param id The id.
 * @return The cell, or -1 for an id that is no square of the ring, as that of a character who is not on show.
 */
static int id_cell(int id) {
    if (id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER) {
        const int row = id - UI_SELECT_ID_CHARACTER_CELL;
        return s_slots.own[row].column >= 0 ? row : -1;
    }
    if (id == UI_SELECT_ID_CHARACTER_RANDOM) {
        return CELL_RANDOM;
    }
    SelectSquare at;
    return SelectSlots_PackSquare(&s_slots, id - UI_SELECT_ID_PACK_CELL, &at) ? CELL_PACK + id - UI_SELECT_ID_PACK_CELL : -1;
}

/**
 * Finds the square of a cell.
 * @param cell A cell id_cell or cell_at gave.
 * @return The square.
 */
static SelectSquare cell_square(int cell) {
    if (cell < UI_SELECT_ROSTER) {
        return s_slots.own[cell];
    }
    SelectSquare at = k_random;
    if (cell >= CELL_PACK) {
        (void)SelectSlots_PackSquare(&s_slots, cell - CELL_PACK, &at);
    }
    return at;
}

/** Finds the slot of a cell in a window, past its right end for one it does not show, and tells whether it is in the window. */
static bool cell_slot(SelectWindow window, int cell, int *slot) {
    return SelectSlots_Slot(window, cell_square(cell), slot);
}

/** Tells whether a character of the cast may not be chosen here. */
static bool pack_shut(const UI_SelectState *state, int place) {
    return state->pack_shut && state->pack_shut(place);
}

/**
 * Finds what may be chosen in a square.
 * @param state The select state.
 * @param at The square.
 * @return The cell, or -1 for an empty square.
 */
static int cell_at(const UI_SelectState *state, SelectSquare at) {
    if (SelectSlots_Same(at, k_random)) {
        return CELL_RANDOM;
    }
    const int owner = SelectSlots_RosterAt(&s_slots, at);
    if (owner >= 0 && state->open[owner]) {
        return owner;
    }
    const int place = SelectSlots_PackAt(&s_slots, at);
    return place >= 0 && !pack_shut(state, place) ? CELL_PACK + place : -1;
}

/**
 * Finds the pack character a square shows faded, which takes no cursor.
 * @param state The select state.
 * @param at The square.
 * @return Its place in the cast, or -1 for a square with none.
 */
static int shut_at(const UI_SelectState *state, SelectSquare at) {
    const int place = SelectSlots_PackAt(&s_slots, at);
    return place >= 0 && pack_shut(state, place) ? place : -1;
}

/**
 * Finds the next character of a row around the ring, or the question mark in the middle of its row.
 * @param state The select state.
 * @param window The window.
 * @param at The slot to start from, in the window or past it, and its row.
 * @param way -1 for the left, 1 for the right.
 * @return The id of its button, or 0 for a row with no other one.
 */
static int beside_id(const UI_SelectState *state, SelectWindow window, SelectSquare at, int way) {
    for (int i = 1; i < window.columns; i++) {
        const int cell = cell_at(state, SelectSlots_At(window, at.column + way * i, at.row));
        if (cell >= 0) {
            return cell_id(cell);
        }
    }
    return 0;
}

/**
 * Finds the next character over or under a slot.
 * @param state The select state.
 * @param window The window.
 * @param at The slot to start from, and its row.
 * @param way -1 for up, 1 for down.
 * @return The id of its button, or 0 at the end of the column.
 */
static int along_id(const UI_SelectState *state, SelectWindow window, SelectSquare at, int way) {
    for (int row = at.row + way; row >= 0 && row < SELECT_RING_ROWS; row += way) {
        const int cell = cell_at(state, SelectSlots_At(window, at.column, row));
        if (cell >= 0) {
            return cell_id(cell);
        }
    }
    return 0;
}

/**
 * Names where the four directions lead from a slot.
 * @param state The select state.
 * @param window The window.
 * @param at The slot and its row.
 * @return The steps.
 */
static MwuiStep cell_step(const UI_SelectState *state, SelectWindow window, SelectSquare at) {
    return (MwuiStep){.left = beside_id(state, window, at, -1), .right = beside_id(state, window, at, 1),
                      .up = along_id(state, window, at, -1), .down = along_id(state, window, at, 1)};
}

/**
 * Finds the button id of the character a seat holds, wherever the cursor of the seat stands.
 * @param state The select state.
 * @param seat The seat.
 * @return The id, or 0 for none.
 */
static int seat_character(const UI_SelectState *state, int seat) {
    const int cell = state->seat[seat].cell;
    if (cell >= 0 && cell < UI_SELECT_ROSTER) {
        return UI_SELECT_ID_CHARACTER_CELL + cell;
    }
    return cell >= 0 && cell - UI_SELECT_ROSTER < state->packs ? UI_SELECT_ID_PACK_CELL + cell - UI_SELECT_ROSTER
                                                               : UI_SELECT_ID_NONE;
}

/**
 * Finds the row the cursor of a seat stands on: a square of the grid, or past the choice of the fighter its glass panel. A
 * fighter who is ready keeps a cursor, which only takes that back. It waits on the question mark while the category hides its square.
 * @param state The select state.
 * @param seat The seat.
 * @return The row, or 0 for a free seat.
 */
static int character_focus(void *state, int seat) {
    const UI_SelectState *select = state;
    if (seat < 0 || seat >= UI_SELECT_SEATS || !select->seat[seat].seated) {
        return UI_SELECT_ID_NONE;
    }
    const UI_SelectSeat *entry = &select->seat[seat];
    if (entry->choosing && entry->step != SELECT_STEP_FIGHTER) {
        return UI_SELECT_ID_CHARACTER_ROW + seat;
    }
    const int id = select->cursor[seat] != UI_SELECT_ID_NONE ? select->cursor[seat] : seat_character(select, seat);
    return id != UI_SELECT_ID_NONE && id_cell(id) < 0 ? UI_SELECT_ID_CHARACTER_RANDOM : id;
}

/** Finds whose cursor the input of a player moves on character select: none while the panel of that fighter is on its way. */
static int character_driven(void *state, int player) {
    const UI_SelectState *select = state;
    const int seat = player >= 0 && player < UI_SELECT_PLAYERS ? select->drives[player] : SELECT_NOBODY;
    return seat != SELECT_NOBODY && GlassPanel_Moves(&s_panels[seat]) ? SELECT_NOBODY : seat;
}

/**
 * Finds the columns the window of the open page has room for beside each side of the grid.
 * @return The columns, 0 before there is a target.
 */
static int window_sides(void) {
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    if (!(w > 0.0f) || !(h > 0.0f)) {
        return 0;
    }
    /* A box as wide as the grid that holds both edges of the page is as wide as the page. */
    const MwuiRect page = mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_rack_page,
                                          (MwuiCells){0, 0, MWUI_PAGE_COLUMNS, MWUI_PAGE_ROWS}, MWUI_HOLD_SPAN);
    return SelectRing_Sides((page.x1 - page.x0) * (float)MWUI_PAGE_ROWS / (page.y1 - page.y0));
}

/**
 * Finds the cells between the steel and the first whole portrait of a ring that turns, alike on both sides. The steel keeps to the
 * edge of the page and the grid to its middle, so a slimmer window leaves less.
 * @param sides The columns beside each side of the grid.
 * @return The cells, below 0 where the steel covers a part of the portrait.
 */
static float window_tab_room(int sides) {
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    if (!(w > 0.0f) || !(h > 0.0f)) {
        return 0.0f;
    }
    const float aside = 0.5f * (mwui_square_columns(w, h, &k_rack_page) - (float)MWUI_PAGE_COLUMNS);
    return portrait_cells(-sides, 0).x + aside - SCROLL_ARROWS_CONSOLE_LEFT;
}

/** The way of the ring to the columns it shows, and the ring it was last built for. */
static GridShift s_ring_shift = {.at = GRID_SHIFT_SECONDS};
static int s_ring_turn, s_ring_columns;
static SelectCategory s_ring_category;
/** The page stands open. The step notes it, since a build may not ask the registry that runs it. */
static bool s_ring_stands;

/**
 * Shifts the ring from the columns it showed to those it shows now, by the shorter way, and lets it be heard. A ring that opens
 * or that shows other characters stands at once.
 * @param window The window.
 * @param category The category of its characters.
 */
static void shift_ring(SelectWindow window, SelectCategory category) {
    if (!s_ring_stands || window.columns != s_ring_columns || category != s_ring_category) {
        s_ring_shift = grid_shift_rest();
    } else {
        const int ahead = SelectRing_Wrap(window.turn - s_ring_turn, window.columns);
        grid_shift_move(&s_ring_shift, grid_shift_way(ahead, window.columns));
    }
    if (grid_shift_take_sound(&s_ring_shift)) {
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_SHIFT);
    }
    s_ring_turn = window.turn;
    s_ring_columns = window.columns;
    s_ring_category = category;
}

/** How far right of its place the ring stands now, in columns. */
static float ring_aside(void) {
    return s_ring_shift.to - grid_shift_at(&s_ring_shift);
}

/** The longest key of a portrait, with its NUL. */
enum { RING_KEY_MAX = 16 };

/**
 * Finds the portrait of a character.
 * @param cell Its cell.
 * @param key Room for the key of a pack character.
 * @return The image key.
 */
static const char *cell_portrait(int cell, char key[RING_KEY_MAX]) {
    if (cell >= 0 && cell < UI_SELECT_ROSTER) {
        return k_portraits[cell];
    }
    if (cell < CELL_PACK) {
        return UI_ART_PORTRAIT_RANDOM;
    }
    UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + cell - CELL_PACK, key);
    return key;
}

/** Tells whether the row of the question mark slides under it, which it does on a ring that turns. */
static bool slides_under(SelectWindow window, int row) {
    return row == SELECT_RANDOM_ROW && window.shown < window.columns;
}

/**
 * Finds where the slide has the picture of a slot now. In the row of the question mark one that is on its way past it is in two places:
 * the part that has gone under it on one side has come out on the other.
 * @param window The window.
 * @param slot The slot, not the one of the question mark on a ring that turns.
 * @param row The row.
 * @param columns Receives the places, in columns from the left one of the grid.
 * @return How many there are, 1 or 2.
 */
static int ring_places(SelectWindow window, int slot, int row, float columns[2]) {
    if (!slides_under(window, row)) {
        columns[0] = (float)slot + ring_aside();
        return 1;
    }
    /* the place along a row without the question mark, which stands between two of them */
    const float along = (float)(slot - (slot > SELECT_RANDOM_COLUMN)) + ring_aside();
    int count = 0;
    if (along < (float)SELECT_RANDOM_COLUMN) {
        columns[count++] = along;
    }
    if (along > (float)(SELECT_RANDOM_COLUMN - 1)) {
        columns[count++] = along + 1.0f;
    }
    return count;
}

/**
 * Adds a picture of the ring wherever the slide has it now. Its part past the glass is cut, since a bay stands open there.
 * @param page The page.
 * @param window The window.
 * @param at Its slot, which may be past the window, and its row.
 * @param node The picture, whose box is the one it has in the slot 0.
 */
static void add_ring_picture(Sheet *page, SelectWindow window, SelectSquare at, MwuiNode node) {
    float columns[2];
    const int count = ring_places(window, at.column, at.row, columns);
    const float home = node.cells.x;
    node.cut = 1;
    for (int i = 0; i < count; i++) {
        node.cells.x = home + columns[i] * (float)GRID_CELL;
        Sheet_Put(page, nullptr, node);
    }
}

/**
 * Adds the portrait of a square of the ring, a faded one for a character that is shut here. The portraits of the cartridge bring a grey
 * background and those of pack characters are clear around the head, so a grey tile lies right under each of these. It moves, is cut and
 * fades with its portrait. The question mark of a ring that turns stands over the others and is added last (add_question).
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 * @param at Its slot, which may be past the window, and its row.
 * @param key Room for the key of a pack character.
 */
static void add_portrait(Sheet *page, const UI_SelectState *state, SelectWindow window, SelectSquare at, char key[RING_KEY_MAX]) {
    const SelectSquare square = SelectSlots_At(window, at.column, at.row);
    const int cell = cell_at(state, square), shut = shut_at(state, square);
    const bool question = cell == CELL_RANDOM && slides_under(window, at.row), empty = cell < 0 && shut < 0;
    if (empty || question) {
        return;
    }
    const int owner = cell >= 0 ? cell : CELL_PACK + shut;
    const int alpha = cell >= 0 ? 0 : SHUT_ALPHA;
    const MwuiCells cells = portrait_cells(0, at.row);
    if (owner >= CELL_PACK) {
        MwuiNode tile = grid_picture(UI_SHADE_PORTRAIT, cells);
        tile.alpha = alpha;
        add_ring_picture(page, window, at, tile);
    }
    MwuiNode shown = grid_picture(cell_portrait(owner, key), cells);
    shown.alpha = alpha;
    add_ring_picture(page, window, at, shown);
}

/** The most columns that leave the window in one slide and still show, and the most that stand past one side of it. */
enum { RING_LEAVING_MAX = 2, RING_PAST_MAX = RING_LEAVING_MAX + 1 };

/**
 * Adds the portraits past the window of a ring that turns: the next column on each side, which runs on behind the steel, and those
 * that slide out. They have no button.
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 */
static void add_past(Sheet *page, const UI_SelectState *state, SelectWindow window) {
    static char keys[2][RING_PAST_MAX * SELECT_RING_ROWS][RING_KEY_MAX];
    for (int side = 0; side < 2; side++) {
        const float leaves = side == 0 ? ring_aside() : -ring_aside();
        const int columns = 1 + (int)(fminf(ceilf(fmaxf(leaves, 0.0f)), (float)RING_LEAVING_MAX));
        for (int i = 0; i < columns * SELECT_RING_ROWS; i++) {
            const int off = i / SELECT_RING_ROWS;
            const SelectSquare at = {side == 0 ? window.first - 1 - off : window.first + window.shown + off, i % SELECT_RING_ROWS};
            add_portrait(page, state, window, at, keys[side][i]);
        }
    }
}

/**
 * Turns the ring to every cursor that moved since the last build, so the character it went to is on the screen, and to one whose
 * character an unlock moved to another column. The first player is followed last and wins over the others.
 * @param state The select state, whose ring is turned.
 * @param sides Columns the window has room for beside each side of the grid.
 * @return The window to show.
 */
static SelectWindow follow_cursors(UI_SelectState *state, int sides) {
    const int columns = SelectSlots_Columns(s_slots.spare, s_slots.shown);
    SelectWindow window = SelectRing_Window(columns, sides, state->ring.turn);
    for (int seat = UI_SELECT_SEATS - 1; seat >= 0; seat--) {
        const int focus = state->seat[seat].idle ? UI_SELECT_ID_NONE : character_focus(state, seat);
        const int cell = id_cell(focus);
        const SelectSquare at = cell >= 0 ? cell_square(cell) : (SelectSquare){0};
        const int column = at.column;
        const bool moved = focus != state->ring.seen[seat] || column != state->ring.column[seat];
        if (cell >= 0 && moved) {
            window = SelectRing_Window(columns, sides, SelectSlots_Reveal(window, at));
        }
        state->ring.seen[seat] = focus;
        state->ring.column[seat] = column;
    }
    state->ring.turn = window.turn;
    shift_ring(window, state->category);
    return window;
}

/** The buttons of the squares outside the window, which a cursor stands on or steps to. */
typedef struct Unseen {
    int count;
    int id[RING_UNSEEN_MAX];
    MwuiStep step[RING_UNSEEN_MAX];
} Unseen;

/**
 * Gives a square outside the window a button with no area, so a cursor can stand on it and step to it.
 * @param page The page.
 * @param unseen The buttons so far.
 * @param state The select state.
 * @param window The window.
 * @param id The id of the square, or any other id, which adds nothing.
 */
static void add_unseen(Sheet *page, Unseen *unseen, const UI_SelectState *state, SelectWindow window, int id) {
    const int cell = id_cell(id);
    int slot = 0;
    if (cell < 0 || cell_slot(window, cell, &slot)) {
        return;
    }
    for (int i = 0; i < unseen->count; i++) {
        if (unseen->id[i] == id) {
            return;
        }
    }
    if (unseen->count == RING_UNSEEN_MAX) {
        page->count = SHEET_NODES + 1; /* refused by Sheet_Close */
        return;
    }
    const int at = unseen->count++;
    unseen->id[at] = id;
    unseen->step[at] = cell_step(state, window, (SelectSquare){slot, cell_square(cell).row});
    Sheet_Put(page, nullptr, (MwuiNode){.kind = MWUI_BUTTON, .id = id, .bare = 1, .step = &unseen->step[at],
                         .cells = {GRID_X, GRID_Y, 0, 0}});
}

/**
 * Finds the cell the cursor of a seat is drawn on.
 * @param state The select state.
 * @param seat The seat.
 * @return The cell, or -1 for a free seat and for a bot nobody chooses for yet.
 */
static int cursor_cell(const UI_SelectState *state, int seat) {
    if (!state->seat[seat].seated || state->seat[seat].idle) {
        return -1;
    }
    return state->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM ? CELL_RANDOM : id_cell(seat_character(state, seat));
}

/**
 * Finds the line under the grid: the pack character a cursor moved to last, whose choice it is, or why some are faded.
 * @param state The select state.
 * @param faded Whether a faded character is in the window.
 * @return Its text key, or nullptr for none.
 */
static const char *ring_line(const UI_SelectState *state, bool faded) {
    if (state->named >= 0 && state->named < state->packs) {
        return "select.named";
    }
    if (state->second_is_bot && state->drives[0] == UI_SELECT_SECOND) {
        return "select.for.bot";
    }
    if (!faded) {
        return nullptr;
    }
    return state->trial.campaign.roster == TRIALS_ROSTER_CARTRIDGE ? "select.shut.arena" : "select.shut";
}

/** Adds the frame of the cursor of a seat around the character it stands on, where the slide has it now. */
static void add_cursor(Sheet *page, SelectWindow window, int seat, SelectSquare at) {
    const bool question = at.column == SELECT_RANDOM_COLUMN && slides_under(window, at.row);
    MwuiNode cursor = grid_picture(UI_ART_INK_CURSOR, square_cells(question ? at.column : 0, at.row));
    cursor.rgb = Rack_CornerOf(seat).colour;
    if (question) {
        Sheet_Put(page, nullptr, cursor);
    } else {
        add_ring_picture(page, window, at, cursor);
    }
}

/**
 * Adds the cursors of the seats whose character is in the window. On a ring that turns the question mark stands over them with its own.
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 */
static void add_cursors(Sheet *page, const UI_SelectState *state, SelectWindow window) {
    const bool stands = window.shown < window.columns;
    for (int layer = 0; layer < 2; layer++) {
        if (layer == 1 && stands) {
            Sheet_Put(page, nullptr, grid_picture(UI_ART_PORTRAIT_RANDOM, portrait_cells(SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW)));
        }
        for (int i = UI_SELECT_SEATS - 1; i >= 0; i--) {
            const int cell = cursor_cell(state, i);
            int slot = 0;
            if (cell >= 0 && (cell == CELL_RANDOM) == (layer == 1) && cell_slot(window, cell, &slot)) {
                add_cursor(page, window, i, (SelectSquare){slot, cell_square(cell).row});
            }
        }
    }
}

/**
 * Builds the ring: a portrait and a button for each character in the window, a button with no area for each square past it
 * that a cursor needs, the cursor of each seat whose character is in the window and the title of the pack character a cursor
 * moved to last. A character that is shut here is faded, and the line under the grid says why.
 * @param state The select state.
 * @param window The window.
 * @return The page.
 */
static MwuiNode build_ring(const UI_SelectState *state, SelectWindow window) {
    static char keys[RING_SHOWN_MAX][RING_KEY_MAX];
    static MwuiStep steps[RING_SHOWN_MAX];
    static Unseen unseen;
    static Sheet page;
    bool faded = false;
    const bool turns = window.shown < window.columns;
    page.count = 0;
    unseen.count = 0;
    if (turns) {
        add_past(&page, state, window);
    }
    for (int i = 0; i < window.shown * SELECT_RING_ROWS; i++) {
        const int slot = window.first + i / SELECT_RING_ROWS;
        const SelectSquare square = SelectSlots_At(window, slot, i % SELECT_RING_ROWS);
        const int cell = cell_at(state, square);
        add_portrait(&page, state, window, (SelectSquare){slot, square.row}, keys[i]);
        faded = faded || shut_at(state, square) >= 0;
        if (cell < 0) {
            continue;
        }
        steps[i] = cell_step(state, window, (SelectSquare){slot, square.row});
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_BUTTON, .id = cell_id(cell), .bare = 1, .wheels = 1, .swipes = turns, .step = &steps[i],
                              .say = MWUI_SAY_SHIFT, .cells = portrait_cells(slot, square.row)});
        add_unseen(&page, &unseen, state, window, steps[i].left);
        add_unseen(&page, &unseen, state, window, steps[i].right);
    }
    for (int i = UI_SELECT_SEATS - 1; i >= 0; i--) {
        const int focus = character_focus(Com_Opaque(state), i);
        const int cell = id_cell(focus);
        if (cell >= 0) {
            int slot = 0;
            (void)cell_slot(window, cell, &slot);
            const MwuiStep step = cell_step(state, window, (SelectSquare){slot, cell_square(cell).row});
            add_unseen(&page, &unseen, state, window, focus);
            add_unseen(&page, &unseen, state, window, step.left);
            add_unseen(&page, &unseen, state, window, step.right);
            add_unseen(&page, &unseen, state, window, step.up);
            add_unseen(&page, &unseen, state, window, step.down);
        }
    }
    add_cursors(&page, state, window);
    const char *line = ring_line(state, faded);
    if (line != nullptr) {
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_LABEL, .text_key = line, .bare = 1, .thin = 1,
                              .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_SPAN,
                              .cells = k_pack_title});
    }
    return Sheet_Close(&page);
}

/**
 * Adds a pin for each seat whose cursor is past the window: the number of the player and a bar in its colour, stuck to the
 * edge with the shorter way to it, in the row of its square.
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 */
static void add_pins(Sheet *page, const UI_SelectState *state, SelectWindow window) {
    const int last = window.first + window.shown - 1;
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        const int cell = cursor_cell(state, i);
        int slot = 0;
        if (cell < 0 || cell_slot(window, cell, &slot)) {
            continue;
        }
        const SelectSquare at = cell_square(cell);
        const bool right = SelectRing_Wrap(slot - last, window.columns) <= SelectRing_Wrap(window.first - slot, window.columns);
        /* the two seats of a corner stand side by side */
        const int inward = PIN_WIDTH * (i / SELECT_CORNERS);
        const float x = right ? (float)(GRID_X + GRID_CELL * (last + 1) - PIN_WIDTH - inward)
                              : (float)(GRID_X + GRID_CELL * window.first + inward);
        const float y = (float)(GRID_Y + GRID_CELL * at.row + 1 + PIN_STEP * Rack_CornerOf(i).index);
        const MwuiCells plate = {right ? x + 1 : x + (float)PIN_BAR, y + 1, PIN_WIDTH - PIN_BAR - 1, PIN_HEIGHT - 2};
        Sheet_Fill(page, nullptr, (MwuiCells){x, y, PIN_WIDTH, PIN_HEIGHT}, Rack_CornerOf(i).colour);
        Sheet_Fill(page, nullptr, plate, SEAT_BADGE_PLATE_RGB);
        Sheet_Put(page, nullptr, SeatBadge_Digits(state->seat[i].number, (MwuiCells){plate.x, y, plate.w, PIN_HEIGHT}));
    }
}

/**
 * Builds the tabs of a ring the window does not hold whole. The steel that is drawn after them covers their outer edges.
 * @param window The window.
 * @return The page, with nothing in it for a ring that does not turn.
 */
static MwuiNode build_tabs(SelectWindow window) {
    static MwuiNode nodes[SCROLL_ARROWS_NODES];
    const RackFit fit = Rack_Fit();
    const ScrollArrows arrows = {.steel = {SCROLL_ARROWS_CONSOLE_LEFT, SCROLL_ARROWS_CONSOLE_RIGHT},
                                 .grow = {Rack_Inner(0, fit).grow, Rack_Inner(1, fit).grow},
                                 .room = s_tab_room,
                                 .id = {UI_SELECT_ID_RING_PREV, UI_SELECT_ID_RING_NEXT},
                                 .say = MWUI_SAY_SHIFT};
    const int count = window.shown < window.columns ? ScrollArrows_Build(&arrows, nodes) : 0;
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Builds the pins of the seats past a ring the window does not hold whole, which stand over the consoles.
 * @param state The select state.
 * @param window The window.
 * @return The page, with nothing in it for a ring that does not turn.
 */
static MwuiNode build_pins(const UI_SelectState *state, SelectWindow window) {
    static Sheet page;
    page.count = 0;
    if (window.shown < window.columns) {
        add_pins(&page, state, window);
    }
    /* they stand over the consoles, so they get dark with the grid by themselves */
    for (int i = 0; i < page.count && i < SHEET_NODES; i++) {
        page.node[i].alpha = SHEET_SOLID - dark_alpha(&s_dark_grid);
    }
    return Sheet_Close(&page);
}

/** Tells whether somebody chose a fighter or chooses for it now. One whose turn has not come has no window. */
static bool seat_stands(const UI_SelectSeat *entry) {
    return entry->seated && !entry->idle;
}

bool UI_SelectSeatOnShow(int seat) {
    return seat_stands(&s_state.seat[seat]) && !(seat_window(seat, k_rack_still).cells.w < SEAT_WINDOW_LEAST);
}

/** Shuts every panel and takes every dark away, for a page that starts anew. */
static void shut_panels(void) {
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        s_panels[seat] = (GlassPanel){0};
        s_dark[seat] = (Dark){0};
    }
    s_dark_grid = (Dark){0};
}

/**
 * Aims the panel of a seat at what is chosen for its fighter now.
 * @param entry The fighter.
 * @param panel Its panel.
 * @param alone Whether nobody else is chosen for.
 * @return True for a panel that is asked for.
 */
static bool aim_panel(const UI_SelectSeat *entry, GlassPanel *panel, bool alone) {
    const bool past = entry->step != SELECT_STEP_FIGHTER && entry->step != SELECT_STEP_DONE;
    if (seat_stands(entry) && entry->choosing && past) {
        GlassPanel_Show(panel, (int)entry->step, alone);
    } else if (entry->seated) {
        GlassPanel_Fold(panel);
    } else {
        *panel = (GlassPanel){0};
    }
    return GlassPanel_IsOpen(panel);
}

/**
 * Aims the panels and the darks at what is chosen now. A fighter past its character has a panel, in the middle of the screen when nobody else
 * is chosen for. While one stands open every fighter who is ready is dark.
 * @param state The select state.
 */
static void aim_panels(const UI_SelectState *state) {
    int chosen = 0;
    bool open = false, middle = false;
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        chosen += seat_stands(&state->seat[seat]) && state->seat[seat].choosing;
    }
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        const bool stands = aim_panel(&state->seat[seat], &s_panels[seat], chosen == 1);
        const bool central = stands && s_panels[seat].large;
        open = open || stands;
        middle = middle || central;
    }
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        const bool ready = seat_stands(&state->seat[seat]) && !state->seat[seat].choosing;
        s_dark[seat].to = open && ready ? 1.0f : 0.0f;
    }
    s_dark_grid.to = middle ? 1.0f : 0.0f;
}

/** Builds a page of darks, which lies over all before it. */
static MwuiNode close_dark(const Sheet *page) {
    static const MwuiLift rest = {.x = 1.0f, .y = 1.0f, .share = 1.0f};
    MwuiNode dark = Sheet_Close(page);
    dark.lift = &rest;
    return dark;
}

/**
 * Builds the dark over the glass between the consoles, whose steel is drawn after it.
 * @param fit The width of the bays.
 * @return The page.
 */
static MwuiNode build_dark_grid(RackFit fit) {
    static Sheet page;
    const int alpha = dark_alpha(&s_dark_grid);
    page.count = 0;
    if (alpha > 0) {
        const MwuiNode pane = {.kind = MWUI_FILL, .alpha = alpha, .hold = MWUI_HOLD_SPAN,
                               .cells = {RACK_GLASS_LEFT, RACK_GLASS_TOP, RACK_GLASS_RIGHT - RACK_GLASS_LEFT, RACK_GLASS_FOOT - RACK_GLASS_TOP},
                               PAGE_SOFT(RACK_GLASS_TOP, RACK_GLASS_FOOT)};
        Sheet_Put(&page, nullptr, PageGlassGives(pane, fit.gives, fit.gives));
    }
    return close_dark(&page);
}

/**
 * Builds the dark over the windows of the fighters who are ready. It is black over their 3D, their number and their plate, all of which are
 * drawn under it in every frame.
 * @param fit The width of the bays.
 * @return The page.
 */
static MwuiNode build_dark_bays(RackFit fit) {
    static Sheet page;
    page.count = 0;
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        const int alpha = dark_alpha(&s_dark[seat]);
        if (alpha > 0 && UI_SelectSeatOnShow(seat)) {
            const BayView window = seat_window(seat, fit);
            Sheet_Put(&page, &window, (MwuiNode){.kind = MWUI_FILL, .alpha = alpha, .cells = window.cells});
        }
    }
    return close_dark(&page);
}

/**
 * Builds the panel of a seat as it stands now.
 * @param state The select state.
 * @param seat The seat.
 * @param fit The width of the bays.
 * @return The page, with nothing in it for a shut one.
 */
static MwuiNode build_panel(const UI_SelectState *state, int seat, RackFit fit) {
    static GlassPanelPage pages[UI_SELECT_SEATS];
    static char words[UI_SELECT_SEATS][2][UI_SELECT_TEXT];
    const GlassPanel *panel = &s_panels[seat];
    const UI_SelectSeat *entry = &state->seat[seat];
    if (panel->phase == GLASS_PANEL_SHUT) {
        return (MwuiNode){.kind = MWUI_PAGE};
    }
    const BayView bay = Rack_Bay(seat, fit), window = seat_window(seat, fit);
    const MwuiCells sign = GlassPanel_Sign(panel, &bay);
    const GlassPanelRow now = panel_row(entry, panel->row, sign, words[seat][0]), before = panel_row(entry, panel->before, sign, words[seat][1]);
    const GlassPanelPlace place = {.bay = &bay,
                                   .window = &window,
                                   .row = UI_SELECT_ID_CHARACTER_ROW + seat,
                                   .take = UI_SELECT_ID_CHARACTER_TAKE + seat,
                                   .hand = seat == state->drives[0]};
    return GlassPanel_Build(panel, &place, &now, &before, &pages[seat]);
}

/**
 * Aims the windows of a corner at how its two fighters stand.
 * @param state The select state.
 * @param corner The corner.
 * @param snaps Whether they stand there at once, as on a page that opens and for the next set of fighters.
 */
static void aim_split(const UI_SelectState *state, int corner, bool snaps) {
    const SelectPlace first = UI_SelectSeatPlace(state, corner), second = UI_SelectSeatPlace(state, corner + SELECT_CORNERS);
    float to = 1.0f;
    if (first == SELECT_PLACE_NONE && second == SELECT_PLACE_NONE) {
        s_splits[corner].known = false;
        return;
    }
    if (first == SELECT_PLACE_LEFT) {
        to = 0.5f;
    } else if (second == SELECT_PLACE_WHOLE) {
        to = 0.0f;
    }
    corner_split_aim(&s_splits[corner], to, snaps);
}

/**
 * Adds a fighter to its corner: its window, the badge of its number, and at the foot a plate with its name or, once it is ready, with the
 * emblem of its team. A panel in the bay stands over the plate, which is then left out. A press on the window counts as one on that panel.
 * @param page The page.
 * @param state The select state.
 * @param seat The seat.
 * @param fit The width of the bays.
 */
static void add_fighter(Sheet *page, const UI_SelectState *state, int seat, RackFit fit) {
    const UI_SelectSeat *entry = &state->seat[seat];
    const BayView window = seat_window(seat, fit);
    const bool covered = GlassPanel_IsOpen(&s_panels[seat]) && !s_panels[seat].large;
    if (state->waiting[seat]) {
        Rack_Free(page, seat, &window);
    } else {
        const int view = page->count;
        Rack_Window(page, UI_SELECT_ID_CHARACTER_VIEW + seat, &window);
        if (covered && view < SHEET_NODES) {
            page->node[view].graphic_of = UI_SELECT_ID_CHARACTER_ROW + seat;
        }
    }
    if (window.cells.w < SEAT_DRESSED_LEAST) {
        return; /* a window on its way in or out is too slim for more */
    }
    Rack_Number(page, seat, &window, entry->number);
    if (!covered) {
        add_plate(page, seat, &window, entry, state->teams);
    }
}

/**
 * Builds the bays and the racks of the four corners. A corner shows the fighter somebody chooses for, or both of its fighters side
 * by side with a strip of steel between them. It is empty glass while its fighter waits for its turn.
 * @param state The select state.
 * @param snaps Whether the windows of a corner stand in their places at once.
 * @return The page.
 */
static MwuiNode build_seats(const UI_SelectState *state, bool snaps) {
    static Sheet page;
    page.count = 0;
    const RackFit fit = Rack_Fit();
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        const BayView bay = Rack_Bay(corner, fit);
        aim_split(state, corner, snaps);
        /* what a bay leaves in view of its rack has nothing on it */
        for (int slot = 0; slot < RACK_ROWS; slot++) {
            Rack_Cover(&page, corner, slot, fit);
        }
        if (!s_splits[corner].known) {
            if (state->seat[corner].seated) {
                Rack_Dark(&page, &bay);
            } else {
                Rack_Free(&page, corner, &bay);
            }
            continue;
        }
        const float split = seat_split(corner);
        if (split > 0.0f && split < 1.0f) {
            BayView strip = bay;
            strip.cells.x += split * bay.cells.w - 0.5f * SELECT_HALF_GAP;
            strip.cells.w = SELECT_HALF_GAP;
            strip.grow = (MwuiGrow){.x = bay.grow.x + split * bay.grow.w};
            Sheet_Fill(&page, &strip, strip.cells, SEAT_BADGE_PLATE_RGB);
        }
        for (int seat = corner; seat < UI_SELECT_SEATS; seat += SELECT_CORNERS) {
            if (UI_SelectSeatOnShow(seat)) {
                add_fighter(&page, state, seat, fit);
            }
        }
    }
    return Sheet_Close(&page);
}

/**
 * Builds the strap of a console: plain steel, or the category on show with the button that turns it. It is everybody's, as the ring is.
 * @param state The select state.
 * @param side 0 for the left console, 1 for the right one.
 * @return The page.
 */
static MwuiNode build_category(const UI_SelectState *state, int side) {
    static ConsoleStrapPage pages[CONSOLE_SIDES];
    const ConsoleStrap strap = {.text = SelectCategory_Label(state->category), .button = PAGE_STRAP_CAP_KEY, .id = UI_SELECT_ID_CATEGORY + side,
                                .beside = true};
    const ConsoleSide console = side == 0 ? CONSOLE_SIDE_LEFT : CONSOLE_SIDE_RIGHT;
    return ConsoleStrap_Build(state->category_straps ? &strap : nullptr, console, &pages[side]);
}

/** Gives every character on show its square: the one of the cartridge, or one close to the others in a category of a few. */
static void place_characters(const UI_SelectState *state) {
    if (SelectCategory_Gathers(state->category)) {
        SelectSlots_Gather(&s_slots, state->open, state->packs, state->pack_hidden);
    } else {
        SelectSlots_Fill(&s_slots, state->open, state->packs, state->pack_hidden);
    }
}

/**
 * Builds character select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_character(void *state, int *focus_id) {
    enum { UNDER_PANELS = 13 };
    static MwuiNode press, pages[UNDER_PANELS + UI_SELECT_SEATS];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_CHARACTER, select);
    place_characters(select);
    Rack_Take(UI_SELECT_OWNER_CHARACTER, BAY_WIDTH_WIDE);
    *focus_id = character_focus(select, select->drives[0]);
    /* The game forgets where the cursors stood for a new visit and for the next set of fighters. */
    bool fresh = true;
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        fresh = fresh && select->ring.seen[seat] == UI_SELECT_ID_NONE;
    }
    s_sides = window_sides();
    s_tab_room = window_tab_room(s_sides);
    const SelectWindow window = follow_cursors(select, s_sides);
    const RackFit fit = Rack_Fit();
    if (fresh) {
        shut_panels();
    }
    aim_panels(select);
    pages[0] = Rack_Glass(fit);
    pages[1] = build_grid(s_slots.shown > 0 ? s_sides : 0, ring_aside());
    pages[2] = build_ring(select, window);
    pages[3] = build_tabs(window);
    pages[4] = build_dark_grid(fit);
    Rack_Consoles(fit, &pages[5]);
    pages[7] = build_seats(select, fresh);
    pages[8] = build_category(select, 0);
    pages[9] = build_category(select, 1);
    pages[10] = build_pins(select, window);
    /* the options input turns the category with the straps off too */
    press = ConsoleStrap_Press(UI_SELECT_ID_CATEGORY, 0);
    pages[11] = (MwuiNode){.kind = MWUI_PAGE, .children = &press, .child_count = select->category_straps ? 0 : 1};
    pages[12] = build_dark_bays(fit);
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        pages[UNDER_PANELS + seat] = build_panel(select, seat, fit);
    }
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_rack_page, .chrome = PAGE_CHROME_RACKS, .scrolls = MWUI_SCROLLS_SIDEWAYS,
                      MWUI_CHILDREN(pages)};
    return &root;
}

/**
 * Steps the ring, the corners and the panels of the open page: it follows a window of another shape, which holds another part of the ring or has
 * other room for its tabs, and it slides.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
static int step_ring(double seconds) {
    const int sides = window_sides();
    const bool reshaped = sides != s_sides || window_tab_room(sides) != s_tab_room;
    const int status = reshaped ? UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) : MOTECH_OK;
    if (status != MOTECH_OK) {
        return status;
    }
    bool moves = grid_shift_step(&s_ring_shift, seconds);
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        moves = corner_split_step(&s_splits[corner], seconds) || moves;
    }
    for (int seat = 0; seat < UI_SELECT_SEATS; seat++) {
        moves = GlassPanel_Step(&s_panels[seat], seconds) || moves;
        moves = step_dark(&s_dark[seat], seconds) || moves;
    }
    moves = step_dark(&s_dark_grid, seconds) || moves;
    return moves ? UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) : MOTECH_OK;
}

int UI_SelectStep(double seconds) {
    s_ring_stands = UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER && UI_SceneSettled(UI_LAYER_MENU);
    const int status = s_ring_stands ? step_ring(seconds) : MOTECH_OK;
    return status == MOTECH_OK ? Rack_Step(seconds) : status;
}

/* ---- the items of a Trials run, owner 20049 ------------------------------------------------------------------------ */

MwuiCells UI_SelectBagCells(int item) {
    return square_cells(item % GRID_COLUMNS, item / GRID_COLUMNS);
}

/**
 * Builds the squares of the items on the grid of character select: how many of each are left in the bag, in gold how many come
 * along to the match, and the name of the one under the cursor. The model of an item stands in its square.
 * @param bag The bag.
 * @return The page.
 */
static MwuiNode build_bag(const UI_SelectBag *bag) {
    static char words[UI_SELECT_BAG_ITEMS][2][8], name[UI_SELECT_TEXT];
    static Sheet page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_BAG_ITEMS; i++) {
        const UI_SelectItem *item = &bag->item[i];
        const MwuiCells at = UI_SelectBagCells(i);
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_BAG_CELL + i, .bare = 1, .cells = at});
        if (i == bag->cursor) {
            MwuiNode cursor = Sheet_Image(UI_ART_INK_CURSOR, at, 0);
            cursor.rgb = Rack_CornerOf(0).colour;
            Sheet_Put(&page, nullptr, cursor);
        }
        if (item->held == 0) {
            continue;
        }
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_BAG_VIEW + i,
                              .cells = {at.x + (float)GRID_FRAME, at.y + (float)GRID_FRAME, at.w - (float)(2 * GRID_FRAME), at.h - (float)(2 * GRID_FRAME)}});
        Com_Text(words[i][0], sizeof words[i][0], "%c%d", MWUI_LITERAL_PREFIX, item->held - item->brought);
        Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_LABEL, .text_key = words[i][0], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                              .align = MWUI_ALIGN_RIGHT, .cells = {at.x + 16, at.y + 23, 14, 9}});
        if (item->brought > 0) {
            Com_Text(words[i][1], sizeof words[i][1], "%c+%d", MWUI_LITERAL_PREFIX, item->brought);
            Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_LABEL, .text_key = words[i][1], .bare = 1, .thin = 1,
                                  .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT, .cells = {at.x + 4, at.y + 23, 14, 9}});
        }
    }
    const char *under = bag->cursor >= 0 && bag->cursor < UI_SELECT_BAG_ITEMS ? bag->item[bag->cursor].name : "";
    Com_Text(name, sizeof name, "%c%s", MWUI_LITERAL_PREFIX, under);
    Sheet_Put(&page, nullptr, (MwuiNode){.kind = MWUI_LABEL, .text_key = name, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                          .align = MWUI_ALIGN_CENTRE, .cells = k_pack_title});
    return Sheet_Close(&page);
}

/**
 * Builds the page of the items over the glass, the grid and the consoles of character select.
 * @param state The select state.
 * @param focus_id Receives the square under the cursor.
 * @return The root.
 */
static const MwuiNode *select_build_bag(void *state, int *focus_id) {
    static Sheet bays;
    static ConsoleStrapPage straps[CONSOLE_SIDES];
    static MwuiNode pages[8];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_BAG, select);
    bays.count = 0;
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        const BayView bay = Rack_Bay(seat, k_rack_still);
        Rack_Free(&bays, seat, &bay);
        for (int slot = 0; slot < RACK_ROWS; slot++) {
            Rack_Cover(&bays, seat, slot, k_rack_still);
        }
    }
    *focus_id = UI_SELECT_ID_BAG_CELL + select->bag.cursor;
    pages[0] = Rack_Glass(k_rack_still);
    pages[1] = build_grid(0, 0.0f);
    pages[2] = build_bag(&select->bag);
    Rack_Consoles(k_rack_still, &pages[3]);
    pages[5] = Sheet_Close(&bays);
    const ConsoleStrap go = {.text = RomText(ROM_TEXT_CONTINUE), .button = PAGE_STRAP_CAP_KEY, .id = UI_SELECT_ID_BAG_GO, .beside = true};
    pages[6] = ConsoleStrap_Build(&go, CONSOLE_SIDE_LEFT, &straps[CONSOLE_SIDE_LEFT]);
    pages[7] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &straps[CONSOLE_SIDE_RIGHT]);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_rack_page, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(pages)};
    return &root;
}

/* ---- words ------------------------------------------------------------------------------------------------------- */

typedef struct {
    const char *key;
    int rom_id;        /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text;  /* the port label, only when rom_id is 0 */
} SelectWord;

/* The words below with rom_id 0 are port words: the cartridge's string table holds no such text. */
static const SelectWord k_words[] = {
    {"select.back", ROM_TEXT_GO_BACK, nullptr},     {"select.confirm", 0, "CONFIRM"},
    {"select.level.0", ROM_TEXT_EASY, nullptr},     {"select.level.1", ROM_TEXT_NORMAL, nullptr},
    {"select.level.2", 0, "HARD"},                  {"select.head.skin", 0, "SKIN"},
    {"select.head.team", ROM_TEXT_TEAM, nullptr},   {"select.head.level", 0, "DIFFICULTY"},
    {"select.for.bot", 0, "CHOOSE THE BOT"},
    {"select.shut", 0, "NO TRIAL"},                 {"select.shut.arena", 0, "NO ARENA TRIAL"},
};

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
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strcmp(key, "select.named") == 0) {
        return state->named >= 0 && memchr(state->named_title, '\0', sizeof state->named_title) ? state->named_title : nullptr;
    }
    return Rack_Text(key);
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_state;
}

/** Finds the window on a fighter of the Trials or of a paused match by its corner. */
static BayView tree_window(int corner) {
    const bool second = Rack_CornerOf(corner).lower;
    switch (s_state.bays) {
    case UI_SELECT_BAYS_WIDE:
        return BayView_Console((MwuiCells)CONSOLE_BAY_WIDE, s_state.narrow_bays, false);
    case UI_SELECT_BAYS_SHARED:
        return BayView_Console(second ? (MwuiCells)CONSOLE_BAY_SHARED_SECOND : (MwuiCells)CONSOLE_BAY_SHARED, s_state.narrow_bays, false);
    case UI_SELECT_BAYS_MATCHUP:
        return Matchup_FighterView(corner);
    case UI_SELECT_BAYS_RACKED:
        break;
    }
    /* its console has the two bays of the left side alone */
    return BayView_Console(Rack_Bay(corner, k_rack_still).cells, s_state.narrow_bays, !Rack_CornerOf(corner).right);
}

/**
 * Finds the view of a 3D box of any page that has a fighter in a bay.
 * @param node_id The id of the box.
 * @param out Receives the view.
 * @return False for an id that is no 3D box.
 */
static bool view_of(int node_id, BayView *out) {
    const int seat = UI_SelectIdPlace(node_id, UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_SEATS);
    const int tree = UI_SelectIdPlace(node_id, UI_SELECT_ID_TREE_VIEW, SELECT_CORNERS);
    if (seat >= 0) {
        *out = seat_window(seat, Rack_Fit());
        return true;
    }
    if (tree >= 0) {
        *out = tree_window(tree);
        return true;
    }
    if (UI_SelectIdPlace(node_id, UI_SELECT_ID_CAREER_VIEW, SELECT_CORNERS) >= 0) {
        *out = (BayView){.widen = &k_honors_widen, .cells = s_state.career_bay, .hold = MWUI_HOLD_LEFT};
        return true;
    }
    return WeaponSelect_View(node_id, out);
}

int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    BayView view;
    return view_of(node_id, &view) ? BayView_Box(&view, target_w, target_h, out) : MOTECH_ERR_NOT_FOUND;
}

/** Registers character select, weapon select and the items of a run. */
void UI_ScreensSelect(void) {
    (void)Rack_Register(&(const UI_ScreenDef){.owner = UI_SELECT_OWNER_CHARACTER,
                                              .backdrop = UI_BACKDROP_BLACK,
                                              .layer = UI_LAYER_MENU,
                                              .name = "Character select",
                                              .build = select_build_character,
                                              .text = select_text,
                                              .state = &s_state,
                                              .seat_focus = character_focus,
                                              .seat_driven = character_driven,
                                              .type = &UI_SCREEN_FIGHTERS});
    WeaponSelect_Register();
    (void)Rack_Register(&(const UI_ScreenDef){.owner = UI_SELECT_OWNER_BAG,
                                              .backdrop = UI_BACKDROP_BLACK,
                                              .layer = UI_LAYER_MENU,
                                              .name = "Items of a run",
                                              .build = select_build_bag,
                                              .text = select_text,
                                              .state = &s_state,
                                              .type = &UI_SCREEN_FIGHTERS});
}
