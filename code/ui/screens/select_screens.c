/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character select (7), equipment select (8) and join options (12) as UI_Scene trees.
 *
 * Character and equipment select are cartridge pages: two steel consoles, the glass between them and a bay and a rack for
 * each of four seats. Every box is in cells of the menu grid, read from pages 7 and 8 of the menu resource archive. The game
 * renders the 3D characters and items into the MWUI_VIEWPORT nodes.
 *
 * Both pages are square pages: the consoles keep the shape of their pictures at every window shape. A wide window moves them
 * apart in whole columns of the portrait grid, so the grid keeps its three columns in the middle and the columns beside it
 * show empty squares, fainter the farther out they stand. What is left over at the two sides of the window is black. On
 * character select a veil over those squares and the glass deepens from the grid out to each console.
 *
 * Pack characters fill squares beside the grid of character select, ring after ring, and the page is never narrower than
 * their rings: a window with less room shows the whole page smaller.
 *
 * The bays of the fighters have a width of their own on every menu. With the enhanced menus on they stand twice as wide on
 * character select and cover the rack beside them. The change from one menu to the next is a motion of bay_motion.h, and the
 * steel, the rack, the badge of the player and the 3D box all follow the one width it holds.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/bay_motion.h"
#include "ui/mwui_menu.h"
#include "ui/portrait_key.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"

static UI_SelectState s_state = {.named = -1};
/** The bays of the menu that shows them now. */
static BayMotion s_bays;

/** The bays of each menu: their width with the enhanced menus on and how they get there. Off, every bay is the cartridge's. */
static const struct {
    int owner, enhanced;
    BayTransition how;
} k_menu_bays[] = {
    {UI_SELECT_OWNER_CHARACTER, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE},
    {UI_SELECT_OWNER_EQUIPMENT, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE},
};

void UI_SelectBaysTake(int owner) {
    for (size_t i = 0; i < sizeof k_menu_bays / sizeof k_menu_bays[0]; i++) {
        if (k_menu_bays[i].owner != owner) {
            continue;
        }
        const int width = s_state.enhanced ? k_menu_bays[i].enhanced : BAY_WIDTH_CLASSIC;
        /* a menu as wide as the one before keeps its pillars still and only the picture changes */
        const bool still = k_menu_bays[i].how == BAY_DOOR_SLIDE && s_state.enhanced && width == bay_motion_width(&s_bays);
        BayTransition transition = BAY_CROSSFADE;
        if (!still)
            transition = s_state.enhanced ? k_menu_bays[i].how : BAY_SNAP;
        bay_motion_aim(&s_bays, owner, width, transition);
        return;
    }
}

int UI_SelectTick(void) {
    if (!bay_motion_moves(&s_bays) || UI_ScreenTop(UI_LAYER_MENU) != s_bays.menu || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK; /* the bays move once the doors of their menu have shut */
    }
    return bay_motion_step(&s_bays) ? UI_ScreenRefresh(s_bays.menu) : MOTECH_OK;
}

/** The slots of a rack, and the most nodes one page of a select tree builds. */
enum { RACK_SLOTS = 6, PAGE_NODES_MAX = 128 };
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
/** The words of a free seat, in the bay of the cartridge. */
static const MwuiCells k_free[UI_SELECT_PLAYERS] = {{26, 47, 21, 12}, {241, 47, 21, 12}, {26, 160, 21, 12}, {242, 160, 21, 12}};
/** The room the item of each seat turns in, above its name. */
static const MwuiCells k_item[UI_SELECT_PLAYERS] = {{103, 8, 79, 45}, {103, 51, 79, 45}, {103, 92, 79, 45}, {103, 132, 79, 45}};
/** The most columns of empty squares on each side of the portrait grid, and the side of a square of it. */
enum { RINGS_MAX = 20, GRID_CELL = 34 };
/** The page with three columns of squares between the consoles, wider by one column on each side at a time. */
enum { PAGE_THREE_COLUMNS = 306, PAGE_STEP = 2 * GRID_CELL };
static const MwuiWiden k_widen = {.from = PAGE_THREE_COLUMNS, .by = PAGE_STEP, .most = PAGE_THREE_COLUMNS + PAGE_STEP * RINGS_MAX,
                                  .left = 102, .right = 102};
/** The pack characters a ring holds: a column of six squares on each side of the grid. */
enum { PACK_RING = 12 };
/** The square page of character select, whose boxes point at it: it stays as wide as the rings of its cast need. */
static MwuiWiden s_character_widen;

/**
 * Finds how character select takes a window: as equipment select does, and never narrower than the rings of a full page of
 * the cast. The width comes from the whole cast, so every page of it is alike and the 3D boxes stand where the page is built.
 * @param packs Pack characters of the cast.
 * @return The widening.
 */
static MwuiWiden character_widen(int packs) {
    MwuiWiden widen = k_widen;
    if (packs > 0) {
        const int most = packs < UI_SELECT_PACK_PAGE ? packs : UI_SELECT_PACK_PAGE;
        widen.least = (float)(PAGE_THREE_COLUMNS + PAGE_STEP * ((most - 1) / PACK_RING + 1));
    }
    return widen;
}

static const float k_item_name_y[UI_SELECT_PLAYERS] = {53, 96, 137, 177};
static const float k_dot_y[UI_SELECT_PLAYERS] = {46, 88, 130, 170};

/** The cell rows the pane of both pages starts and ends at. */
enum { GLASS_TOP = 8, GLASS_END = 212 };

/** Some rows of a glow of that pane. */
#define SELECT_GLOW(key, side, bx, by, row, rows) PAGE_WIDE_GLOW(key, side, bx, by, row, rows, GLASS_TOP, GLASS_END)

/** The glass both pages share, as tall as the portrait grid. The bands of the glows run on into the rows above and under. */
static const MwuiNode k_glass[] = {
    PAGE_WIDE_GLASS(90, GLASS_TOP, 105, GLASS_END - GLASS_TOP),
    SELECT_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 8, 2, 10),
    SELECT_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183),
    SELECT_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 201, 171, 11),
    SELECT_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 8, 2, 10),
    SELECT_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 18, 0, 183),
    SELECT_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 201, 171, 11),
};

/** The steel of each side. */
static const MwuiNode k_console_left[] = {
    PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217),
    PAGE_PICTURE(UI_ART_RACK_LEFT_UPPER, 52, 13, 33, 83),
    PAGE_PICTURE(UI_ART_RACK_LEFT_LOWER, 52, 126, 33, 81),
};
static const MwuiNode k_console_right[] = {
    PAGE_PICTURE(UI_ART_CONSOLE_RIGHT, 182, 2, 100, 217),
    PAGE_PICTURE(UI_ART_RACK_RIGHT_UPPER, 199, 13, 33, 83),
    PAGE_PICTURE(UI_ART_RACK_RIGHT_LOWER, 199, 126, 33, 81),
};
#define SELECT_GLASS {.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)}
#define SELECT_LEFT(nodes) {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(nodes)}
#define SELECT_RIGHT(nodes) {.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, MWUI_CHILDREN(nodes)}

/**
 * Finds the side of the page the console of a seat stays with.
 * @param seat The seat.
 * @return The hold of every box of the seat.
 */
static MwuiHold seat_hold(int seat) {
    return seat_is_right(seat) ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT;
}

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
 * Adds a node that stays with the console of a seat.
 * @param page The page.
 * @param seat The seat.
 * @param node The node.
 */
static void add_seat(PageNodes *page, int seat, MwuiNode node) {
    node.hold = seat_hold(seat);
    add(page, node);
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
    add_seat(page, seat, picture(plates[seat][slot], slot_cells(seat, slot), 0));
}

/**
 * Finds the bay of a seat on character select. A wider one grows over the rack beside it and stays at its edge of the page.
 * @param seat The seat.
 * @param percent The width in percent of the cartridge's.
 * @return The box.
 */
static MwuiCells wide_bay(int seat, int percent) {
    MwuiCells bay = k_bay[seat];
    const float width = percent > 100 ? floorf(bay.w * (float)percent / 100.0f + 0.5f) : bay.w;
    if (seat_is_right(seat)) {
        bay.x -= width - bay.w;
    }
    bay.w = width;
    return bay;
}

/** The badge of a player: its side, how far it stands in from the top and the inner edge of the bay, and the pips under it. */
enum { PLAYER_BADGE = 10, PLAYER_BADGE_IN = 4, PIP = 3, PIP_STEP = 4 };
/** The widths of the rim of a badge and of its bar, in cells. */
static const float k_badge_rim = 0.5f, k_badge_bar = 1.5f;

/** The colours of the badge of a player, the bars by seat, as 0xRRGGBB, and the bank of the thin font of its number. */
static const struct {
    uint32_t plate;
    uint32_t rim;
    uint32_t bar[UI_SELECT_PLAYERS];
    int number;
} k_badge = {
    .plate = 0x23272E,
    .rim = 0x8A919C,
    .bar = {0xE03A44, 0x2EC27E, 0x4092F5, 0xF2B830},
    .number = UI_FONT_STYLE_THIN_WHITE,
};

/**
 * Finds the box of the badge of a player, in the corner of the bay at its top and on the side of the grid.
 * @param seat The seat.
 * @param bay The bay.
 * @return The box.
 */
static MwuiCells player_badge_cells(int seat, MwuiCells bay) {
    const float x = seat_is_right(seat) ? bay.x + PLAYER_BADGE_IN : bay.x + bay.w - PLAYER_BADGE_IN - PLAYER_BADGE;
    return (MwuiCells){x, bay.y + PLAYER_BADGE_IN, PLAYER_BADGE, PLAYER_BADGE};
}

/**
 * Adds a solid box of one colour to a seat.
 * @param page The page.
 * @param seat The seat.
 * @param cells The box.
 * @param rgb The colour.
 * @param alpha The draw alpha.
 */
static void add_colour(PageNodes *page, int seat, MwuiCells cells, uint32_t rgb, int alpha) {
    add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = alpha, .cells = cells});
}

/**
 * Adds the badge of a player to its bay: a dark metal plate in a rim, a thin bar in the colour of the player along the edge
 * of the bay it is docked to and the number of the player beside the bar. The numbers of the archive's badges count costumes
 * and end at 3, so the number comes from the font.
 * @param page The page.
 * @param seat The seat.
 * @param bay The bay.
 */
static void add_player_badge(PageNodes *page, int seat, MwuiCells bay) {
    static const char *const numbers[UI_SELECT_PLAYERS] = {"=1", "=2", "=3", "=4"};
    const MwuiCells at = player_badge_cells(seat, bay);
    const MwuiCells plate = {at.x + k_badge_rim, at.y + k_badge_rim, at.w - 2.0f * k_badge_rim, at.h - 2.0f * k_badge_rim};
    MwuiCells bar = plate, number = plate;
    bar.w = k_badge_bar;
    number.w -= k_badge_bar;
    if (seat_is_right(seat)) {
        number.x += k_badge_bar;
    } else {
        bar.x += number.w;
    }
    add_colour(page, seat, at, k_badge.rim, BADGE_ALPHA_CHOSEN);
    add_colour(page, seat, plate, k_badge.plate, BADGE_ALPHA_CHOSEN);
    add_colour(page, seat, bar, k_badge.bar[seat], BADGE_ALPHA_CHOSEN);
    add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = numbers[seat], .bare = 1, .thin = 1,
                                    .bank = k_badge.number, .align = MWUI_ALIGN_CENTRE, .cells = number});
}

/**
 * Adds a pip for each costume a player may wear under the badge of the player, the worn one lit. A wide bay covers the rack
 * that shows them in the cartridge's menu.
 * @param page The page.
 * @param seat The seat.
 * @param bay The bay.
 * @param worn The costume.
 * @param costumes How many there are.
 */
static void add_costume_pips(PageNodes *page, int seat, MwuiCells bay, int worn, int costumes) {
    const MwuiCells badge = player_badge_cells(seat, bay);
    const int count = costumes < UI_SELECT_COSTUMES ? costumes : UI_SELECT_COSTUMES;
    for (int i = 0; count > 1 && i < count; i++) {
        const float x = seat_is_right(seat) ? badge.x + (float)(PIP_STEP * i)
                                            : badge.x + badge.w - PIP - (float)(PIP_STEP * (count - 1 - i));
        add_colour(page, seat, (MwuiCells){x, badge.y + badge.h + 1.0f, PIP, PIP}, k_badge.bar[seat],
                   i == worn ? BADGE_ALPHA_CHOSEN : BADGE_ALPHA_IDLE);
    }
}

/**
 * Adds the part of the racks of a side that the bays beside them leave free, while the bays slide over them.
 * @param page The page.
 * @param side The seat of the upper bay of the side.
 * @param percent The width of the bays.
 */
static void add_cut_racks(PageNodes *page, int side, int percent) {
    static const char *const art[UI_SELECT_PLAYERS] = {UI_ART_RACK_LEFT_UPPER, UI_ART_RACK_RIGHT_UPPER, UI_ART_RACK_LEFT_LOWER,
                                                       UI_ART_RACK_RIGHT_LOWER};
    for (int seat = side; seat < UI_SELECT_PLAYERS; seat += 2) {
        const bool lower = seat_is_lower(seat);
        const float rack_x = seat_is_right(seat) ? 199.0f : 52.0f;
        const float rack_y = lower ? 126.0f : 13.0f;
        const MwuiCells rack = {rack_x, rack_y, 33, lower ? 81.0f : 83.0f};
        const MwuiCells bay = wide_bay(seat, percent);
        const float from = seat_is_right(seat) ? rack.x : bay.x + bay.w;
        const float to = seat_is_right(seat) ? bay.x : rack.x + rack.w;
        if (to <= from) {
            continue;
        }
        MwuiNode piece = picture(art[seat], (MwuiCells){from, rack.y, to - from, rack.h}, 0);
        piece.part = (MwuiCells){from - rack.x, 0, to - from, rack.h};
        add_seat(page, side, piece);
    }
}

/**
 * Adds the steel of a side with its two bays cut out, for bays wider than the ones its picture leaves open.
 * @param page The page.
 * @param side The seat of the upper bay of the side.
 * @param percent The width of the bays.
 */
static void add_cut_console(PageNodes *page, int side, int percent) {
    const float left = seat_is_right(side) ? 182.0f : 2.0f, top = 2.0f, width = 100.0f, height = 217.0f;
    const MwuiCells upper = wide_bay(side, percent), lower = wide_bay(side + 2, percent);
    const float over = upper.y + upper.h, under = lower.y + lower.h, end = upper.x + upper.w;
    const MwuiCells pieces[] = {
        {left, top, upper.x - left, height},          {end, top, left + width - end, height},
        {upper.x, top, upper.w, upper.y - top},       {upper.x, over, upper.w, lower.y - over},
        {upper.x, under, upper.w, top + height - under},
    };
    for (size_t i = 0; i < sizeof pieces / sizeof pieces[0]; i++) {
        MwuiNode piece = picture(seat_is_right(side) ? UI_ART_CONSOLE_RIGHT : UI_ART_CONSOLE_LEFT, pieces[i], 0);
        piece.part = (MwuiCells){pieces[i].x - left, pieces[i].y - top, pieces[i].w, pieces[i].h};
        add_seat(page, side, piece);
    }
}

/**
 * Adds the bay of a seat: the box the game draws the character into, or the glass and the dots of a free seat, which a seat
 * shows too while its character is not there yet.
 * @param page The page.
 * @param seat The seat.
 * @param drawn Whether the game draws a character into the bay.
 * @param view The id of the 3D box of seat 0.
 * @param bay The box of the bay.
 */
static void add_bay(PageNodes *page, int seat, bool drawn, int view, MwuiCells bay) {
    if (drawn) {
        const int black = bay_motion_black(&s_bays);
        add_seat(page, seat, (MwuiNode){.kind = MWUI_VIEWPORT, .id = view + seat, .window = 1, .cells = bay});
        if (black > 0) {
            add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .alpha = black, .cells = bay});
        }
        return;
    }
    const MwuiNode glass[] = {PAGE_BAY_GLASS(bay.x, bay.y, bay.w, bay.h)};
    for (size_t i = 0; i < sizeof glass / sizeof glass[0]; i++) {
        add_seat(page, seat, glass[i]);
    }
    add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.free", .bare = 1, .thin = 1,
                                    .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT,
                                    .cells = {k_free[seat].x + bay.x - k_bay[seat].x + floorf(0.5f * (bay.w - k_bay[seat].w)),
                                              k_free[seat].y, k_free[seat].w, k_free[seat].h}});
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

/**
 * Builds the steel of both sides around bays of a width.
 * @param percent The width.
 * @param pages Receives the left side and the right side.
 */
static void build_consoles(int percent, MwuiNode pages[2]) {
    static PageNodes sides[2];
    pages[0] = (MwuiNode)SELECT_LEFT(k_console_left);
    pages[1] = (MwuiNode)SELECT_RIGHT(k_console_right);
    for (int side = 0; percent > BAY_WIDTH_CLASSIC && side < 2; side++) {
        sides[side].count = 0;
        add_cut_console(&sides[side], side, percent);
        add_cut_racks(&sides[side], side, percent);
        pages[side] = page_of(&sides[side]);
    }
}

/* ---- character select, owner 7 ---------------------------------------------------------------------------------- */

/** One character of the grid, in roster order: its picture and the square it stands in. */
static const struct {
    const char *portrait;
    int column, row;
} k_roster[UI_SELECT_ROSTER] = {
    {"0035", 1, 1}, {"0022", 0, 2}, {"0029", 1, 0}, {"0026", 2, 0}, {"0020", 2, 3}, {"0032", 2, 2},
    {"0023", 2, 1}, {"0027", 1, 3}, {"0025", 0, 4}, {"0024", 0, 0}, {"0028", 0, 1}, {"0033", 1, 4},
    {"0034", 0, 5}, {"0031", 1, 5}, {"0021", 2, 5}, {"0030", 0, 3}, {"0036", 2, 4},
};
/** The square of the question mark. */
enum { RANDOM_COLUMN = 1, RANDOM_ROW = 2 };
/** The corner of the portrait grid, its columns and rows, and the frame around the portrait in a square of it. */
enum { GRID_X = 91, GRID_Y = 8, GRID_COLUMNS = 3, GRID_ROWS = 6, GRID_FRAME = 2, GRID_ALPHA = 80 };

/* The words of each strap and its round button. The archive's picture of the button is 11 by 13 and shown round. */
static const MwuiNode k_character_strap_left[] = {
    PAGE_WORDS("select.skins.left", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 18, 108, 42, 9),
    PAGE_PICTURE(UI_ART_MEDALLION_LEFT, 63, 105, 13, 13),
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_COSTUME, .bare = 1, .cells = {28, 104, 50, 14}},
};
static const MwuiNode k_character_strap_right[] = {
    PAGE_WORDS("select.skins.right", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 42, 9),
    PAGE_PICTURE(UI_ART_MEDALLION_RIGHT, 208, 105, 13, 13),
};

/**
 * Builds a picture that stands on the grid. It fades in once the doors have shut, as the portraits and the cursors do.
 * @param key The image key.
 * @param cells Its box.
 * @return The node.
 */
static MwuiNode grid_picture(const char *key, MwuiCells cells) {
    MwuiNode node = picture(key, cells, 0);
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
    return (MwuiCells){at.x + GRID_FRAME, at.y + GRID_FRAME, at.w - 2 * GRID_FRAME, at.h - 2 * GRID_FRAME};
}

/**
 * Veils the glass beside the grid on both sides, from the grid to the console. It is drawn under the portraits, so the pack
 * characters that stand out there keep their light, and under the consoles, which clip it to the glass. A window with no
 * room beside the grid gives it no width.
 * @param page The page.
 * @param ends The pane it is a layer of.
 */
static void add_veils(PageNodes *page, MwuiSoft ends) {
    static const struct {
        const char *key;
        float x;
        MwuiHold hold;
    } veils[] = {{UI_SHADE_VEIL_LEFT, GRID_X, MWUI_HOLD_LEFT_CENTRE},
                 {UI_SHADE_VEIL_RIGHT, GRID_X + GRID_CELL * GRID_COLUMNS, MWUI_HOLD_CENTRE_RIGHT}};
    for (size_t i = 0; i < sizeof veils / sizeof veils[0]; i++) {
        add(page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = veils[i].key, .fit = MWUI_FIT_STRETCH, .hold = veils[i].hold,
                             .cells = {veils[i].x, GLASS_TOP, 0, GLASS_END - GLASS_TOP}, .soft = ends});
    }
}

/**
 * Builds the portrait grid: its empty squares, the fainter ones a wide window shows beside it, a portrait for every character
 * the player may choose, the question mark and the cursor of each seat, on its character or on the question mark.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_grid(const UI_SelectState *state) {
    static const char *const cursors[UI_SELECT_PLAYERS] = UI_ART_CURSORS;
    static PageNodes page;
    page.count = 0;
    /* The squares run the whole height of the glass, so they clear at its two ends with it. */
    const MwuiSoft ends = {GLASS_TOP, GLASS_END, PAGE_SOFT_ROWS};
    for (int i = 0; i < GRID_COLUMNS * GRID_ROWS; i++) {
        MwuiNode square = picture(UI_ART_CELL, square_cells(i % GRID_COLUMNS, i / GRID_COLUMNS), GRID_ALPHA);
        square.soft = ends;
        add(&page, square);
    }
    for (int ring = 0; ring < RINGS_MAX; ring++) {
        const int beside[] = {-1 - ring, GRID_COLUMNS + ring};
        for (size_t side = 0; side < sizeof beside / sizeof beside[0]; side++) {
            /* One column of squares: the picture of a square repeats down it, a square to its 34 rows. */
            MwuiCells column = square_cells(beside[side], 0);
            column.h = GRID_CELL * GRID_ROWS;
            add(&page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_CELL, .fit = MWUI_FIT_TILE_DOWN, .spare = 1,
                                  .alpha = PageRingAlpha(ring, GRID_ALPHA), .cells = column, .soft = ends});
        }
    }
    add_veils(&page, ends);
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        if (!state->open[i]) {
            continue;
        }
        const MwuiCells at = portrait_cells(k_roster[i].column, k_roster[i].row);
        add(&page, grid_picture(k_roster[i].portrait, at));
        add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_CELL + i, .bare = 1, .cells = at});
    }
    const MwuiCells random = portrait_cells(RANDOM_COLUMN, RANDOM_ROW);
    add(&page, grid_picture(UI_ART_PORTRAIT_RANDOM, random));
    add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_RANDOM, .bare = 1, .cells = random});
    for (int i = UI_SELECT_PLAYERS - 1; i >= 0; i--) {
        const UI_SelectSeat *seat = &state->seat[i];
        const bool asks = state->cursor[i] == UI_SELECT_ID_CHARACTER_RANDOM;
        if (seat->seated && seat->cell >= 0 && (asks || seat->cell < UI_SELECT_ROSTER)) {
            const int column = asks ? RANDOM_COLUMN : k_roster[seat->cell].column;
            const int row = asks ? RANDOM_ROW : k_roster[seat->cell].row;
            add(&page, grid_picture(cursors[i], square_cells(column, row)));
        }
    }
    return page_of(&page);
}

/** The title under the grid. It widens with the page, so a long title has room. */
static const MwuiCells k_pack_title = {91, 212, 102, 10};
/** The arrows beside the title: the picture, half again as tall as the letters, the box that takes the pointer and the frame of
 * the cursor. */
static const struct {
    int id;
    const char *art;
    MwuiCells arrow, button, frame;
} k_pack_arrows[] = {
    {UI_SELECT_ID_PACK_PREV, UI_ART_ARROW_LEFT, {79, 211, 5, 11}, {72, 208, 19, 14}, {74, 208, 15, 14}},
    {UI_SELECT_ID_PACK_NEXT, UI_ART_ARROW_RIGHT, {200, 211, 5, 11}, {193, 208, 19, 14}, {195, 208, 15, 14}},
};
/** The page readout, in the middle over the grid, where nothing else ever stands. */
static const MwuiCells k_pack_readout = {112, 0, 60, 8};

/**
 * Finds the square of a pack character beside the grid: ring after ring outward, row by row, left before right.
 * @param place Place in the cast.
 * @param column Receives the column of the square.
 * @param row Receives its row.
 */
static void pack_square(int place, int *column, int *row) {
    const int ring = place / PACK_RING;
    *column = place % 2 == 0 ? -1 - ring : GRID_COLUMNS + ring;
    *row = place % PACK_RING / 2;
}

static int character_focus(void *state, int seat);

/**
 * Finds the square over an arrow: the lowest one of the ring next to the grid on that side that shows a character.
 * @param state The select state.
 * @param side 0 for the left side, 1 for the right one.
 * @return The id of its button, or that of the question mark when the side shows none.
 */
static int over_arrow(const UI_SelectState *state, int side) {
    const int shown = UI_SelectPackShown(state);
    for (int place = PACK_RING - 2 + side; place >= 0; place -= 2) {
        if (place < shown && !state->pack_hidden[place]) {
            return UI_SELECT_ID_PACK_CELL + state->page * UI_SELECT_PACK_PAGE + place;
        }
    }
    return UI_SELECT_ID_CHARACTER_RANDOM;
}

/**
 * Adds the arrows between the pages of the cast and the page readout. The arrow a seat stands on wears the frame of that seat.
 * Each leads to the other one and up into the grid: the square nearest to an arrow is one of the grid, not the other arrow. The
 * picture has no id, since the light of the row under the cursor runs down to half and would dim it.
 * @param page The page.
 * @param state The select state.
 */
static void add_pages(PageNodes *page, const UI_SelectState *state) {
    static const char *const cursors[UI_SELECT_PLAYERS] = UI_ART_CURSORS;
    static MwuiStep steps[sizeof k_pack_arrows / sizeof k_pack_arrows[0]];
    steps[0] = (MwuiStep){.right = UI_SELECT_ID_PACK_NEXT, .up = over_arrow(state, 0)};
    steps[1] = (MwuiStep){.left = UI_SELECT_ID_PACK_PREV, .up = over_arrow(state, 1)};
    for (size_t a = 0; a < sizeof k_pack_arrows / sizeof k_pack_arrows[0]; a++) {
        add(page, grid_picture(k_pack_arrows[a].art, k_pack_arrows[a].arrow));
        add(page, (MwuiNode){.kind = MWUI_BUTTON, .id = k_pack_arrows[a].id, .bare = 1, .cells = k_pack_arrows[a].button,
                             .step = &steps[a]});
        for (int i = UI_SELECT_PLAYERS - 1; i >= 0; i--) {
            if (character_focus((void *)state, i) == k_pack_arrows[a].id) {
                add(page, grid_picture(cursors[i], k_pack_arrows[a].frame));
            }
        }
    }
    add(page, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.pack.page", .bare = 1, .thin = 1,
                         .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .cells = k_pack_readout});
}

/**
 * Builds what the pack characters add to the grid: a portrait and a button for each, the cursor of each seat that stands on
 * one and the title of the one a cursor moved to last.
 * @param state The select state.
 * @return The page, with no node while there is no pack character.
 */
static MwuiNode build_cast(const UI_SelectState *state) {
    static const char *const cursors[UI_SELECT_PLAYERS] = UI_ART_CURSORS;
    static char keys[UI_SELECT_PACK_PAGE][16];
    static PageNodes page;
    page.count = 0;
    const int first = state->page * UI_SELECT_PACK_PAGE, shown = UI_SelectPackShown(state);
    int column = 0, row = 0;
    for (int i = 0; i < shown; i++) {
        if (state->pack_hidden[i]) {
            continue;
        }
        pack_square(i, &column, &row);
        const MwuiCells at = portrait_cells(column, row);
        UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + first + i, keys[i]);
        add(&page, grid_picture(keys[i], at));
        add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_PACK_CELL + first + i, .bare = 1, .cells = at});
    }
    for (int i = UI_SELECT_PLAYERS - 1; i >= 0; i--) {
        const UI_SelectSeat *seat = &state->seat[i];
        const int place = seat->cell - UI_SELECT_ROSTER - first;
        if (seat->seated && state->cursor[i] == UI_SELECT_ID_NONE && place >= 0 && place < shown) {
            pack_square(place, &column, &row);
            add(&page, grid_picture(cursors[i], square_cells(column, row)));
        }
    }
    if (UI_SelectPackPages(state->packs) > 1) {
        add_pages(&page, state);
    }
    if (state->named >= first && state->named < first + shown) {
        add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.named", .bare = 1, .thin = 1,
                              .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_SPAN,
                              .cells = k_pack_title});
    }
    return page_of(&page);
}

/**
 * Builds the bays and the racks of the seats, each bay with the badge of its player. The badges of the costumes a seat may wear
 * stand at the end of its rack next to the strap and every other slot is covered. Bays that cover the racks show the costumes
 * as pips under the badge of the player.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_seats(const UI_SelectState *state) {
    static const char *const badges[UI_SELECT_PLAYERS][UI_SELECT_COSTUMES] = UI_ART_COSTUMES;
    static PageNodes page;
    page.count = 0;
    const int width = bay_motion_width(&s_bays);
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectSeat *seat = &state->seat[i];
        const MwuiCells bay = wide_bay(i, width);
        add_bay(&page, i, seat->seated && !state->waiting[i], UI_SELECT_ID_CHARACTER_VIEW, bay);
        for (int slot = 0; width <= BAY_WIDTH_CLASSIC && slot < RACK_SLOTS; slot++) {
            const int costume = seat_is_lower(i) ? slot : RACK_SLOTS - 1 - slot;
            if (!seat->seated || costume >= seat->costumes || costume >= UI_SELECT_COSTUMES) {
                add_plate(&page, i, slot);
                continue;
            }
            add_seat(&page, i, picture(badges[i][costume], badge_cells(i, slot),
                                       costume == seat->costume ? BADGE_ALPHA_CHOSEN : BADGE_ALPHA_IDLE));
        }
        if (!seat->seated) {
            continue;
        }
        add_player_badge(&page, i, bay);
        if (width > BAY_WIDTH_CLASSIC) {
            add_costume_pips(&page, i, bay, seat->costume, seat->costumes);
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
    if (select->cursor[seat] != UI_SELECT_ID_NONE) {
        return select->cursor[seat];
    }
    const int cell = select->seat[seat].cell;
    if (cell >= 0 && cell < UI_SELECT_ROSTER) {
        return UI_SELECT_ID_CHARACTER_CELL + cell;
    }
    if (cell < 0 || cell - UI_SELECT_ROSTER >= select->packs) {
        return UI_SELECT_ID_NONE;
    }
    const int place = cell - UI_SELECT_ROSTER - select->page * UI_SELECT_PACK_PAGE;
    /* A player whose character is on another page rests on the arrow. */
    return place >= 0 && place < UI_SelectPackShown(select) ? UI_SELECT_ID_PACK_CELL + cell - UI_SELECT_ROSTER
                                                            : UI_SELECT_ID_PACK_NEXT;
}

/**
 * Builds character select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_character(void *state, int *focus_id) {
    static MwuiNode pages[8];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_CHARACTER, select);
    UI_SelectBaysTake(UI_SELECT_OWNER_CHARACTER);
    *focus_id = character_focus(select, 0);
    s_character_widen = character_widen(select->packs);
    pages[0] = (MwuiNode)SELECT_GLASS;
    pages[1] = build_grid(select);
    pages[2] = build_cast(select);
    build_consoles(bay_motion_width(&s_bays), &pages[3]);
    pages[5] = build_seats(select);
    pages[6] = (MwuiNode)SELECT_LEFT(k_character_strap_left);
    pages[7] = (MwuiNode)SELECT_RIGHT(k_character_strap_right);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &s_character_widen, .chrome = PAGE_CHROME_RACKS,
                      MWUI_CHILDREN(pages)};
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

static const MwuiNode k_equip_strap_left[] = {
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 16, 108, 44, 9),
};
static const MwuiNode k_equip_strap_right[] = {
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 44, 9),
};

/**
 * Builds the bays and the racks of the seats: the badge of the item in each column and OK in the last slot. The rack of a
 * player who chooses takes the cursor of that player alone, also while a bay that closes still covers what it shows.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_racks(const UI_SelectState *state) {
    static PageNodes page;
    page.count = 0;
    const int width = bay_motion_width(&s_bays);
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectLoadout *loadout = &state->loadout[i];
        const MwuiCells bay = wide_bay(i, width);
        add_bay(&page, i, loadout->seated && !state->waiting[i], UI_SELECT_ID_EQUIP_VIEW, bay);
        if (loadout->seated) {
            add_player_badge(&page, i, bay);
        }
        for (int slot = 0; slot < RACK_SLOTS; slot++) {
            const bool ok = slot == UI_SELECT_EQUIP_COLUMNS;
            if (!loadout->seated || (loadout->fixed && !ok)) {
                if (width <= BAY_WIDTH_CLASSIC) {
                    add_plate(&page, i, slot);
                }
                continue;
            }
            const char *key = UI_ART_OK;
            if (!ok) {
                (void)snprintf(s_badge_keys[i][slot], sizeof s_badge_keys[i][slot], "%04d", loadout->badge[slot]);
                key = s_badge_keys[i][slot];
            }
            const MwuiCells at = badge_cells(i, slot);
            if (width <= BAY_WIDTH_CLASSIC) {
                add_seat(&page, i, (MwuiNode){.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = at});
                add_seat(&page, i, picture(key, at, slot == loadout->column || !loadout->choosing ? BADGE_ALPHA_CHOSEN
                                                                                                  : BADGE_ALPHA_IDLE));
            }
            if (loadout->choosing) {
                add_seat(&page, i, (MwuiNode){.kind = ok ? MWUI_BUTTON : MWUI_CHOICE, .id = UI_SelectEquipRow(i, slot),
                                              .bare = 1, .seat = i + 1, .cells = slot_cells(i, slot)});
            }
        }
    }
    return page_of(&page);
}

/**
 * Builds what stands between the consoles: the anchor dot of every seat, and for a player who chooses the wire from the
 * slot under the cursor to the dot, the room of the 3D item and its name. A wire bends beside its rack at every window
 * width: the straight piece stays with the console and the slope widens from the elbow to the middle. A wire with no
 * slope widens as a whole.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_items(const UI_SelectState *state) {
    static const char *const names[UI_SELECT_PLAYERS] = {"select.item.0", "select.item.1", "select.item.2", "select.item.3"};
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const UI_SelectLoadout *loadout = &state->loadout[i];
        add(&page, picture(UI_ART_DOT, (MwuiCells){138, k_dot_y[i], 6, 6}, ITEM_NAME_ALPHA));
        if (!loadout->choosing || loadout->fixed || loadout->column < 0 || loadout->column >= UI_SELECT_EQUIP_COLUMNS) {
            continue;
        }
        const Wire *wire = &k_wires[i][loadout->column];
        const MwuiHold to_middle = seat_is_right(i) ? MWUI_HOLD_CENTRE_RIGHT : MWUI_HOLD_LEFT_CENTRE;
        MwuiNode straight = picture(UI_ART_WIRE, wire->straight, ITEM_NAME_ALPHA);
        straight.hold = wire->slope ? seat_hold(i) : to_middle;
        add(&page, straight);
        if (wire->slope) {
            MwuiNode slope = picture(wire->slope, wire->bent, ITEM_NAME_ALPHA);
            slope.hold = to_middle;
            add(&page, slope);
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
    const int column = loadout->fixed ? UI_SELECT_EQUIP_COLUMNS : loadout->column;
    return column >= 0 && column < UI_SELECT_EQUIP_ROWS ? UI_SelectEquipRow(seat, column) : UI_SELECT_ID_NONE;
}

/**
 * Builds equipment select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_equipment(void *state, int *focus_id) {
    static MwuiNode pages[7];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_EQUIPMENT, select);
    UI_SelectBaysTake(UI_SELECT_OWNER_EQUIPMENT);
    *focus_id = equipment_focus(select, 0);
    pages[0] = (MwuiNode)SELECT_GLASS;
    build_consoles(bay_motion_width(&s_bays), &pages[1]);
    pages[3] = build_racks(select);
    pages[4] = build_items(select);
    pages[5] = (MwuiNode)SELECT_LEFT(k_equip_strap_left);
    pages[6] = (MwuiNode)SELECT_RIGHT(k_equip_strap_right);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_widen, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(pages)};
    return &root;
}

/* ---- bot configuration, owner 12 -------------------------------------------------------------------------------- */

/** One line of what the upper bay says. */
#define JOIN_LINE(key, y) PAGE_WORDS(key, UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, y, 66, 10)

static const MwuiNode k_join_glass[] = {PAGE_SETUP_GLASS};
static const MwuiNode k_join_left[] = {
    PAGE_BAY_GLASS(18, 15, 66, 80),
    PAGE_CONSOLE_LEFT,
    JOIN_LINE("select.join.move", 36),
    JOIN_LINE("select.join.sides", 45),
    JOIN_LINE("select.join.choose", 55),
    JOIN_LINE("select.join.character", 64),
    PAGE_WORDS("select.join.strap", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 18, 108, 42, 9),
    PAGE_STRAP_BUTTON,
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_JOIN_TEAM, .bare = 1, .strap = 1, .cells = {17, 104, 60, 14}},
};
static const MwuiNode k_join_bar[] = {PAGE_CONSOLE_BAR};
/* The lower bay is a window on the arena, or for a Gauntlet the glass of one. */
static const MwuiNode k_join_arena[] = {{.kind = MWUI_VIEWPORT, .window = 1, .cells = {18, 128, 66, 79}}};
static const MwuiNode k_join_gauntlet[] = {PAGE_GAUNTLET_BAY};

/** The rows of the bots: the top of the first and the cells from one to the next. */
enum { JOIN_ROW_Y = 36, JOIN_ROW_PITCH = 56 };
/** The alpha of the words of a row the cursor is not on. */
enum { JOIN_IDLE_ALPHA = 160 };

/**
 * Adds the row of one bot: its portrait in the frame of its team, the name plate with its difficulty and team badge, and the
 * arrows on the row under the cursor.
 * @param page The page.
 * @param state The select state.
 * @param bot The bot.
 */
static void add_bot(PageNodes *page, const UI_SelectState *state, int bot) {
    static const char *const names[UI_SELECT_BOTS] = {"select.bot.name.0", "select.bot.name.1", "select.bot.name.2"};
    static const char *const tiers[UI_SELECT_BOTS] = {"select.bot.tier.0", "select.bot.tier.1", "select.bot.tier.2"};
    static const char *const frames[UI_SELECT_TEAMS] = UI_ART_TEAM_FRAMES;
    static const char *const badges[UI_SELECT_TEAMS] = UI_ART_TEAM_BADGES;
    static MwuiStep steps[UI_SELECT_BOTS];
    const UI_SelectBot *entry = &state->join[bot];
    const float y = (float)(JOIN_ROW_Y + JOIN_ROW_PITCH * bot);
    const int alpha = bot == state->bot ? 255 : JOIN_IDLE_ALPHA;

    const int up = bot > 0 ? UI_SELECT_ID_JOIN_ROW + bot - 1 : 0;
    steps[bot] = (MwuiStep){.up = up,
                            .down = bot + 1 < state->bots ? UI_SELECT_ID_JOIN_ROW + bot + 1 : 0};
    static char icons[UI_SELECT_BOTS][16];
    const char *portrait = nullptr;
    if (entry->cell < UI_SELECT_ROSTER) {
        portrait = k_roster[entry->cell].portrait;
    } else {
        UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + entry->cell - UI_SELECT_ROSTER, icons[bot]);
        portrait = icons[bot];
    }
    add(page, picture(portrait, (MwuiCells){113, y + 2, 27, 30}, 0));
    add(page, picture(frames[entry->team], (MwuiCells){111, y, 31, 34}, 0));
    add(page, picture(UI_ART_PLATE, (MwuiCells){144, y + 1, 111, 34}, 0));
    add(page, (MwuiNode){.kind = MWUI_LABEL, .text_key = names[bot], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                         .align = MWUI_ALIGN_LEFT, .alpha = alpha, .cells = {150, y + 6, 64, 12}});
    add(page, (MwuiNode){.kind = MWUI_LABEL, .text_key = tiers[bot], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                         .align = MWUI_ALIGN_LEFT, .alpha = alpha, .cells = {151, y + 24, 60, 10}});
    add(page, picture(badges[entry->team], (MwuiCells){216, y + 6, 20, 19}, 0));
    add(page, (MwuiNode){.kind = MWUI_CHOICE, .id = UI_SELECT_ID_JOIN_ROW + bot, .bare = 1, .step = &steps[bot],
                         .cells = {111, y, 144, 34}});
    if (bot == state->bot) {
        add(page, picture(UI_ART_ARROW_LEFT, (MwuiCells){105, y + 12, 4, 10}, 0));
        add(page, picture(UI_ART_ARROW_RIGHT, (MwuiCells){256, y + 12, 4, 10}, 0));
    }
}

/**
 * Builds the bot configuration page, which keeps the row under the cursor over a refresh.
 * @param state The select state.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, or nullptr for bots the page cannot show.
 */
static const MwuiNode *select_build_join(void *state, int *focus_id) {
    static PageNodes rows;
    static MwuiNode pages[5];
    static MwuiNode root;
    UI_SelectState *select = state;

    G_SelectSnapshot(UI_SELECT_OWNER_JOIN, select);
    if (select->bots < 1 || select->bots > UI_SELECT_BOTS || select->bot < 0 || select->bot >= select->bots) {
        (void)fprintf(stderr, "select: bot %d of %d bots\n", select->bot, select->bots);
        return nullptr;
    }
    rows.count = 0;
    for (int i = 0; i < select->bots; i++) {
        const UI_SelectBot *bot = &select->join[i];
        if (bot->cell < 0 || bot->cell >= UI_SELECT_ROSTER + select->packs || bot->team < 0 || bot->team >= UI_SELECT_TEAMS) {
            (void)fprintf(stderr, "select: bot %d has character %d and team %d\n", i, bot->cell, bot->team);
            return nullptr;
        }
        add_bot(&rows, select, i);
    }
    if (*focus_id == 0) {
        *focus_id = UI_SELECT_ID_JOIN_ROW + select->bot;
    }
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_join_glass)};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_join_left)};
    pages[2] = select->join_gauntlet
                   ? (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_join_gauntlet)}
                   : (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_join_arena)};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_join_bar)};
    pages[4] = page_of(&rows);
    /* Bot configuration belongs to the match options page, which the cartridge changes it for in place. */
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/* ---- words ------------------------------------------------------------------------------------------------------- */

typedef struct {
    const char *key;
    int rom_id;        /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text;  /* the port label, only when rom_id is 0 */
} SelectWord;

/** The words on the left and the right strap of character select: the cartridge's SKINS and the sign toward the button. */
static char s_skins[2][16];

/* The words below with rom_id 0 are port words: the cartridge's string table holds no such text for the bot page. */
static const SelectWord k_words[] = {
    {"select.back", ROM_TEXT_GO_BACK, nullptr},     {"select.confirm", 0, "CONFIRM"},
    {"select.default", ROM_TEXT_DEFAULT, nullptr},
    {"select.free", ROM_TEXT_FREE_SEAT, nullptr},
    {"select.join.move", 0, "MOVE STICK"},          {"select.join.sides", 0, "< OR >"},
    {"select.join.choose", 0, "TO CHOOSE"},         {"select.join.character", 0, "A CHARACTER"},
};

/**
 * Gives a value of the game's snapshot as words.
 * @param text A buffer of UI_SELECT_TEXT bytes.
 * @return The buffer, or nullptr for one that does not end.
 */
static const char *ended(const char *text) {
    return memchr(text, '\0', UI_SELECT_TEXT) ? text : nullptr;
}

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
        return seat >= 0 && seat < UI_SELECT_PLAYERS && key[sizeof item] == '\0' ? ended(state->loadout[seat].item) : nullptr;
    }
    if (strcmp(key, "select.skins.left") == 0) {
        return s_skins[0];
    }
    if (strcmp(key, "select.skins.right") == 0) {
        return s_skins[1];
    }
    if (strcmp(key, "select.join.strap") == 0) {
        static char strap[24];
        (void)snprintf(strap, sizeof strap, "%s =", RomText(ROM_TEXT_OPTIONS));
        return strap;
    }
    if (strcmp(key, "select.named") == 0) {
        const int place = state->named - state->page * UI_SELECT_PACK_PAGE;
        return state->named >= 0 && place >= 0 && place < UI_SELECT_PACK_PAGE ? state->pack_title[place] : nullptr;
    }
    if (strcmp(key, "select.pack.page") == 0) {
        static char readout[32];
        const int length = snprintf(readout, sizeof readout, "%d / %d", state->page + 1, UI_SelectPackPages(state->packs));
        return length > 0 && length < (int)sizeof readout ? readout : nullptr;
    }
    static const char name[] = "select.bot.name.", tier[] = "select.bot.tier.";
    const bool named = strncmp(key, name, sizeof name - 1) == 0;
    if (named || strncmp(key, tier, sizeof tier - 1) == 0) {
        const int bot = key[sizeof name - 1] - '0';
        if (bot < 0 || bot >= UI_SELECT_BOTS || bot >= state->bots || key[sizeof name] != '\0') {
            return nullptr;
        }
        return named ? ended(state->join[bot].name) : ended(state->join[bot].tier);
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
    } views[] = {{UI_SELECT_ID_CHARACTER_VIEW, k_bay}, {UI_SELECT_ID_EQUIP_VIEW, k_bay}, {UI_SELECT_ID_EQUIP_ITEM_VIEW, k_item},
                 {UI_SELECT_ID_TREE_VIEW, k_bay}};
    if (!out || !isfinite(target_w) || !isfinite(target_h) || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        if (node_id < views[i].first || node_id >= views[i].first + UI_SELECT_PLAYERS) {
            continue;
        }
        const int player = node_id - views[i].first;
        const MwuiRect target = {0.0f, 0.0f, target_w, target_h};
        const bool character = views[i].first == UI_SELECT_ID_CHARACTER_VIEW;
        const MwuiWiden widen = character ? character_widen(s_state.packs) : k_widen;
        const bool moves = character || views[i].first == UI_SELECT_ID_EQUIP_VIEW;
        const MwuiCells cells = moves ? wide_bay(player, bay_motion_width(&s_bays)) : views[i].cells[player];
        if (views[i].first == UI_SELECT_ID_TREE_VIEW)
            *out = mwui_square_box(target, &k_console_widen, cells, MWUI_HOLD_LEFT);
        else
            *out = mwui_square_box(target, &widen, cells, views[i].first == UI_SELECT_ID_EQUIP_ITEM_VIEW
                                                           ? MWUI_HOLD_CENTRE : seat_hold(player));
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera's picture is 4:3 and as tall as the page, so it is 12 cells wider than the grid of 284. */
    static const MwuiCells picture_cells = {-6, 0, MWUI_PAGE_ROWS * 4 / 3, MWUI_PAGE_ROWS};
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_widen, picture_cells, MWUI_HOLD_CENTRE);
    return MOTECH_OK;
}

/**
 * Registers one select screen and names a refusal.
 * @param owner Screen owner.
 * @param backdrop What lies behind the tree.
 * @param name Screen name.
 * @param build Tree builder.
 * @param seat_focus Finds the cursor of each player, or nullptr for a screen with one cursor.
 * @return MOTECH_OK or the registry refusal.
 */
static int select_register(int owner, int backdrop, const char *name, const MwuiNode *(*build)(void *, int *),
                           int (*seat_focus)(void *, int)) {
    const UI_ScreenDef def = {.owner = owner,
                              .backdrop = backdrop,
                              .layer = UI_LAYER_MENU,
                              .name = name,
                              .build = build,
                              .text = select_text,
                              .state = &s_state,
                              .seat_focus = seat_focus,
                              .type = &UI_SCREEN_CONSOLE};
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
    (void)snprintf(s_skins[0], sizeof s_skins[0], "%s =", RomText(ROM_TEXT_SKINS));
    (void)snprintf(s_skins[1], sizeof s_skins[1], "= %s", RomText(ROM_TEXT_SKINS));
    (void)select_register(UI_SELECT_OWNER_CHARACTER, UI_BACKDROP_BLACK, "Character select", select_build_character,
                          character_focus);
    (void)select_register(UI_SELECT_OWNER_EQUIPMENT, UI_BACKDROP_BLACK, "Equipment and weapon select",
                          select_build_equipment, equipment_focus);
    (void)select_register(UI_SELECT_OWNER_JOIN, UI_BACKDROP_BLACK, "Bot configuration", select_build_join, nullptr);
}
