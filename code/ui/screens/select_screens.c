/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Character select (7), equipment select (8) and the items of a Trials run (20049) as UI_Scene trees.
 *
 * Character and equipment select are cartridge pages: two steel consoles, the glass between them and a bay and a rack for
 * each of four seats. Character select seats eight fighters, two to a corner (select_corners.h). Every box is in cells of the menu grid, read from pages 7 and 8 of the menu resource archive. The game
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
 * with it, and a pin at its edge stands for each seat past it. The bay of a seated player always names the character of the seat.
 *
 * The bays of the fighters have a width of their own on every menu. They stand twice as wide on
 * character select and cover the rack beside them. The change from one menu to the next is a motion of bay_motion.h, and the
 * steel, the rack, the badge of the player and the 3D box all follow the one width it holds. On character select the bay of a bot
 * stays empty until its turn. The skins of a person and the level of a bot are chosen alike, on a steel selector over the foot of the
 * portrait (steel_tile.h), and a bay shows the fighter of the match in the skin that is chosen.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"
#include "ui/bay_motion.h"
#include "ui/mwui_menu.h"
#include "ui/portrait_key.h"
#include "ui/prompt_line.h"
#include "ui/ui_scene.h"
#include "ui/screens/badge_grid.h"
#include "ui/screens/console_frame.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/screens/seat_colours.h"
#include "ui/screens/select_state.h"
#include "ui/screens/steel_tile.h"

static UI_SelectState s_state = {.named = -1};
/** The bays of the menu that shows them now. */
static BayMotion s_bays;
/** The columns beside each side of the grid the character page was last built for. */
static int s_sides;
/** The cells between the steel and the first whole portrait it was built for. */
static float s_tab_room;
/** Where the pack characters of the page that is built stand. */
static SelectSlots s_slots;
static_assert(PACK_CHARACTER_LAST - PACK_CHARACTER_FIRST < SELECT_SLOTS_CAST, "every pack character has a place");

/** The bays of each menu: their width and how they get there. */
static const struct {
    int owner, width;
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
        const int width = k_menu_bays[i].width;
        /* a menu as wide as the one before keeps its pillars still and only the picture changes */
        const bool still = k_menu_bays[i].how == BAY_DOOR_SLIDE && width == bay_motion_width(&s_bays);
        bay_motion_aim(&s_bays, owner, width, still ? BAY_CROSSFADE : k_menu_bays[i].how);
        return;
    }
}

/** The slots of a rack, and the most nodes one page of a select tree builds: the ring of a 32:9 window full of pack characters. */
enum { RACK_SLOTS = 6, PAGE_NODES_MAX = 512 };
/** The steps of a button the pointer alone presses. */
static const MwuiStep k_no_step = {0};
/** The alpha of a badge out of the cursor, of one under it and of the name of an item. */
enum { BADGE_ALPHA_IDLE = 35, BADGE_ALPHA_CHOSEN = 255, ITEM_NAME_ALPHA = 150 };
/** Seats 1 and 3 have the right console, and so do the seats that share their corners. */
static bool seat_is_right(int seat) {
    return seat % 2 != 0;
}

/** Finds the corner of a seat, which a seat of character select shares with another one. */
static int seat_corner(int seat) {
    return seat % SELECT_CORNERS;
}

/** Seats 2 and 3 have the lower bays, and so do the seats that share their corners. */
static bool seat_is_lower(int seat) {
    return seat_corner(seat) >= 2;
}

/** A page a build fills, its nodes kept as long as its scene. */
typedef struct PageNodes {
    MwuiNode node[PAGE_NODES_MAX];
    int count;
    float gives; /* the share of the cells of bay_extra.h its bays take, 0 for a page whose bays are as wide in every window */
} PageNodes;

/**
 * Finds what the bay of a seat does with the extra cells: it widens inward from its edge of the page.
 * @param seat The seat.
 * @param gives The share it takes.
 * @return The move and the growth.
 */
static MwuiGrow bay_grow(int seat, float gives) {
    return (MwuiGrow){.x = seat_is_right(seat) ? -gives : 0.0f, .w = gives};
}

/**
 * Finds what the parts at the inner edge of a bay do with the extra cells: they move inward with that edge.
 * @param seat The seat.
 * @param gives The share the bay takes.
 * @return The move.
 */
static MwuiGrow inner_grow(int seat, float gives) {
    return (MwuiGrow){.x = seat_is_right(seat) ? -gives : gives};
}

/** The bay of each seat. */
static const MwuiCells k_bay[SELECT_CORNERS] = {CONSOLE_BAY_FIGHTER, {232, 15, 35, 79}, CONSOLE_BAY_SECOND, {232, 128, 35, 79}};
/** The words of a free seat, in the bay of the cartridge. */
static const MwuiCells k_free[SELECT_CORNERS] = {{26, 47, 21, 12}, {241, 47, 21, 12}, {26, 160, 21, 12}, {242, 160, 21, 12}};
/** The room the item of each seat turns in, above its name. */
static const MwuiCells k_item[SELECT_CORNERS] = {{103, 8, 79, 45}, {103, 51, 79, 45}, {103, 92, 79, 45}, {103, 132, 79, 45}};
/** The most columns of empty squares on each side of the portrait grid, and the side of a square of it. */
enum { RINGS_MAX = 20, GRID_CELL = 34 };
/** The page with three columns of squares between the consoles, wider by one column on each side at a time. */
enum { PAGE_THREE_COLUMNS = 306, PAGE_STEP = 2 * GRID_CELL };
/** The cells the glass of both pages starts and ends at, a little behind the steel of each console. */
enum { GLASS_LEFT = 90, GLASS_RIGHT = 195 };
/** The squares beside the grid are cut where the glass ends: past it a bay stands open on what is behind the menu. */
static const MwuiWiden k_widen = {.most = PAGE_THREE_COLUMNS + PAGE_STEP * RINGS_MAX,
                                  .left = GLASS_LEFT, .right = MWUI_PAGE_COLUMNS - GLASS_RIGHT,
                                  .consoles = 2, .extra = BAY_EXTRA_MOST};
static const float k_item_name_y[SELECT_CORNERS] = {53, 96, 137, 177};
static const float k_dot_y[SELECT_CORNERS] = {46, 88, 130, 170};

/** The cell rows the pane of both pages starts and ends at. */
enum { GLASS_TOP = 8, GLASS_END = 212 };

/** Some rows of a glow of that pane. */
#define SELECT_GLOW(key, side, bx, by, row, rows) PAGE_WIDE_GLOW(key, side, bx, by, row, rows, GLASS_TOP, GLASS_END)

/** The glass both pages share, as tall as the portrait grid. The bands of the glows run on into the rows above and under. */
static const MwuiNode k_glass[] = {
    PAGE_WIDE_GLASS(GLASS_LEFT, GLASS_TOP, GLASS_RIGHT - GLASS_LEFT, GLASS_END - GLASS_TOP),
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
    if (page->count >= 0 && page->count < PAGE_NODES_MAX) {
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
 * Adds a node that stays with the inner edge of the bay of a seat.
 * @param page The page.
 * @param seat The seat.
 * @param node The node.
 */
static void add_inner(PageNodes *page, int seat, MwuiNode node) {
    node.grow = inner_grow(seat, page->gives);
    add_seat(page, seat, node);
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
    static const char *const plates[SELECT_CORNERS][RACK_SLOTS] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_RIGHT_UPPER,
                                                                      UI_ART_PLATES_LEFT_LOWER, UI_ART_PLATES_RIGHT_LOWER};
    add_inner(page, seat, picture(plates[seat][slot], slot_cells(seat, slot), 0));
}

/**
 * Finds the bay of a seat on character select. A wider one grows over the rack beside it and stays at its edge of the page.
 * @param seat The seat.
 * @param percent The width in percent of the cartridge's.
 * @return The box.
 */
static MwuiCells wide_bay(int seat, int percent) {
    MwuiCells bay = k_bay[seat_corner(seat)];
    const float width = percent > 100 ? floorf(bay.w * (float)percent / 100.0f + 0.5f) : bay.w;
    if (seat_is_right(seat)) {
        bay.x -= width - bay.w;
    }
    bay.w = width;
    return bay;
}

/** The badge of a player: its side, and how far it stands in from the top and the inner edge of the bay. */
enum { PLAYER_BADGE = 10, PLAYER_BADGE_IN = 4 };
/** The widths of the rim of a badge and of its bar, in cells. */
static const float k_badge_rim = 0.5f, k_badge_bar = 1.5f;

/** The colours of the plate of a badge and of its rim, as 0xRRGGBB. */
static const struct {
    uint32_t plate;
    uint32_t rim;
} k_badge = {.plate = 0x23272E, .rim = 0x8A919C};

/** Finds the colours of the player of a seat. */
static SeatColours seat_colours(int seat) {
    return Seat_Colours((uint32_t)seat_corner(seat));
}

/**
 * Gives the number of a fighter as a literal text key.
 * @param fighter The number, from 1.
 * @return The key.
 */
static const char *number_words(int fighter) {
    static const char *const words[COM_SEAT_MAX] = {"=1", "=2",  "=3",  "=4",  "=5",  "=6",  "=7",  "=8",
                                                    "=9", "=10", "=11", "=12", "=13", "=14", "=15", "=16"};
    return fighter >= 1 && fighter <= COM_SEAT_MAX ? words[fighter - 1] : "=";
}

/** The size of the number of a fighter. The bold font is 24 texels high, so the number is about seven cells high. */
static constexpr float NUMBER_LETTERS = 0.26f;

/**
 * Makes the number of a fighter. It is in the bold font: the thin one is seven texels high, and its 8 closes up to a crossed 0.
 * @param fighter The number, from 1.
 * @param cells The box it stands in the middle of.
 * @return The label.
 */
static MwuiNode number_label(int fighter, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = number_words(fighter), .bare = 1, .bold = 1, .letters = NUMBER_LETTERS,
                      .align = MWUI_ALIGN_CENTRE, .cells = cells};
}

/**
 * Finds the box of the badge of a player, in the corner of the bay at its top and on the side of the grid.
 * @param seat The seat.
 * @param bay The bay.
 * @return The box.
 */
static MwuiCells player_badge_cells(int seat, MwuiCells bay) {
    const float x = seat_is_right(seat) ? bay.x + (float)PLAYER_BADGE_IN : bay.x + bay.w - (float)(PLAYER_BADGE_IN + PLAYER_BADGE);
    return (MwuiCells){x, bay.y + (float)PLAYER_BADGE_IN, PLAYER_BADGE, PLAYER_BADGE};
}

/**
 * Adds a solid box of one colour at the inner edge of the bay of a seat.
 * @param page The page.
 * @param seat The seat.
 * @param cells The box.
 * @param rgb The colour.
 * @param alpha The draw alpha.
 */
static void add_colour(PageNodes *page, int seat, MwuiCells cells, uint32_t rgb, int alpha) {
    add_inner(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = alpha, .cells = cells});
}

/**
 * Adds the badge of a player to its bay: a dark metal plate in a rim, a thin bar in the colour of the player along the edge
 * of the bay it is docked to and the number of the player beside the bar. The numbers of the archive's badges count costumes
 * and end at 3, so the number comes from the font.
 * @param page The page.
 * @param seat The seat.
 * @param bay The bay.
 * @param fighter The number of the player in the match, from 1.
 */
static void add_player_badge(PageNodes *page, int seat, MwuiCells bay, int fighter) {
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
    add_colour(page, seat, bar, seat_colours(seat).light, BADGE_ALPHA_CHOSEN);
    add_inner(page, seat, number_label(fighter, number));
}

/** The nameplate of a bay: its lines and their rows, the most letters of a line and the longest name that is not split. */
enum { NAME_LINES = 2, NAME_ROWS = 9, NAME_LETTERS = 12, NAME_WHOLE = 8 };
/** The colour and the alpha of the plate behind the name. */
enum { NAME_PLATE = 0x0B0D11, NAME_PLATE_ALPHA = 215 };

/** The words of the lines of one nameplate, each a literal text key. */
typedef struct NameLines {
    int count;
    char line[NAME_LINES][NAME_LETTERS + 2];
} NameLines;

/**
 * Writes one line of a nameplate in capitals, cut to the letters a line holds.
 * @param lines Receives it.
 * @param from The first letter.
 * @param length The letters.
 */
static void name_line(NameLines *lines, const char *from, size_t length) {
    char *line = lines->line[lines->count++];
    const size_t kept = length < NAME_LETTERS ? length : NAME_LETTERS;
    line[0] = MWUI_LITERAL_PREFIX;
    for (size_t i = 0; i < kept; i++) {
        line[i + 1] = (char)toupper((unsigned char)from[i]);
    }
    line[kept + 1] = '\0';
}

/**
 * Parts a name into the lines of a nameplate. A long name of several words breaks at the space that leaves its longer line
 * the shortest, so its letters stay large on a narrow bay.
 * @param lines Receives them, none for an empty name.
 * @param name The name.
 */
static void name_lines(NameLines *lines, const char *name) {
    const size_t length = strlen(name);
    size_t cut = 0, longest = length;
    for (size_t i = 1; length > NAME_WHOLE && i + 1 < length; i++) {
        const size_t left = i, right = length - i - 1;
        const size_t longer = left > right ? left : right;
        if (name[i] == ' ' && longer < longest) {
            cut = i;
            longest = longer;
        }
    }
    lines->count = 0;
    if (length > 0) {
        name_line(lines, name, cut > 0 ? cut : length);
    }
    if (cut > 0) {
        name_line(lines, name + cut + 1, length - cut - 1);
    }
}

/** The part of a bay a fighter stands in, and what that part does with the cells the bay gains. */
typedef struct SeatPart {
    MwuiCells cells;
    MwuiGrow grow;
} SeatPart;

/**
 * Finds the part of a bay a place takes.
 * @param seat The seat.
 * @param bay The whole bay.
 * @param gives The share of the extra cells the bay takes.
 * @param place The place.
 * @return The part.
 */
static SeatPart seat_part(int seat, MwuiCells bay, float gives, SelectPlace place) {
    const MwuiGrow grow = bay_grow(seat, gives);
    if (place == SELECT_PLACE_NONE || place == SELECT_PLACE_WHOLE) {
        return (SeatPart){bay, grow};
    }
    const bool right = place == SELECT_PLACE_RIGHT;
    return (SeatPart){SelectHalf_Cells(bay, right), SelectHalf_Grow(grow, right)};
}

/**
 * Adds a box of one colour to a part of a bay.
 * @param page The page.
 * @param seat The seat.
 * @param part The part, whose growth the box takes.
 * @param cells The box.
 * @param rgb The colour, 0 for black.
 */
static void add_part_fill(PageNodes *page, int seat, const SeatPart *part, MwuiCells cells, uint32_t rgb) {
    add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = BADGE_ALPHA_CHOSEN, .grow = part->grow, .cells = cells});
}

/** The READY badge along the foot of a portrait: its height, the field of the number on its left and the height of its light. */
enum { READY_HIGH = 12, READY_NUMBER = 10 };
/** The rim of the READY badge, in cells. */
static constexpr float PLATE_RIM = 0.5f;
/** How much larger than the words of a page the words of a badge are, across a whole bay and across half of one. */
static constexpr float READY_LETTERS = 1.5f, READY_LETTERS_HALF = 0.85f;
/** How far the words of a plate stand in from its left edge, in cells. The letters of the archive end short of their measure on the
 * right alone, so a word as wide as its plate would touch the left edge. */
static constexpr float PLATE_WORDS_IN = 2.0f;

/** Adds nodes that stand in a part of a bay and move with it. */
static void add_part_nodes(PageNodes *page, int seat, const SeatPart *part, const MwuiNode *nodes, int count) {
    for (int i = 0; i < count; i++) {
        MwuiNode node = nodes[i];
        node.grow = part->grow;
        add_seat(page, seat, node);
    }
}

/**
 * Adds the READY badge of a fighter along the foot of its own portrait: a plate in the colour of the player, and on its left the
 * number of the fighter on dark metal.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay its portrait stands in.
 * @param half Whether that is half of the bay.
 * @param fighter The number of the fighter in the match, from 1.
 */
static void add_ready_badge(PageNodes *page, int seat, const SeatPart *part, bool half, int fighter) {
    const MwuiCells bay = part->cells;
    const MwuiCells plate = {bay.x, bay.y + bay.h - (float)READY_HIGH, bay.w, READY_HIGH};
    const MwuiCells field = {plate.x + PLATE_RIM, plate.y + PLATE_RIM, READY_NUMBER, (float)READY_HIGH - 2.0f * PLATE_RIM};
    const float words = field.x + field.w + PLATE_WORDS_IN;
    const float letters = half ? READY_LETTERS_HALF : READY_LETTERS;
    const SeatColours colours = seat_colours(seat);
    MwuiNode metal[STEEL_PLATE_NODES];
    add_part_nodes(page, seat, part, metal, SteelTile_BuildPlate(plate, (SteelPaint){colours.plate, colours.light}, metal));
    add_part_fill(page, seat, part, field, k_badge.plate);
    MwuiNode number = number_label(fighter, field);
    number.grow = part->grow;
    add_seat(page, seat, number);
    add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = "=READY", .bare = 1, .thin = 1, .letters = letters,
                                    .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_CENTRE, .grow = part->grow,
                                    .cells = {words, plate.y, plate.x + plate.w - words, plate.h}});
}

/** Finds the id of the emblem of a team. One fighter at a time chooses in a corner, so the corner names it. */
static int team_id(int seat, int team) {
    return UI_SELECT_ID_CHARACTER_TEAM + UI_SELECT_TEAMS * seat_corner(seat) + team;
}

/** The emblems of the team step: how many show at once, their side and the way to the next one, in cells. */
enum { TEAMS_SHOWN = 4 };
static constexpr float TEAM_SIDE = 13.0f, TEAM_PITCH = 16.0f;
/** The panel of the team step of a person along the foot of the portrait: its height, and the rows of its word and its emblems. */
static constexpr float TEAM_PANEL = 28.0f, TEAM_WORD = 9.0f, TEAM_ROW = 11.5f;
/** The emblem of a fighter who is ready, across a whole bay and across half of one, and the stripe over the READY badge. */
static constexpr float TEAM_MARK = 16.0f, TEAM_MARK_HALF = 13.0f, TEAM_STRIPE = 2.0f;
/** The strokes of the corners around the emblem under the cursor. */
static constexpr float TEAM_CORNER = 3.5f, TEAM_CORNER_WIDE = 0.8f;
/** The alpha of an emblem out of the cursor. */
enum { TEAM_ALPHA_IDLE = 115 };
/** The gold of the cursor corners and of the line over the panel, and the panel behind the emblems, as 0xRRGGBB. */
enum { TEAM_GOLD = 0xF2A01E, TEAM_LINE = 0x8A6A28, TEAM_BACK = 0x0B0D11 };

/**
 * Adds the emblem of a team, or its square for a team that has none.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay it stands in, whose growth it takes.
 * @param cells Its box.
 * @param team The team.
 * @param alpha The draw alpha.
 */
static void add_emblem(PageNodes *page, int seat, const SeatPart *part, MwuiCells cells, int team, int alpha) {
    const TeamLook look = Team_Look((uint32_t)team);
    if (look.emblem != nullptr) {
        MwuiNode emblem = picture(look.emblem, cells, alpha);
        emblem.grow = part->grow;
        add_seat(page, seat, emblem);
        return;
    }
    const MwuiCells inner = {cells.x + 0.7f, cells.y + 0.7f, cells.w - 1.4f, cells.h - 1.4f};
    add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = 0xF4F4F4, .alpha = alpha, .grow = part->grow, .cells = cells});
    add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = look.rgb, .alpha = alpha, .grow = part->grow, .cells = inner});
}

/** Adds gold corners around a box. */
static void add_gold_corners(PageNodes *page, int seat, const SeatPart *part, MwuiCells box) {
    for (int i = 0; i < 4; i++) {
        /* the two strokes of a corner, each from the edge of the box inward */
        const float right = (float)(i % 2), low = (float)(i / 2);
        const float x = box.x + right * box.w, y = box.y + low * box.h;
        add_part_fill(page, seat, part, (MwuiCells){x - right * TEAM_CORNER, y - low * TEAM_CORNER_WIDE, TEAM_CORNER, TEAM_CORNER_WIDE}, TEAM_GOLD);
        add_part_fill(page, seat, part, (MwuiCells){x - right * TEAM_CORNER_WIDE, y - low * TEAM_CORNER, TEAM_CORNER_WIDE, TEAM_CORNER}, TEAM_GOLD);
    }
}

/**
 * Adds the emblems a seat chooses its team from, four at a time around the one under the cursor. Left and right walk through every
 * team. A button with no area stands for the team before the first one on show and for the one after the last.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay they stand in.
 * @param teams How many teams there are.
 * @param chosen The team under the cursor.
 * @param at The corner of the first emblem.
 * @param columns How many stand in a row.
 */
static void add_team_choice(PageNodes *page, int seat, const SeatPart *part, int teams, int chosen, MwuiCells at, int columns) {
    static MwuiStep steps[SELECT_CORNERS][TEAMS_SHOWN];
    const int first = chosen / TEAMS_SHOWN * TEAMS_SHOWN;
    const int end = first + TEAMS_SHOWN < teams ? first + TEAMS_SHOWN : teams;
    for (int team = first; team < end; team++) {
        const int place = team - first;
        const MwuiCells box = {at.x + TEAM_PITCH * (float)(place % columns), at.y + TEAM_PITCH * (float)(place / columns), TEAM_SIDE,
                               TEAM_SIDE};
        MwuiStep *step = &steps[seat_corner(seat)][place];
        *step = (MwuiStep){.left = team_id(seat, (team + teams - 1) % teams), .right = team_id(seat, (team + 1) % teams)};
        step->up = place >= columns ? team_id(seat, team - columns) : 0;
        step->down = team + columns < end ? team_id(seat, team + columns) : 0;
        add_emblem(page, seat, part, box, team, team == chosen ? 0 : TEAM_ALPHA_IDLE);
        if (team == chosen) {
            add_gold_corners(page, seat, part, (MwuiCells){box.x - 1.2f, box.y - 1.2f, box.w + 2.4f, box.h + 2.4f});
        }
        add_seat(page, seat, (MwuiNode){.kind = MWUI_BUTTON, .id = team_id(seat, team), .bare = 1, .step = step, .grow = part->grow,
                                        .cells = box});
    }
    const int past[2] = {(first + teams - 1) % teams, end % teams};
    for (int i = 0; teams > TEAMS_SHOWN && i < 2; i++) {
        if (i == 0 || past[1] != past[0]) {
            add_seat(page, seat, (MwuiNode){.kind = MWUI_BUTTON, .id = team_id(seat, past[i]), .bare = 1, .step = &k_no_step,
                                            .cells = {at.x, at.y, 0, 0}});
        }
    }
}

/** Adds the word over the emblems. */
static void add_team_word(PageNodes *page, int seat, const SeatPart *part, float y) {
    add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.team", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                                    .align = MWUI_ALIGN_CENTRE, .grow = part->grow, .cells = {part->cells.x, y, part->cells.w, TEAM_WORD}});
}

/** Adds the team step of a person: a panel along the foot of the portrait with the emblems in a row. */
static void add_team_panel(PageNodes *page, int seat, const SeatPart *part, const UI_SelectSeat *entry, int teams) {
    const MwuiCells bay = part->cells;
    const float y = bay.y + bay.h - TEAM_PANEL;
    const float across = TEAM_PITCH * (float)(TEAMS_SHOWN - 1) + TEAM_SIDE;
    add_part_fill(page, seat, part, (MwuiCells){bay.x, y, bay.w, TEAM_PANEL}, TEAM_BACK);
    add_part_fill(page, seat, part, (MwuiCells){bay.x, y, bay.w, 0.5f}, TEAM_LINE);
    add_team_word(page, seat, part, y + 1.0f);
    add_team_choice(page, seat, part, teams, entry->team, (MwuiCells){bay.x + 0.5f * (bay.w - across), y + TEAM_ROW, 0, 0}, TEAMS_SHOWN);
}

/** Adds the emblem of a fighter who is ready over the foot of its portrait, and the stripe of its team along the READY badge. */
static void add_team_mark(PageNodes *page, int seat, const SeatPart *part, bool half, float foot, int team) {
    const MwuiCells bay = part->cells;
    const float side = half ? TEAM_MARK_HALF : TEAM_MARK, badge = bay.y + bay.h - (float)READY_HIGH;
    add_part_fill(page, seat, part, (MwuiCells){bay.x, badge - TEAM_STRIPE, bay.w, TEAM_STRIPE}, Team_Look((uint32_t)team).rgb);
    add_emblem(page, seat, part, (MwuiCells){bay.x + bay.w - side - 1.0f, bay.y + bay.h - foot - side - 1.0f, side, side}, team, 0);
}

/** The height of a selector over the foot of a portrait, in cells. */
static constexpr float SELECTOR_HIGH = 10.0f;

/**
 * Adds a selector over what stands along the foot of a portrait. While it turns, the pointer takes the two sides of it, which move no
 * cursor.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay the portrait stands in.
 * @param foot The height of what stands along the foot.
 * @param selector What it shows, whose box is set here.
 * @param turn_id The id of the side that turns it back. The other side has the one after.
 * @return The box.
 */
static MwuiCells add_selector(PageNodes *page, int seat, const SeatPart *part, float foot, SteelSelector *selector, int turn_id) {
    const MwuiCells bay = part->cells;
    MwuiNode nodes[STEEL_SELECTOR_NODES];
    selector->cells = (MwuiCells){bay.x, bay.y + bay.h - foot - SELECTOR_HIGH, bay.w, SELECTOR_HIGH};
    add_part_nodes(page, seat, part, nodes, SteelTile_BuildSelector(selector, nodes));
    for (int side = 0; selector->turns && side < 2; side++) {
        const MwuiNode press = {.kind = MWUI_BUTTON, .id = turn_id + side, .bare = 1, .press = MWUI_PRESS_KEEPS, .step = &k_no_step,
                                .say = MWUI_SAY_TURN, .cells = SteelTile_ArrowZone(selector->cells, side == 1)};
        add_part_nodes(page, seat, part, &press, 1);
    }
    return selector->cells;
}

/** Adds the skins of a person: how many there are and the one the fighter wears. A fighter with one skin has no selector. */
static void add_skins(PageNodes *page, int seat, const SeatPart *part, float foot, const UI_SelectSeat *entry) {
    static char words[UI_SELECT_SEATS][UI_SELECT_TEXT];
    const int count = entry->costumes < UI_SELECT_COSTUMES ? entry->costumes : UI_SELECT_COSTUMES;
    if (count < 2) {
        return;
    }
    Com_Text(words[seat], sizeof words[seat], "%cSKIN %d OF %d", MWUI_LITERAL_PREFIX, entry->costume + 1, count);
    SteelSelector skins = {.word = words[seat], .rgb = seat_colours(seat).light, .count = count, .chosen = entry->costume,
                           .turns = true, .before = true, .after = true};
    (void)add_selector(page, seat, part, foot, &skins, UI_SELECT_ID_CHARACTER_SKIN_TURN + 2 * seat);
}

/** Finds the next level a bot plays on from one, up or down, or 0 for none. */
static int level_beside(const UI_SelectSeat *entry, int seat, int level, int way) {
    const int next = UI_SelectLevelBeside(entry->levels, level, way);
    return next == level ? 0 : UI_SELECT_ID_CHARACTER_LEVEL + UI_SELECT_LEVELS * seat + next;
}

/**
 * Adds the level of a bot: its name between two arrows, over one light for EASY and two more as it goes up. Left and right turn it. A
 * level its fighter does not play on is passed over. The level in force takes the press in the middle, and each of the others has a
 * button with no area for the cursor to step to. A bot who is ready, or whose team is chosen, keeps the level on show with no arrows.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay the portrait stands in.
 * @param foot The height of what stands along the foot.
 * @param entry The bot.
 */
static void add_level(PageNodes *page, int seat, const SeatPart *part, float foot, const UI_SelectSeat *entry) {
    static MwuiStep steps[UI_SELECT_SEATS][UI_SELECT_LEVELS];
    static const char *const words[UI_SELECT_LEVELS] = {"select.level.0", "select.level.1", "select.level.2"};
    const bool turns = entry->choosing && entry->step == SELECT_STEP_LEVEL;
    SteelSelector level = {.word = words[entry->level], .rgb = seat_colours(seat).light, .count = UI_SELECT_LEVELS,
                           .chosen = entry->level, .fills = true, .turns = turns,
                           .before = level_beside(entry, seat, entry->level, -1) != 0,
                           .after = level_beside(entry, seat, entry->level, 1) != 0};
    const MwuiCells at = add_selector(page, seat, part, foot, &level, UI_SELECT_ID_CHARACTER_LEVEL_TURN + 2 * seat);
    const MwuiCells side = SteelTile_ArrowZone(at, false);
    for (int i = 0; turns && i < UI_SELECT_LEVELS; i++) {
        if (!entry->levels[i]) {
            continue;
        }
        const MwuiCells middle = {at.x + side.w, at.y, at.w - 2.0f * side.w, at.h}, none = {at.x, at.y, 0, 0};
        steps[seat][i] = (MwuiStep){.left = level_beside(entry, seat, i, -1), .right = level_beside(entry, seat, i, 1)};
        const MwuiNode press = {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_LEVEL + UI_SELECT_LEVELS * seat + i, .bare = 1,
                                .step = &steps[seat][i], .cells = i == entry->level ? middle : none};
        add_part_nodes(page, seat, part, &press, 1);
    }
}

/**
 * Adds the nameplate of a fighter who is chosen now along the foot of its portrait.
 * @param page The page.
 * @param seat The seat.
 * @param part The part of the bay the portrait stands in.
 * @param lines The words.
 * @return Its height, 0 for a fighter with no name.
 */
static float add_nameplate(PageNodes *page, int seat, const SeatPart *part, const NameLines *lines) {
    if (lines->count == 0) {
        return 0.0f;
    }
    const float high = (float)(NAME_ROWS * lines->count + 2);
    const MwuiCells bay = part->cells;
    const MwuiCells plate = {bay.x, bay.y + bay.h - high, bay.w, high};
    const MwuiGrow grow = part->grow;
    add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .rgb = NAME_PLATE, .alpha = NAME_PLATE_ALPHA, .grow = grow, .cells = plate});
    for (int i = 0; i < lines->count; i++) {
        add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = lines->line[i], .bare = 1, .thin = 1,
                                        .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_CENTRE, .grow = grow,
                                        .cells = {plate.x + 1, plate.y + 1 + (float)(NAME_ROWS * i), plate.w - 2, NAME_ROWS}});
    }
    return high;
}

/**
 * Adds the part of the racks of a side that the bays beside them leave free: the whole racks beside bays as wide as the
 * cartridge's, and less of them while the bays slide over them.
 * @param page The page.
 * @param side The seat of the upper bay of the side.
 * @param percent The width of the bays.
 */
static void add_cut_racks(PageNodes *page, int side, int percent) {
    static const char *const art[SELECT_CORNERS] = {UI_ART_RACK_LEFT_UPPER, UI_ART_RACK_RIGHT_UPPER, UI_ART_RACK_LEFT_LOWER,
                                                       UI_ART_RACK_RIGHT_LOWER};
    for (int seat = side; seat < SELECT_CORNERS; seat += 2) {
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
        add_inner(page, side, piece);
    }
}

/** The boxes of the steel of the left and of the right side. */
static const MwuiCells k_steel[2] = {{2, 2, 100, 217}, {182, 2, 100, 217}};

/**
 * Cuts a piece out of the steel of a side.
 * @param side The seat of the upper bay of the side.
 * @param cells The box of the piece.
 * @return The node, which stays where it is in every window.
 */
static MwuiNode steel(int side, MwuiCells cells) {
    const MwuiCells whole = k_steel[seat_is_right(side)];
    MwuiNode piece = picture(seat_is_right(side) ? UI_ART_CONSOLE_RIGHT : UI_ART_CONSOLE_LEFT, cells, 0);
    piece.part = (MwuiCells){cells.x - whole.x, cells.y - whole.y, cells.w, cells.h};
    return piece;
}

/**
 * Adds a piece of the steel of a side that runs past both edges of a bay. Beside a bay that takes extra cells the seam of the
 * picture is drawn wider by as many, and what lies on the inner side of it moves inward.
 * @param page The page.
 * @param side The seat of the upper bay of the side.
 * @param cells The box of the piece, which holds the seam.
 */
static void add_seamed(PageNodes *page, int side, MwuiCells cells) {
    if (!(page->gives > 0.0f)) {
        add_seat(page, side, steel(side, cells));
        return;
    }
    const float seam = seat_is_right(side) ? (float)PAGE_SEAM_RIGHT : (float)PAGE_SEAM_LEFT;
    const float seam_end = seam + (float)PAGE_SEAM_COLUMNS, end = cells.x + cells.w;
    const MwuiNode before = steel(side, (MwuiCells){cells.x, cells.y, seam - cells.x, cells.h});
    const MwuiNode after = steel(side, (MwuiCells){seam_end, cells.y, end - seam_end, cells.h});
    MwuiNode middle = steel(side, (MwuiCells){seam, cells.y, seam_end - seam, cells.h});
    middle.grow = bay_grow(side, page->gives);
    add_seat(page, side, middle);
    if (seat_is_right(side)) {
        add_inner(page, side, before);
        add_seat(page, side, after);
    } else {
        add_seat(page, side, before);
        add_inner(page, side, after);
    }
}

/**
 * Adds the steel of a side with its two bays cut out, for bays wider than the ones its picture leaves open.
 * @param page The page.
 * @param side The seat of the upper bay of the side.
 * @param percent The width of the bays.
 */
static void add_cut_console(PageNodes *page, int side, int percent) {
    const bool right = seat_is_right(side);
    const MwuiCells whole = k_steel[right], upper = wide_bay(side, percent), lower = wide_bay(side + 2, percent);
    const float left = whole.x, top = whole.y, end = whole.x + whole.w, foot = whole.y + whole.h;
    const float bay_end = upper.x + upper.w, over = upper.y + upper.h, under = lower.y + lower.h;
    /* the steel on the outer side of the bays, what lies on their inner side and what runs over, between and under them */
    const float outer = right ? bay_end : left;
    const float outer_end = right ? end : upper.x;
    const float inner = right ? left : bay_end;
    const float inner_end = right ? upper.x : end;
    const float across = right ? left : upper.x;
    const float across_end = right ? bay_end : end;

    add_seat(page, side, steel(side, (MwuiCells){outer, top, outer_end - outer, whole.h}));
    add_inner(page, side, steel(side, (MwuiCells){inner, upper.y, inner_end - inner, upper.h}));
    add_inner(page, side, steel(side, (MwuiCells){inner, lower.y, inner_end - inner, lower.h}));
    add_seamed(page, side, (MwuiCells){across, top, across_end - across, upper.y - top});
    add_seamed(page, side, (MwuiCells){across, over, across_end - across, lower.y - over});
    add_seamed(page, side, (MwuiCells){across, under, across_end - across, foot - under});
}

/**
 * Adds the glass of a bay that shows nobody.
 * @param page The page.
 * @param seat The seat.
 * @param part The box of the bay, or the part of it the seat takes.
 */
static void add_glass(PageNodes *page, int seat, SeatPart part) {
    const MwuiCells bay = part.cells;
    MwuiNode glass[] = {PAGE_BAY_GLASS(bay.x, bay.y, bay.w, bay.h)};
    for (size_t i = 0; i < sizeof glass / sizeof glass[0]; i++) {
        glass[i].grow = part.grow;
        add_seat(page, seat, glass[i]);
    }
}

/**
 * Adds the bay of a seat: the box the game draws the character into, or the glass and the dots of a free seat, which a seat
 * shows too while its character is not there yet.
 * @param page The page.
 * @param seat The seat.
 * @param drawn Whether the game draws a character into the bay.
 * @param view The id of the 3D box of seat 0.
 * @param part The box of the bay, or the part of it the seat takes.
 */
static void add_bay(PageNodes *page, int seat, bool drawn, int view, SeatPart part) {
    const MwuiGrow grow = part.grow;
    const MwuiCells bay = part.cells, *whole = &k_bay[seat_corner(seat)], *free = &k_free[seat_corner(seat)];
    if (drawn) {
        const int black = bay_motion_black(&s_bays);
        add_seat(page, seat, (MwuiNode){.kind = MWUI_VIEWPORT, .id = view + seat, .window = 1, .grow = grow, .cells = bay});
        if (black > 0) {
            add_seat(page, seat, (MwuiNode){.kind = MWUI_FILL, .alpha = black, .grow = grow, .cells = bay});
        }
        return;
    }
    add_glass(page, seat, part);
    add_seat(page, seat, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.free", .bare = 1, .thin = 1,
                                    .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT,
                                    .grow = {.x = grow.x + 0.5f * grow.w}, /* with the middle of the bay */
                                    .cells = {free->x + bay.x - whole->x + floorf(0.5f * (bay.w - whole->w)), free->y, free->w,
                                              free->h}});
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
    for (int side = 0; side < 2; side++) {
        sides[side].count = 0;
        sides[side].gives = bay_motion_gives(percent);
        if (percent > BAY_WIDTH_CLASSIC) {
            add_cut_console(&sides[side], side, percent);
        } else {
            add_seamed(&sides[side], side, k_steel[side]);
        }
        add_cut_racks(&sides[side], side, percent);
        pages[side] = page_of(&sides[side]);
    }
}

/**
 * Builds the glass between bays of a width, whose two edges give way to them.
 * @param percent The width.
 * @return The page.
 */
static MwuiNode build_glass(int percent) {
    enum { LAYERS = sizeof k_glass / sizeof k_glass[0] };
    static MwuiNode layers[LAYERS];
    const float gives = bay_motion_gives(percent);
    for (int i = 0; i < LAYERS; i++) {
        layers[i] = PageGlassGives(k_glass[i], gives, gives);
    }
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(layers)};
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

/* The words of each strap and, in its round socket, the keycap of the input that presses it. */
static const MwuiNode k_character_strap_left[] = {
    PAGE_WORDS("select.skins", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 18, 108, 42, 9),
    PAGE_WORDS("select.options.cap", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_CENTRE, 62, 105, 15, 13),
};
static const MwuiNode k_character_strap_right[] = {
    PAGE_WORDS("select.skins", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 42, 9),
    PAGE_WORDS("select.options.cap", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_CENTRE, 207, 105, 15, 13),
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
    return (MwuiCells){at.x + (float)GRID_FRAME, at.y + (float)GRID_FRAME, at.w - (float)(2 * GRID_FRAME), at.h - (float)(2 * GRID_FRAME)};
}

/**
 * Veils the glass beside the grid on both sides, from the last column that keeps its light to the console. It is drawn under
 * the consoles, which clip it to the glass. A window with no room past that column gives it no width.
 * @param page The page.
 * @param clear The columns beside each side of the grid that keep their light.
 * @param ends The pane it is a layer of.
 */
static void add_veils(PageNodes *page, int clear, MwuiSoft ends) {
    const float out = (float)(GRID_CELL * clear), left = (float)GRID_X, right = (float)(GRID_X + GRID_CELL * GRID_COLUMNS);
    const MwuiNode veils[] = {
        {.text_key = UI_SHADE_VEIL_LEFT, .hold = MWUI_HOLD_LEFT_CENTRE,
         .cells = {left, GLASS_TOP, -out, GLASS_END - GLASS_TOP}},
        {.text_key = UI_SHADE_VEIL_RIGHT, .hold = MWUI_HOLD_CENTRE_RIGHT,
         .cells = {right + out, GLASS_TOP, -out, GLASS_END - GLASS_TOP}},
    };
    for (size_t i = 0; i < sizeof veils / sizeof veils[0]; i++) {
        MwuiNode veil = veils[i];
        veil.kind = MWUI_IMAGE;
        veil.fit = MWUI_FIT_STRETCH;
        veil.soft = ends;
        add(page, veil);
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
    static PageNodes page;
    page.count = 0;
    /* The squares run the whole height of the glass, so they clear at its two ends with it. */
    const MwuiSoft ends = {GLASS_TOP, GLASS_END, PAGE_SOFT_ROWS};
    /* All columns look alike, so whole columns of the slide change nothing and the rest moves them by half of one at most. */
    const float part = (aside - roundf(aside)) * (float)GRID_CELL;
    /* One more on each side than the widest page has room for covers that half and stands behind the steel. */
    for (int i = -1 - RINGS_MAX; i <= GRID_COLUMNS + RINGS_MAX; i++) {
        /* One column of squares: the picture of a square repeats down it, a square to its 34 rows. */
        MwuiCells column = square_cells(i, 0);
        column.x += part;
        column.h = GRID_CELL * GRID_ROWS;
        add(&page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_CELL, .fit = MWUI_FIT_TILE_DOWN, .cut = 1,
                              .alpha = GRID_ALPHA, .cells = column, .soft = ends});
    }
    add_veils(&page, clear, ends);
    return page_of(&page);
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
/** The row of the costume button, and the rows of a column from the one beside it outward. */
static const int k_strap_rows[SELECT_RING_ROWS] = {3, 2, 4, 1, 5, 0};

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
 * @return The cell, or -1 for an id that is no square of the ring, as that of a hidden pack character.
 */
static int id_cell(int id) {
    if (id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER) {
        return id - UI_SELECT_ID_CHARACTER_CELL;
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
        return SelectSlots_Own(cell);
    }
    SelectSquare at = k_random;
    if (cell >= CELL_PACK) {
        (void)SelectSlots_PackSquare(&s_slots, cell - CELL_PACK, &at);
    }
    return at;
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
    const int owner = SelectSlots_Owner(at);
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
 * Finds the next character of a row around the ring.
 * @param state The select state.
 * @param at The square to start from.
 * @param way -1 for the left, 1 for the right.
 * @return The id of its button, or 0 for a row with no other one.
 */
static int beside_id(const UI_SelectState *state, SelectSquare at, int way) {
    const int columns = SelectSlots_Columns(s_slots.spare, s_slots.shown);
    for (int i = 1; i < columns; i++) {
        const int cell = cell_at(state, (SelectSquare){SelectRing_Wrap(at.column + way * i, columns), at.row});
        if (cell >= 0) {
            return cell_id(cell);
        }
    }
    return 0;
}

/**
 * Finds the next character of a column.
 * @param state The select state.
 * @param at The square to start from.
 * @param way -1 for up, 1 for down.
 * @return The id of its button, or 0 at the end of the column.
 */
static int along_id(const UI_SelectState *state, SelectSquare at, int way) {
    for (int row = at.row + way; row >= 0 && row < SELECT_RING_ROWS; row += way) {
        const int cell = cell_at(state, (SelectSquare){at.column, row});
        if (cell >= 0) {
            return cell_id(cell);
        }
    }
    return 0;
}

/**
 * Names where the four directions lead from a square. Down from the foot of a column is the costume button.
 * @param state The select state.
 * @param at The square.
 * @return The steps.
 */
static MwuiStep cell_step(const UI_SelectState *state, SelectSquare at) {
    const int down = along_id(state, at, 1);
    return (MwuiStep){.left = beside_id(state, at, -1), .right = beside_id(state, at, 1), .up = along_id(state, at, -1),
                      .down = down != 0 ? down : UI_SELECT_ID_CHARACTER_COSTUME};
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
 * Finds the row the cursor of a seat stands on: a square of the grid, a plate of the level or the emblem of a team. A fighter who is ready keeps a cursor, which only takes that back.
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
    if (entry->choosing && entry->step == SELECT_STEP_LEVEL) {
        return UI_SELECT_ID_CHARACTER_LEVEL + UI_SELECT_LEVELS * seat + entry->level;
    }
    if (entry->choosing && entry->step == SELECT_STEP_TEAM) {
        return team_id(seat, entry->team);
    }
    return select->cursor[seat] != UI_SELECT_ID_NONE ? select->cursor[seat] : seat_character(select, seat);
}

/** Finds whose cursor the input of a player moves on character select. */
static int character_driven(void *state, int player) {
    const UI_SelectState *select = state;
    return player >= 0 && player < UI_SELECT_PLAYERS ? select->drives[player] : SELECT_NOBODY;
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
    const MwuiRect page = mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_widen,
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
    const float aside = 0.5f * (mwui_square_columns(w, h, &k_widen) - (float)MWUI_PAGE_COLUMNS);
    return portrait_cells(-sides, 0).x + aside - SCROLL_ARROWS_CONSOLE_LEFT;
}

/** The way of the ring to the columns it shows, and the ring it was last built for. */
static GridShift s_ring_shift = {.at = GRID_SHIFT_SECONDS};
static int s_ring_turn, s_ring_columns;
/** The page stands open. The step notes it, since a build may not ask the registry that runs it. */
static bool s_ring_stands;

/**
 * Shifts the ring from the columns it showed to those it shows now, by the shorter way, and lets it be heard. A ring that opens
 * or that gained characters stands at once.
 * @param window The window.
 */
static void shift_ring(SelectWindow window) {
    if (!s_ring_stands || window.columns != s_ring_columns) {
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
    if (cell < UI_SELECT_ROSTER) {
        return k_portraits[cell];
    }
    if (cell < CELL_PACK) {
        return UI_ART_PORTRAIT_RANDOM;
    }
    UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + cell - CELL_PACK, key);
    return key;
}

/**
 * Builds a picture of the ring where the slide has it now. Its part past the glass is cut, since a bay stands open there.
 * @param key The image key.
 * @param cells Its box at rest.
 * @return The node.
 */
static MwuiNode ring_picture(const char *key, MwuiCells cells) {
    cells.x += ring_aside() * (float)GRID_CELL;
    MwuiNode node = grid_picture(key, cells);
    node.cut = 1;
    return node;
}

/**
 * Adds the portrait of a square of the ring, a faded one for a character that is shut here. The portraits of the cartridge bring a grey
 * background and those of pack characters are clear around the head, so a grey tile lies right under each of these. It moves, is cut and
 * fades with its portrait.
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 * @param at Its slot, which may be past the window, and its row.
 * @param key Room for the key of a pack character.
 */
static void add_portrait(PageNodes *page, const UI_SelectState *state, SelectWindow window, SelectSquare at, char key[RING_KEY_MAX]) {
    const SelectSquare square = {SelectRing_Column(window, at.column), at.row};
    const int cell = cell_at(state, square), shut = shut_at(state, square);
    if (cell < 0 && shut < 0) {
        return;
    }
    const int owner = cell >= 0 ? cell : CELL_PACK + shut;
    const int alpha = cell >= 0 ? 0 : SHUT_ALPHA;
    const MwuiCells cells = portrait_cells(at.column, at.row);
    if (owner >= CELL_PACK) {
        MwuiNode tile = ring_picture(UI_SHADE_PORTRAIT, cells);
        tile.alpha = alpha;
        add(page, tile);
    }
    MwuiNode shown = ring_picture(cell_portrait(owner, key), cells);
    shown.alpha = alpha;
    add(page, shown);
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
static void add_past(PageNodes *page, const UI_SelectState *state, SelectWindow window) {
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
        const int column = cell >= 0 ? cell_square(cell).column : 0;
        const bool moved = focus != state->ring.seen[seat] || column != state->ring.column[seat];
        if (cell >= 0 && moved) {
            window = SelectRing_Window(columns, sides, SelectRing_Reveal(window, column));
        }
        state->ring.seen[seat] = focus;
        state->ring.column[seat] = column;
    }
    state->ring.turn = window.turn;
    shift_ring(window);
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
static void add_unseen(PageNodes *page, Unseen *unseen, const UI_SelectState *state, SelectWindow window, int id) {
    const int cell = id_cell(id);
    int slot = 0;
    if (cell < 0 || SelectRing_Slot(window, cell_square(cell).column, &slot)) {
        return;
    }
    for (int i = 0; i < unseen->count; i++) {
        if (unseen->id[i] == id) {
            return;
        }
    }
    if (unseen->count == RING_UNSEEN_MAX) {
        page->count = PAGE_NODES_MAX + 1; /* refused by page_of */
        return;
    }
    const int at = unseen->count++;
    unseen->id[at] = id;
    unseen->step[at] = cell_step(state, cell_square(cell));
    add(page, (MwuiNode){.kind = MWUI_BUTTON, .id = id, .bare = 1, .step = &unseen->step[at],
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
    static PageNodes page;
    bool faded = false;
    const bool turns = window.shown < window.columns;
    page.count = 0;
    unseen.count = 0;
    if (turns) {
        add_past(&page, state, window);
    }
    for (int i = 0; i < window.shown * SELECT_RING_ROWS; i++) {
        const int slot = window.first + i / SELECT_RING_ROWS;
        const SelectSquare square = {SelectRing_Column(window, slot), i % SELECT_RING_ROWS};
        const int cell = cell_at(state, square);
        add_portrait(&page, state, window, (SelectSquare){slot, square.row}, keys[i]);
        faded = faded || shut_at(state, square) >= 0;
        if (cell < 0) {
            continue;
        }
        steps[i] = cell_step(state, square);
        add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = cell_id(cell), .bare = 1, .wheels = 1, .swipes = turns, .step = &steps[i],
                              .say = MWUI_SAY_SHIFT, .cells = portrait_cells(slot, square.row)});
        add_unseen(&page, &unseen, state, window, steps[i].left);
        add_unseen(&page, &unseen, state, window, steps[i].right);
    }
    for (int i = UI_SELECT_SEATS - 1; i >= 0; i--) {
        const int focus = character_focus(Com_Opaque(state), i);
        const int cell = id_cell(focus);
        if (cell >= 0) {
            const MwuiStep step = cell_step(state, cell_square(cell));
            add_unseen(&page, &unseen, state, window, focus);
            add_unseen(&page, &unseen, state, window, step.left);
            add_unseen(&page, &unseen, state, window, step.right);
            add_unseen(&page, &unseen, state, window, step.up);
            add_unseen(&page, &unseen, state, window, step.down);
        }
    }
    for (int i = UI_SELECT_SEATS - 1; i >= 0; i--) {
        const int cell = cursor_cell(state, i);
        int slot = 0;
        if (cell >= 0 && SelectRing_Slot(window, cell_square(cell).column, &slot)) {
            MwuiNode cursor = ring_picture(UI_ART_INK_CURSOR, square_cells(slot, cell_square(cell).row));
            cursor.rgb = seat_colours(i).light;
            add(&page, cursor);
        }
    }
    const char *line = ring_line(state, faded);
    if (line != nullptr) {
        add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = line, .bare = 1, .thin = 1,
                              .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_SPAN,
                              .cells = k_pack_title});
    }
    return page_of(&page);
}

/**
 * Adds a pin for each seat whose cursor is past the window: the number of the player and a bar in its colour, stuck to the
 * edge with the shorter way to it, in the row of its square.
 * @param page The page.
 * @param state The select state.
 * @param window The window.
 */
static void add_pins(PageNodes *page, const UI_SelectState *state, SelectWindow window) {
    const int last = window.first + window.shown - 1;
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        const int cell = cursor_cell(state, i);
        int slot = 0;
        if (cell < 0 || SelectRing_Slot(window, cell_square(cell).column, &slot)) {
            continue;
        }
        const SelectSquare at = cell_square(cell);
        const bool right = SelectRing_Wrap(at.column - window.turn - last, window.columns) <=
                           SelectRing_Wrap(window.turn + window.first - at.column, window.columns);
        /* the two seats of a corner stand side by side */
        const int inward = PIN_WIDTH * (i / SELECT_CORNERS);
        const float x = right ? (float)(GRID_X + GRID_CELL * (last + 1) - PIN_WIDTH - inward)
                              : (float)(GRID_X + GRID_CELL * window.first + inward);
        const float y = (float)(GRID_Y + GRID_CELL * at.row + 1 + PIN_STEP * seat_corner(i));
        const MwuiCells plate = {right ? x + 1 : x + (float)PIN_BAR, y + 1, PIN_WIDTH - PIN_BAR - 1, PIN_HEIGHT - 2};
        add(page, (MwuiNode){.kind = MWUI_FILL, .rgb = seat_colours(i).light, .alpha = BADGE_ALPHA_CHOSEN,
                             .cells = {x, y, PIN_WIDTH, PIN_HEIGHT}});
        add(page, (MwuiNode){.kind = MWUI_FILL, .rgb = k_badge.plate, .alpha = BADGE_ALPHA_CHOSEN, .cells = plate});
        add(page, number_label(state->seat[i].number, (MwuiCells){plate.x, y, plate.w, PIN_HEIGHT}));
    }
}

/**
 * Builds the tabs of a ring the window does not hold whole. The steel that is drawn after them covers their outer edges.
 * @param window The window.
 * @return The page, with nothing in it for a ring that does not turn.
 */
static MwuiNode build_tabs(SelectWindow window) {
    static MwuiNode nodes[SCROLL_ARROWS_NODES];
    const float gives = bay_motion_gives(bay_motion_width(&s_bays));
    const ScrollArrows arrows = {.steel = {SCROLL_ARROWS_CONSOLE_LEFT, SCROLL_ARROWS_CONSOLE_RIGHT},
                                 .grow = {inner_grow(0, gives), inner_grow(1, gives)},
                                 .room = s_tab_room,
                                 .id = {UI_SELECT_ID_RING_PREV, UI_SELECT_ID_RING_NEXT},
                                 .say = MWUI_SAY_SHIFT};
    const int count = window.shown < window.columns ? ScrollArrows_Build(&arrows, nodes) : 0;
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Builds what stands over the consoles: the button of the costume strap, and for a ring the window does not hold whole the
 * pins of the seats past it.
 * @param state The select state.
 * @param window The window.
 * @return The page.
 */
static MwuiNode build_controls(const UI_SelectState *state, SelectWindow window) {
    static PageNodes page;
    static MwuiStep strap;
    page.count = 0;
    /* The first column from the left that holds a character, so the strap always leads back to the portraits. */
    int inward = 0;
    for (int i = 0; i < window.shown * SELECT_RING_ROWS && inward == 0; i++) {
        const int column = SelectRing_Column(window, window.first + i / SELECT_RING_ROWS);
        const int cell = cell_at(state, (SelectSquare){column, k_strap_rows[i % SELECT_RING_ROWS]});
        inward = cell >= 0 ? cell_id(cell) : 0;
    }
    strap = (MwuiStep){.right = inward, .up = inward};
    add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_CHARACTER_COSTUME, .bare = 1, .bar = MWUI_BAR_CURSOR,
                          .strap = 1, .say = MWUI_SAY_STRAP, .hold = MWUI_HOLD_LEFT,
                          .step = &strap, .cells = {28, 104, 50, 14}});
    if (window.shown < window.columns) {
        add_pins(&page, state, window);
    }
    return page_of(&page);
}

/**
 * Adds the rack of a corner beside a bay as wide as the cartridge's: the badges of the costumes its fighter may wear stand at the
 * end next to the strap and every other slot is covered.
 * @param page The page.
 * @param corner The corner.
 * @param seat The fighter whose costumes it shows.
 */
static void add_costume_rack(PageNodes *page, int corner, const UI_SelectSeat *seat) {
    static const char *const badges[SELECT_CORNERS][UI_SELECT_COSTUMES] = UI_ART_COSTUMES;
    for (int slot = 0; slot < RACK_SLOTS; slot++) {
        const int costume = seat_is_lower(corner) ? slot : RACK_SLOTS - 1 - slot;
        if (!seat->seated || costume >= seat->costumes || costume >= UI_SELECT_COSTUMES) {
            add_plate(page, corner, slot);
            continue;
        }
        add_inner(page, corner, picture(badges[corner][costume], badge_cells(corner, slot),
                                        costume == seat->costume ? BADGE_ALPHA_CHOSEN : BADGE_ALPHA_IDLE));
    }
}

/**
 * Adds what a fighter who is ready has at the foot of its portrait: the badge, which takes the place of its name, and over it the
 * stripe and the emblem of its team.
 * @param page The page.
 * @param state The select state.
 * @param seat The seat.
 * @param part The part of the bay its portrait stands in.
 * @param half Whether that is half of the bay.
 * @param over The height of what stands between the badge and the emblem.
 */
static void add_ready_foot(PageNodes *page, const UI_SelectState *state, int seat, const SeatPart *part, bool half, float over) {
    const UI_SelectSeat *entry = &state->seat[seat];
    if (state->teams > 0) {
        add_team_mark(page, seat, part, half, (float)READY_HIGH + TEAM_STRIPE + over, entry->team);
    }
    add_ready_badge(page, seat, part, half, entry->number);
}

/** Adds what stands along the foot of a fighter who is chosen now, the emblems of the teams or its name, and gives the height. */
static float add_choice_foot(PageNodes *page, const UI_SelectState *state, int seat, const SeatPart *part) {
    static NameLines names[UI_SELECT_SEATS];
    const UI_SelectSeat *entry = &state->seat[seat];
    if (entry->step == SELECT_STEP_TEAM) {
        add_team_panel(page, seat, part, entry, state->teams);
        return TEAM_PANEL;
    }
    name_lines(&names[seat], entry->name);
    return add_nameplate(page, seat, part, &names[seat]);
}

/**
 * Adds a fighter who has its corner alone: the portrait across the whole bay, its foot with the selector over it and the badge of its
 * number.
 * @param page The page.
 * @param state The select state.
 * @param seat The seat.
 * @param part The bay.
 */
static void add_lone_fighter(PageNodes *page, const UI_SelectState *state, int seat, const SeatPart *part) {
    const UI_SelectSeat *entry = &state->seat[seat];
    const bool ready = !entry->choosing, picks = entry->choosing && entry->step == SELECT_STEP_FIGHTER;
    const bool level = entry->leveled && !picks;
    /* bays as wide as the cartridge's leave the rack free, which shows the costumes */
    const bool skins = picks && !entry->leveled && bay_motion_width(&s_bays) > BAY_WIDTH_CLASSIC;
    float foot = (float)READY_HIGH + (state->teams > 0 ? TEAM_STRIPE : 0.0f);
    if (ready) {
        add_ready_foot(page, state, seat, part, false, level ? SELECTOR_HIGH : 0.0f);
    } else {
        foot = add_choice_foot(page, state, seat, part);
    }
    if (level) {
        add_level(page, seat, part, foot, entry);
    }
    if (skins) {
        add_skins(page, seat, part, foot, entry);
    }
    add_player_badge(page, seat, part->cells, entry->number);
}

/**
 * Adds a fighter to its corner. One who shares it is ready, and its half of the bay has the READY badge alone.
 * @param page The page.
 * @param state The select state.
 * @param seat The seat.
 * @param place How it stands in the corner.
 */
static void add_fighter(PageNodes *page, const UI_SelectState *state, int seat, SelectPlace place) {
    const SeatPart part = seat_part(seat, wide_bay(seat, bay_motion_width(&s_bays)), page->gives, place);
    add_bay(page, seat, !state->waiting[seat], UI_SELECT_ID_CHARACTER_VIEW, part);
    if (place == SELECT_PLACE_WHOLE) {
        add_lone_fighter(page, state, seat, &part);
    } else {
        add_ready_foot(page, state, seat, &part, true, 0.0f);
    }
}

/**
 * Builds the bays and the racks of the four corners. A corner shows the fighter somebody chooses for, or both of its fighters side
 * by side with a strip of steel between them once they are ready. It is empty glass while its fighter waits for its turn.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_seats(const UI_SelectState *state) {
    static PageNodes page;
    page.count = 0;
    const int width = bay_motion_width(&s_bays);
    page.gives = bay_motion_gives(width);
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        const int shares = corner + SELECT_CORNERS;
        const SelectPlace places[2] = {UI_SelectSeatPlace(state, corner), UI_SelectSeatPlace(state, shares)};
        if (width <= BAY_WIDTH_CLASSIC) {
            add_costume_rack(&page, corner, &state->seat[places[0] == SELECT_PLACE_NONE ? shares : corner]);
        }
        const MwuiCells bay = wide_bay(corner, width);
        const MwuiGrow grow = bay_grow(corner, page.gives);
        if (places[0] == SELECT_PLACE_NONE && places[1] == SELECT_PLACE_NONE) {
            if (state->seat[corner].seated) {
                add_glass(&page, corner, (SeatPart){bay, grow});
            } else {
                add_bay(&page, corner, false, UI_SELECT_ID_NONE, (SeatPart){bay, grow});
            }
            continue;
        }
        if (places[0] == SELECT_PLACE_LEFT) {
            const SeatPart strip = {{bay.x + 0.5f * (bay.w - SELECT_HALF_GAP), bay.y, SELECT_HALF_GAP, bay.h},
                                    {.x = grow.x + 0.5f * grow.w}};
            add_part_fill(&page, corner, &strip, strip.cells, k_badge.plate);
        }
        for (int i = 0; i < 2; i++) {
            if (places[i] != SELECT_PLACE_NONE) {
                add_fighter(&page, state, corner + SELECT_CORNERS * i, places[i]);
            }
        }
    }
    return page_of(&page);
}

/**
 * Builds character select. The pointer shares the cursor of the first player.
 * @param state The select state.
 * @param focus_id Receives the row under the cursor of the first player.
 * @return The root.
 */
static const MwuiNode *select_build_character(void *state, int *focus_id) {
    static MwuiNode pages[10];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_CHARACTER, select);
    SelectSlots_Fill(&s_slots, select->open, select->packs, select->pack_hidden);
    UI_SelectBaysTake(UI_SELECT_OWNER_CHARACTER);
    *focus_id = character_focus(select, character_driven(select, 0));
    s_sides = window_sides();
    s_tab_room = window_tab_room(s_sides);
    const SelectWindow window = follow_cursors(select, s_sides);
    pages[0] = build_glass(bay_motion_width(&s_bays));
    pages[1] = build_grid(s_slots.shown > 0 ? s_sides : 0, ring_aside());
    pages[2] = build_ring(select, window);
    pages[3] = build_tabs(window);
    build_consoles(bay_motion_width(&s_bays), &pages[4]);
    pages[6] = build_seats(select);
    pages[7] = (MwuiNode)SELECT_LEFT(k_character_strap_left);
    pages[8] = (MwuiNode)SELECT_RIGHT(k_character_strap_right);
    pages[9] = build_controls(select, window);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_widen, .chrome = PAGE_CHROME_RACKS, .sideways = 1,
                      MWUI_CHILDREN(pages)};
    return &root;
}

/**
 * Steps the ring of the open page: it follows a window of another shape, which holds another part of the ring or has other room for
 * its tabs, and it slides.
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
    return grid_shift_step(&s_ring_shift, seconds) ? UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) : MOTECH_OK;
}

int UI_SelectStep(double seconds) {
    s_ring_stands = UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER && UI_SceneSettled(UI_LAYER_MENU);
    const int status = s_ring_stands ? step_ring(seconds) : MOTECH_OK;
    if (status != MOTECH_OK) {
        return status;
    }
    const bool shut = UI_ScreenTop(UI_LAYER_MENU) == s_bays.menu && UI_SceneSettled(UI_LAYER_MENU);
    if (!shut || !bay_motion_moves(&s_bays)) {
        return MOTECH_OK; /* the bays move once the doors of their menu have shut */
    }
    return bay_motion_step(&s_bays, seconds) ? UI_ScreenRefresh(s_bays.menu) : MOTECH_OK;
}

/* ---- equipment select, owner 8 ---------------------------------------------------------------------------------- */

/** The wire from a rack slot to the item: a straight piece at the rack and the slope to the item. */
typedef struct Wire {
    MwuiCells straight;
    const char *slope; /* nullptr for a wire that runs straight */
    MwuiCells bent;
} Wire;

static const Wire k_wires[SELECT_CORNERS][UI_SELECT_EQUIP_COLUMNS] = {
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

/** The longest image key of a tile, with its NUL. */
enum { TILE_KEY_MAX = 24 };
/** The lights of the ammunition under the tiles of a rack, column by column: bullets, energy and explosives, as 0xRRGGBB. */
static const uint32_t k_ammunition[UI_SELECT_EQUIP_COLUMNS] = {0x5C93D6, 0x5C93D6, 0x74B84E, 0x74B84E, 0xD0603C};
/** The alpha of the picture of a pack weapon out of the cursor. */
enum { PACK_TILE_IDLE = 130 };

static const MwuiNode k_equip_strap_left[] = {
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_RIGHT, 16, 108, 44, 9),
};
static const MwuiNode k_equip_strap_right[] = {
    PAGE_WORDS("select.default", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 224, 108, 44, 9),
};

/** What stands in a slot of a rack. */
typedef struct RackSlot {
    int corner, slot;
    bool ok;     /* the last one, which confirms */
    bool empty;  /* the player has it and it holds no item, or the player does not have it */
    bool lit;    /* the cursor stands on it, or the player is done and every tile is in force */
    bool cursor; /* the cursor of a player who chooses stands on it */
} RackSlot;

/** Reads a slot of the rack of a player. */
static RackSlot read_slot(const UI_SelectLoadout *loadout, int corner, int slot) {
    const bool ok = slot == UI_SELECT_EQUIP_COLUMNS;
    const bool item = !ok && !loadout->fixed && loadout->badge[slot] >= 0, holds = ok || item;
    const bool under = slot == loadout->column;
    return (RackSlot){.corner = corner, .slot = slot, .ok = ok, .empty = !loadout->seated || !holds,
                      .lit = under || !loadout->choosing, .cursor = under && loadout->choosing};
}

/**
 * Adds the tile of a slot: the shape of the cartridge cut into steel over the light of its ammunition. A pack weapon brings a picture
 * of its own, which lies on the steel as it is. The one under the cursor is framed in the colour of the player.
 * @param page The page.
 * @param at The slot.
 * @param badge The archive record of the picture of its item, or the picture number of a pack weapon.
 */
static void add_tile(PageNodes *page, const RackSlot *at, int badge) {
    static char keys[SELECT_CORNERS][RACK_SLOTS][TILE_KEY_MAX];
    char *key = keys[at->corner][at->slot];
    const bool pack = !at->ok && badge >= PACK_PICTURE_FIRST;
    SteelTile tile = {.cells = slot_cells(at->corner, at->slot), .shape_cells = badge_cells(at->corner, at->slot), .lit = at->lit};
    MwuiNode nodes[STEEL_TILE_NODES], frame[STEEL_FRAME_NODES];
    if (at->ok) {
        Com_Text(key, TILE_KEY_MAX, "%s", UI_ART_INK_OK);
    } else if (pack) {
        UI_BadgeKey(badge, key);
    } else {
        Com_Text(key, TILE_KEY_MAX, UI_ART_INK_RECORD, badge);
    }
    if (!pack) {
        tile.shape = key;
    }
    if (!at->ok) {
        tile.glow = k_ammunition[at->slot];
    }
    const int count = SteelTile_Build(&tile, nodes);
    for (int i = 0; i < count; i++) {
        add_inner(page, at->corner, nodes[i]);
    }
    if (pack) {
        add_inner(page, at->corner, picture(key, tile.shape_cells, at->lit ? BADGE_ALPHA_CHOSEN : PACK_TILE_IDLE));
    }
    SteelTile_BuildFrame(tile.cells, seat_colours(at->corner).light, frame);
    for (int i = 0; at->cursor && i < STEEL_FRAME_NODES; i++) {
        add_inner(page, at->corner, frame[i]);
    }
}

/**
 * Adds the rack of a corner. A slot with nothing in it is covered. The rack of a player who chooses takes the cursor of that player
 * alone, also while a bay that closes still covers what it shows.
 * @param page The page.
 * @param corner The corner.
 * @param player The player whose rack it is.
 * @param loadout What that player has.
 */
static void add_rack(PageNodes *page, int corner, int player, const UI_SelectLoadout *loadout) {
    static MwuiStep steps[SELECT_CORNERS][RACK_SLOTS];
    const bool bare = bay_motion_width(&s_bays) <= BAY_WIDTH_CLASSIC;
    const int first = loadout->fixed ? UI_SELECT_EQUIP_COLUMNS : 0; /* a fixed rack has OK alone */
    for (int slot = 0; slot < RACK_SLOTS; slot++) {
        const RackSlot at = read_slot(loadout, corner, slot);
        const bool own = at.ok || !loadout->fixed; /* a slot the player has */
        if (bare && at.empty) {
            add_plate(page, corner, slot);
        } else if (bare) {
            add_tile(page, &at, at.ok ? 0 : loadout->badge[slot]);
        }
        if (own && loadout->choosing) {
            MwuiStep *step = &steps[corner][slot];
            /* up and down walk the rack alone, past the model of the item beside it */
            *step = (MwuiStep){0};
            step->up = slot > first ? UI_SelectEquipRow(corner, slot - 1) : 0;
            step->down = at.ok ? 0 : UI_SelectEquipRow(corner, slot + 1);
            add_inner(page, corner, (MwuiNode){.kind = at.ok ? MWUI_BUTTON : MWUI_CHOICE, .id = UI_SelectEquipRow(corner, slot),
                                               .bare = 1, .seat = player + 1, .step = step, .cells = slot_cells(corner, slot)});
        }
    }
}

/**
 * Builds the bays and the racks of the corners: the tile of the item in each column and OK in the last slot.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_racks(const UI_SelectState *state) {
    static PageNodes page;
    page.count = 0;
    const int width = bay_motion_width(&s_bays);
    page.gives = bay_motion_gives(width);
    for (int i = 0; i < SELECT_CORNERS; i++) {
        const int player = UI_SelectRackPlayer(state, i);
        const UI_SelectLoadout *loadout = &state->loadout[player];
        const MwuiCells bay = wide_bay(i, width);
        add_bay(&page, i, loadout->seated && !state->waiting[i], UI_SELECT_ID_EQUIP_VIEW,
                (SeatPart){bay, bay_grow(i, page.gives)});
        if (loadout->seated) {
            add_player_badge(&page, i, bay, player + 1);
        }
        add_rack(&page, i, player, loadout);
    }
    return page_of(&page);
}

/**
 * Builds what stands between the consoles: the anchor dot of every seat, and for a player who chooses the wire from the
 * slot under the cursor to the dot, the room of the 3D item, which the pointer turns through the items, and its name. A wire bends beside its rack at every window
 * width: the straight piece stays with the rack and the slope widens from the elbow to the middle. A wire with no
 * slope widens as a whole.
 * @param state The select state.
 * @return The page.
 */
static MwuiNode build_items(const UI_SelectState *state) {
    static const char *const names[SELECT_CORNERS] = {"select.item.0", "select.item.1", "select.item.2", "select.item.3"};
    static MwuiStep back[SELECT_CORNERS];
    static PageNodes page;
    page.count = 0;
    page.gives = bay_motion_gives(bay_motion_width(&s_bays));
    for (int i = 0; i < SELECT_CORNERS; i++) {
        const int player = UI_SelectRackPlayer(state, i);
        const UI_SelectLoadout *loadout = &state->loadout[player];
        add(&page, picture(UI_ART_DOT, (MwuiCells){138, k_dot_y[i], 6, 6}, ITEM_NAME_ALPHA));
        const bool turns = loadout->choosing && !loadout->fixed;
        const bool item = loadout->column >= 0 && loadout->column < UI_SELECT_EQUIP_COLUMNS;
        if (!turns || !item) {
            continue;
        }
        const Wire *wire = &k_wires[i][loadout->column];
        const MwuiNode straight = picture(UI_ART_WIRE, wire->straight, ITEM_NAME_ALPHA);
        MwuiNode to_middle = wire->slope ? picture(wire->slope, wire->bent, ITEM_NAME_ALPHA) : straight;
        to_middle.hold = seat_is_right(i) ? MWUI_HOLD_CENTRE_RIGHT : MWUI_HOLD_LEFT_CENTRE;
        /* its end at the rack moves inward and its end in the middle stays */
        to_middle.grow = (MwuiGrow){.x = seat_is_right(i) ? 0.0f : page.gives, .w = -page.gives};
        if (wire->slope) {
            add_inner(&page, i, straight);
        }
        add(&page, to_middle);
        add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = names[i], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                              .align = MWUI_ALIGN_CENTRE, .alpha = ITEM_NAME_ALPHA, .cells = {103, k_item_name_y[i], 79, 13}});
        add(&page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_EQUIP_ITEM_VIEW + i, .cells = k_item[i]});
        /* The model is a choice as its slot is: a press goes on to the next item, a secondary press goes back and a wheel does both. No
         * direction leads to it, and up and down lead from it back to its slot. */
        const int slot = UI_SelectEquipRow(i, loadout->column);
        back[i] = (MwuiStep){.up = slot, .down = slot};
        add(&page, (MwuiNode){.kind = MWUI_CHOICE, .id = UI_SELECT_ID_EQUIP_ITEM_TURN + i, .bare = 1, .press = MWUI_PRESS_KEEPS,
                              .seat = player + 1, .step = &back[i], .cells = k_item[i]});
    }
    return page_of(&page);
}

/**
 * Finds the slot the cursor of a player stands on. A player who confirmed keeps a cursor, which only takes the confirm back.
 * @param state The select state.
 * @param seat The player.
 * @return The row, or 0 for a player who has no seat and for one who waits for the corner.
 */
static int equipment_focus(void *state, int seat) {
    const UI_SelectState *select = state;
    if (seat < 0 || seat >= UI_SELECT_PLAYERS || !select->loadout[seat].seated) {
        return UI_SELECT_ID_NONE;
    }
    if (seat >= SELECT_CORNERS && select->loadout[seat - SELECT_CORNERS].choosing) {
        return UI_SELECT_ID_NONE;
    }
    const UI_SelectLoadout *loadout = &select->loadout[seat];
    const int column = loadout->fixed ? UI_SELECT_EQUIP_COLUMNS : loadout->column;
    return column >= 0 && column < UI_SELECT_EQUIP_ROWS ? UI_SelectEquipRow(seat_corner(seat), column) : UI_SELECT_ID_NONE;
}

/**
 * Finds whose rack the input of a player turns. For one person every pad is that person's, as on Player Select. While a bot plays
 * Player 2 the first player chooses for it once the own choice stands.
 */
static int equipment_driven(void *state, int player) {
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
    *focus_id = equipment_focus(select, equipment_driven(select, 0));
    pages[0] = build_glass(bay_motion_width(&s_bays));
    build_consoles(bay_motion_width(&s_bays), &pages[1]);
    pages[3] = build_racks(select);
    pages[4] = build_items(select);
    pages[5] = (MwuiNode)SELECT_LEFT(k_equip_strap_left);
    pages[6] = (MwuiNode)SELECT_RIGHT(k_equip_strap_right);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_widen, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(pages)};
    return &root;
}

/* ---- the items of a Trials run, owner 20049 ------------------------------------------------------------------------ */

static const MwuiNode k_bag_strap_left[] = {
    PAGE_WORDS("select.bag.go", UI_FONT_STYLE_THIN_STRAP, MWUI_ALIGN_LEFT, 18, 108, 64, 9),
    {.kind = MWUI_BUTTON, .id = UI_SELECT_ID_BAG_GO, .bare = 1, .bar = MWUI_BAR_CURSOR, .strap = 1,
     .cells = {15, 103, 66, 15}},
};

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
    static PageNodes page;
    page.count = 0;
    for (int i = 0; i < UI_SELECT_BAG_ITEMS; i++) {
        const UI_SelectItem *item = &bag->item[i];
        const MwuiCells at = UI_SelectBagCells(i);
        add(&page, (MwuiNode){.kind = MWUI_BUTTON, .id = UI_SELECT_ID_BAG_CELL + i, .bare = 1, .cells = at});
        if (i == bag->cursor) {
            MwuiNode cursor = picture(UI_ART_INK_CURSOR, at, 0);
            cursor.rgb = seat_colours(0).light;
            add(&page, cursor);
        }
        if (item->held == 0) {
            continue;
        }
        add(&page, (MwuiNode){.kind = MWUI_VIEWPORT, .id = UI_SELECT_ID_BAG_VIEW + i,
                              .cells = {at.x + (float)GRID_FRAME, at.y + (float)GRID_FRAME, at.w - (float)(2 * GRID_FRAME), at.h - (float)(2 * GRID_FRAME)}});
        Com_Text(words[i][0], sizeof words[i][0], "%c%d", MWUI_LITERAL_PREFIX, item->held - item->brought);
        add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = words[i][0], .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                              .align = MWUI_ALIGN_RIGHT, .cells = {at.x + 16, at.y + 23, 14, 9}});
        if (item->brought > 0) {
            Com_Text(words[i][1], sizeof words[i][1], "%c+%d", MWUI_LITERAL_PREFIX, item->brought);
            add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = words[i][1], .bare = 1, .thin = 1,
                                  .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT, .cells = {at.x + 4, at.y + 23, 14, 9}});
        }
    }
    const char *under = bag->cursor >= 0 && bag->cursor < UI_SELECT_BAG_ITEMS ? bag->item[bag->cursor].name : "";
    Com_Text(name, sizeof name, "%c%s", MWUI_LITERAL_PREFIX, under);
    add(&page, (MwuiNode){.kind = MWUI_LABEL, .text_key = name, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                          .align = MWUI_ALIGN_CENTRE, .cells = k_pack_title});
    return page_of(&page);
}

/**
 * Builds the page of the items over the glass, the grid and the consoles of character select.
 * @param state The select state.
 * @param focus_id Receives the square under the cursor.
 * @return The root.
 */
static const MwuiNode *select_build_bag(void *state, int *focus_id) {
    static PageNodes bays;
    static MwuiNode pages[7];
    static MwuiNode root;
    UI_SelectState *select = state;
    G_SelectSnapshot(UI_SELECT_OWNER_BAG, select);
    bays.count = 0;
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        add_bay(&bays, seat, false, UI_SELECT_ID_NONE, (SeatPart){k_bay[seat], {0}});
        for (int slot = 0; slot < RACK_SLOTS; slot++) {
            add_plate(&bays, seat, slot);
        }
    }
    *focus_id = UI_SELECT_ID_BAG_CELL + select->bag.cursor;
    pages[0] = (MwuiNode)SELECT_GLASS;
    pages[1] = build_grid(0, 0.0f);
    pages[2] = build_bag(&select->bag);
    pages[3] = (MwuiNode)SELECT_LEFT(k_console_left);
    pages[4] = (MwuiNode)SELECT_RIGHT(k_console_right);
    pages[5] = page_of(&bays);
    pages[6] = (MwuiNode)SELECT_LEFT(k_bag_strap_left);
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_widen, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(pages)};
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
    {"select.level.2", 0, "HARD"},                  {"select.team", ROM_TEXT_TEAM, nullptr},
    {"select.default", ROM_TEXT_DEFAULT, nullptr},
    {"select.free", ROM_TEXT_FREE_SEAT, nullptr},
    {"select.skins", ROM_TEXT_SKINS, nullptr},      {"select.for.bot", 0, "CHOOSE THE BOT"},
    {"select.shut", 0, "NO TRIAL"},                 {"select.shut.arena", 0, "NO ARENA TRIAL"},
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
 * Finds the item a player chooses.
 * @param state The select state.
 * @param digit The end of the key: the corner of the player.
 * @return Its name, or nullptr for no such player.
 */
static const char *item_text(const UI_SelectState *state, const char *digit) {
    const int corner = digit[0] - '0';
    const bool known = corner >= 0 && corner < SELECT_CORNERS && digit[1] == '\0';
    return known ? ended(state->loadout[UI_SelectRackPlayer(state, corner)].item) : nullptr;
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
        return item_text(state, key + sizeof item - 1);
    }
    if (strcmp(key, "select.options.cap") == 0) {
        static char cap[PROMPT_LINE_BYTES];
        return prompt_strap("", cap, sizeof cap) == MOTECH_OK ? cap : nullptr;
    }
    if (strcmp(key, "select.bag.go") == 0) {
        static char go[PROMPT_LINE_BYTES];
        return prompt_strap(RomText(ROM_TEXT_CONTINUE), go, sizeof go) == MOTECH_OK ? go : nullptr;
    }
    if (strcmp(key, "select.named") == 0) {
        return state->named >= 0 && memchr(state->named_title, '\0', sizeof state->named_title) ? state->named_title : nullptr;
    }
    return nullptr;
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_state;
}

int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    static const struct {
        int first, count;
        const MwuiCells *cells;
    } views[] = {{UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_SEATS, k_bay},
                 {UI_SELECT_ID_EQUIP_VIEW, SELECT_CORNERS, k_bay},
                 {UI_SELECT_ID_EQUIP_ITEM_VIEW, SELECT_CORNERS, k_item},
                 {UI_SELECT_ID_TREE_VIEW, SELECT_CORNERS, k_bay},
                 {UI_SELECT_ID_CAREER_VIEW, SELECT_CORNERS, k_bay}};
    const bool finite = isfinite(target_w) && isfinite(target_h);
    if (!out || !finite || !(fminf(target_w, target_h) > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        if (node_id < views[i].first || node_id >= views[i].first + views[i].count) {
            continue;
        }
        const int player = node_id - views[i].first;
        const MwuiRect target = {0.0f, 0.0f, target_w, target_h};
        const int percent = bay_motion_width(&s_bays);
        const MwuiCells bay = wide_bay(player, percent);
        const float gives = bay_motion_gives(percent);
        const bool shares = views[i].first == UI_SELECT_ID_CHARACTER_VIEW;
        const SeatPart part = seat_part(player, bay, gives, shares ? UI_SelectSeatPlace(&s_state, player) : SELECT_PLACE_WHOLE);
        MwuiCells cells = views[i].cells[seat_corner(player)];
        switch (views[i].first) {
        case UI_SELECT_ID_TREE_VIEW: { /* its console has the two bays of the left side alone */
            const MwuiWiden *widen = PageConsoleWiden(s_state.narrow_bays);
            if (!seat_is_right(player)) {
                cells = bay_extra_cells(target, widen, cells, (MwuiGrow)PAGE_BAY_GROWS);
            }
            *out = mwui_square_box(target, widen, cells, MWUI_HOLD_LEFT);
            break;
        }
        case UI_SELECT_ID_CAREER_VIEW:
            *out = mwui_square_box(target, &k_honors_widen, s_state.career_bay, MWUI_HOLD_LEFT);
            break;
        case UI_SELECT_ID_EQUIP_ITEM_VIEW:
            *out = mwui_square_box(target, &k_widen, cells, MWUI_HOLD_CENTRE);
            break;
        default:
            cells = bay_extra_cells(target, &k_widen, part.cells, part.grow);
            *out = mwui_square_box(target, &k_widen, cells, seat_hold(player));
            break;
        }
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera's picture is 4:3 and as tall as the page, so it is 12 cells wider than the grid of 284. */
    static const MwuiCells picture_cells = {-6, 0, (float)MWUI_PAGE_ROWS * 4.0f / 3.0f, MWUI_PAGE_ROWS};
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
 * @param seat_driven Finds whose cursor the input of a player moves, or nullptr as seat_focus.
 * @param type The screen type.
 * @return MOTECH_OK or the registry refusal.
 */
static int select_register(int owner, int backdrop, const char *name, const MwuiNode *(*build)(void *, int *),
                           int (*seat_focus)(void *, int), int (*seat_driven)(void *, int),
                           const UI_ScreenType *type) {
    const UI_ScreenDef def = {.owner = owner,
                              .backdrop = backdrop,
                              .layer = UI_LAYER_MENU,
                              .name = name,
                              .build = build,
                              .text = select_text,
                              .state = &s_state,
                              .seat_focus = seat_focus,
                              .seat_driven = seat_driven,
                              .type = type};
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

/** Registers character select, equipment select and the items of a run. */
void UI_ScreensSelect(void) {
    (void)select_register(UI_SELECT_OWNER_CHARACTER, UI_BACKDROP_BLACK, "Character select", select_build_character,
                          character_focus, character_driven, &UI_SCREEN_FIGHTERS);
    (void)select_register(UI_SELECT_OWNER_EQUIPMENT, UI_BACKDROP_BLACK, "Equipment and weapon select",
                          select_build_equipment, equipment_focus, equipment_driven, &UI_SCREEN_RACKS);
    (void)select_register(UI_SELECT_OWNER_BAG, UI_BACKDROP_BLACK, "Items of a run", select_build_bag, nullptr, nullptr,
                          &UI_SCREEN_FIGHTERS);
}
