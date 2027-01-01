/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_weapon_select.c
 * @brief Weapon select on its own: the cursor and whose rack an input turns, the slots and the wire of every icon in every shape of
 *        window, wires from racks of any number of slots, packed racks of every set of weapons, the words, and 3D boxes that are the
 *        holes of the page.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../archive_art.h"
#include "../mwui_theme.h"
#include "../prompt_line.h"
#include "../screens/console_page.h"
#include "../screens/console_strap.h"
#include "../screens/rom_text.h"
#include "../screens/select_rack.h"
#include "../screens/select_state.h"
#include "../screens/steel_tile.h"
#include "../screens/weapon_select.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include "../weapon_icon.h"
#include "assets/builtin_art.h"
#include "assets/pack_arsenal.h"
#include "motech/status.h"
#include "steel_edge.h"
#include "test_check.h"
#include "test_text.h"
#include "wire_art.h"

enum { BOXES = 512 };
static const float k_windows[][2] = {{640, 480},   {1440, 1080}, {1280, 1024}, {1920, 1080}, {2520, 1080},
                                     {3840, 1080}, {1080, 1920}, {419, 1999},  {1337, 777}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

static UI_SelectState s_state, s_game;
static UI_ScreenDef s_page;
static MwuiBox s_boxes[BOXES];
static int s_count, s_focus;

/** The melee weapons of the Turok packs, and one of a pack the program has no shape of. */
static const char *const k_arms[] = {"turok1:knife", "turok2:raptor_claw", "turok2:talon",    "turok2:war_blade", "turok3:blade",
                                     "turok3:claw",  "turok3:spear",       "turok3:tomahawk", "fixture:zapper"};
enum { ARMS = sizeof k_arms / sizeof k_arms[0] };

/** The badges of the 15 guns of the cartridge and of the Warhammer. */
static const int k_guns[] = {169, 171, 172, 177, 179, 162, 154, 155, 153, 170, 174, 176, 152, 173, 175, WEAPON_ICON_WARHAMMER};
enum { GUNS = sizeof k_guns / sizeof k_guns[0] };

const char *Pack_ArsenalName(int number) {
    const int place = number - PACK_WEAPON_FIRST;
    return place >= 0 && place < ARMS ? k_arms[place] : nullptr;
}

bool Builtin_HasImage(const char *path) {
    return strncmp(path, BUILTIN_WEAPON_PICTURES "turok", sizeof BUILTIN_WEAPON_PICTURES - 1 + 5) == 0;
}

/* ---- the registry, the words and the game, faked ---------------------------------------------------------------- */

const UI_ScreenType UI_SCREEN_RACKS = {.name = "racks"};

UI_SelectState *UI_SelectStateGet(void) {
    return &s_state;
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    Test_Check(owner == UI_SELECT_OWNER_EQUIPMENT, "the page asks for its own values");
    *state = s_game;
}

int UI_ScreenCheck(const UI_ScreenDef *def, char *why, size_t capacity) {
    (void)def, (void)why, (void)capacity;
    return MOTECH_OK;
}

int UI_ScreenRegister(const UI_ScreenDef *def) {
    s_page = *def;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    (void)layer;
    return UI_SELECT_OWNER_EQUIPMENT;
}

bool UI_SceneSettled(int layer) {
    (void)layer;
    return true;
}

bool UI_SceneKeepsDoors(int layer, int chrome) {
    return layer == UI_LAYER_MENU && chrome == PAGE_CHROME_RACKS;
}

const char *RomText(int id) {
    return id == ROM_TEXT_DEFAULT ? "DEFAULT" : "FREE";
}

int prompt_strap(const char *words, char *out, size_t capacity) {
    Test_Text(out, capacity, "%s[A]", words);
    return MOTECH_OK;
}

/* ---- the page ---------------------------------------------------------------------------------------------------- */

/** Seats players with an item in each column. The ones before the turn are done. */
static void seat_players(int players, int turn, int column) {
    s_game = (UI_SelectState){0};
    for (int i = 0; i < players; i++) {
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = i >= turn, .column = column, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}, .item = "SHOTGUN"};
    }
}

/** Builds the page and solves it in a window. */
static void solve(const float window[2]) {
    const MwuiNode *root = s_page.build(s_page.state, &s_focus);
    s_count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]}, 1.0f, s_boxes, BOXES);
    Test_Check(s_count > 0, "the page solves");
}

/** Finds the box of an id, or nullptr. */
static const MwuiBox *box_of(int id) {
    for (int i = 0; i < s_count; i++) {
        if (s_boxes[i].node->id == id) {
            return &s_boxes[i];
        }
    }
    return nullptr;
}

/** The pieces of the wire on the page, from the rack on. */
static int wire_of(const MwuiBox *pieces[WIRE_LEAD_NODES]) {
    int count = 0;
    for (int i = 0; i < s_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        const bool across = node->hold == MWUI_HOLD_LEFT_CENTRE || node->hold == MWUI_HOLD_CENTRE_RIGHT;
        if (node->kind == MWUI_IMAGE && (across || strcmp(node->text_key, UI_ART_WIRE) == 0)) {
            Test_Check(count < WIRE_LEAD_NODES, "a page has one wire");
            pieces[count++] = &s_boxes[i];
        }
    }
    return count;
}

/** Tells whether two lengths are the same to so many pixels. */
static bool near(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

/** The wire of the slot under the cursor, in one window: from the icon on the rack to the dot, with no gap. */
static void check_wire(int corner, int column, const float window[2]) {
    const float cell = fminf(window[0] / 284.0f, window[1] / 222.0f);
    const bool right = corner % 2 != 0;
    const MwuiBox *row = box_of(UI_SelectEquipRow(corner, column)), *pieces[WIRE_LEAD_NODES] = {0};
    const int count = wire_of(pieces);
    Test_Check(row && count > 0, "the slot under the cursor has a wire");
    const MwuiBox *dot = nullptr;
    for (int i = 0, dots = 0; i < s_count; i++) {
        if (s_boxes[i].node->kind == MWUI_IMAGE && strcmp(s_boxes[i].node->text_key, UI_ART_DOT) == 0 && dots++ == corner) {
            dot = &s_boxes[i];
        }
    }
    Test_Check(dot != nullptr, "every corner has its dot");
    const MwuiRect start = pieces[0]->rect, end = pieces[count - 1]->rect;
    Test_Check(near(right ? start.x1 : start.x0, right ? row->rect.x0 : row->rect.x1, 1.0f), "the wire leaves the rack at its edge");
    Test_Check(near(0.5f * (start.y0 + start.y1), 0.5f * (row->rect.y0 + row->rect.y1), 1.0f * cell + 1.0f), "at the height of the icon");
    Test_Check(near(right ? end.x0 : end.x1, 0.5f * (dot->rect.x0 + dot->rect.x1), 1.0f), "and ends in the middle of the dot");
    Test_Check(count == 1 || near(right ? start.x0 : start.x1, right ? end.x1 : end.x0, 1.0f), "its pieces meet");
    if (count > 1) {
        const bool down = start.y0 < end.y0 + 1.0f && end.y1 > start.y1 + 1.0f;
        Test_Check(near(down ? end.y0 : end.y1, down ? start.y0 : start.y1, 1.0f), "with no step at the elbow");
        Test_Check(near(down ? end.y1 : end.y0, 0.5f * (dot->rect.y0 + dot->rect.y1) + (down ? 2.0f : -2.0f) * cell, 1.5f),
                   "and at the height of the dot");
    } else {
        Test_Check(start.y1 > dot->rect.y0 && start.y0 < dot->rect.y1, "a level wire touches the dot");
    }
}

/** Every corner and column, each in every third window: the wire, the slots on the rack and the 3D boxes as the holes of the page. */
static void check_layout(void) {
    for (int i = 0; i < SELECT_CORNERS * UI_SELECT_EQUIP_COLUMNS * WINDOWS; i++) {
        const float *window = k_windows[i % WINDOWS];
        const int column = i / WINDOWS % UI_SELECT_EQUIP_COLUMNS, corner = i / WINDOWS / UI_SELECT_EQUIP_COLUMNS;
        /* the corners and columns share the windows out between them, so each window still holds every corner */
        if ((i % WINDOWS + column + corner) % 3 != 0) {
            continue;
        }
        seat_players(SELECT_CORNERS, corner, column);
        solve(window);
        check_wire(corner, column, window);
        for (int view = 0; view < SELECT_CORNERS + 1; view++) {
            const int id = view < SELECT_CORNERS ? UI_SELECT_ID_EQUIP_VIEW + view : UI_SELECT_ID_EQUIP_ITEM_VIEW + corner;
            const MwuiBox *hole = box_of(id);
            BayView at;
            MwuiRect box;
            Test_Check(hole && WeaponSelect_View(id, &at) && BayView_Box(&at, window[0], window[1], &box) == MOTECH_OK, "every fighter and the item have a box");
            Test_Check(hole->rect.x0 == box.x0 && hole->rect.y0 == box.y0 && hole->rect.x1 == box.x1 && hole->rect.y1 == box.y1,
                       "and it is the hole in the page");
        }
        const float cell = fminf(window[0] / 284.0f, window[1] / 222.0f);
        for (int slot = 1; slot < UI_SELECT_EQUIP_ROWS; slot++) {
            const MwuiBox *over = box_of(UI_SelectEquipRow(corner, slot - 1)), *under = box_of(UI_SelectEquipRow(corner, slot));
            Test_Check(over && under && over->rect.y1 == under->rect.y0 && over->rect.x0 == under->rect.x0, "the slots stand under each other");
            Test_Check(near(under->rect.x1 - under->rect.x0, 33.0f * cell, 1.0f), "as wide as the rack");
        }
    }
}

/** Checks that a picture is cut into the steel of a slot once, in its own proportion and inside the slot. */
static void check_cut(const char *key, int slot) {
    const MwuiBox *row = box_of(UI_SelectEquipRow(0, slot));
    int cuts = 0;
    for (int i = 0; i < s_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        if (node->kind != MWUI_IMAGE || strcmp(node->text_key, key) != 0) {
            continue;
        }
        const MwuiRect at = s_boxes[i].rect;
        cuts++;
        Test_Check(node->fit == MWUI_FIT_CONTAIN && node->rgb != 0, "a cut keeps the proportion of its shape and has a colour of the steel");
        Test_Check(row && at.x0 >= row->rect.x0 && at.x1 <= row->rect.x1 && at.y0 >= row->rect.y0 && at.y1 <= row->rect.y1, "and lies in its slot");
    }
    Test_Check(cuts == 1, "a weapon is cut into the steel once, with no copy beside it for an edge");
}

/** Counts the boxes of a colour in a slot of the first corner. */
static int lights_of(int slot, uint32_t rgb) {
    const MwuiBox *row = box_of(UI_SelectEquipRow(0, slot));
    int count = 0;
    for (int i = 0; row && i < s_count; i++) {
        const MwuiRect at = s_boxes[i].rect;
        count += s_boxes[i].node->kind == MWUI_FILL && s_boxes[i].node->rgb == rgb && at.y0 >= row->rect.y0 && at.y1 <= row->rect.y1;
    }
    return count;
}

/** The slots of a rack fill its height one under the other, and an icon stands inside its slot in the proportion of its picture, clear of
 * the light at the foot. */
static void check_slots(void) {
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        for (int slot = 0; slot < RACK_ROWS; slot++) {
            const MwuiCells at = Rack_Slot(corner, slot), icon = Rack_Icon(corner, slot);
            const float foot = slot + 1 < RACK_ROWS ? Rack_Slot(corner, slot + 1).y : Rack_Slot(corner, 0).y + 82.0f;
            Test_Check(near(at.y + at.h, foot, 1e-3f), "a slot ends where the next one starts, the last one at the foot of the rack");
            Test_Check(near(icon.w * 30.0f, icon.h * 78.0f, 1e-2f), "an icon has the proportion of its picture");
            Test_Check(icon.x > at.x && icon.x + icon.w < at.x + at.w && icon.y > at.y && icon.y + icon.h < at.y + at.h - 2.0f,
                       "and is clear of the rim and the light");
        }
    }
    Test_Check(UI_SelectEquipRow(SELECT_CORNERS - 1, UI_SELECT_EQUIP_ROWS - 1) < UI_SELECT_ID_EQUIP_DEFAULT, "the rows share no id with DEFAULT");
}

enum { PLATES = 6 };

/** The plates of each corner, the heights of their pictures in the cartridge and the row the upper and the lower rack start at. */
static const char *const k_plates[SELECT_CORNERS][PLATES] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_RIGHT_UPPER,
                                                             UI_ART_PLATES_LEFT_LOWER, UI_ART_PLATES_RIGHT_LOWER};
static const float k_plate_high[2][PLATES] = {{14, 13, 13, 14, 14, 14}, {14, 15, 12, 14, 14, 13}};
static const float k_rack_top[2] = {13, 126};

/** A box of the solved page that draws one of the plates of a corner. */
typedef struct DrawnPlate {
    const MwuiBox *box;
    int plate;
} DrawnPlate;

/** Finds the plates of a corner on the solved page, once for all of its pixel rows. */
static int plates_of(int corner, DrawnPlate drawn[BOXES]) {
    int count = 0;
    for (int i = 0; i < s_count; i++) {
        const MwuiNode *node = s_boxes[i].node;
        for (int p = 0; p < PLATES; p++) {
            if (node->kind == MWUI_IMAGE && strcmp(node->text_key, k_plates[corner][p]) == 0) {
                Test_Check(count < BOXES, "the plates of a corner fit");
                drawn[count++] = (DrawnPlate){&s_boxes[i], p};
            }
        }
    }
    return count;
}

/**
 * Samples synthetic plates as they are drawn on one pixel row of a rack. Each picture is as high as the one of the cartridge.
 * @param corner The corner.
 * @param drawn The plates of the corner on the page.
 * @param count How many there are.
 * @param y The middle of the pixel row.
 * @param plate Receives the plate that shows.
 * @param row Receives the row of its picture that shows.
 * @return How many plates lie on the pixel row.
 */
static int sample_cover(int corner, const DrawnPlate *drawn, int count, float y, int *plate, float *row) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        const MwuiNode *node = drawn[i].box->node;
        const MwuiRect at = drawn[i].box->rect;
        if (y < at.y0 || y >= at.y1) {
            continue;
        }
        const float from = node->part.w > 0.0f ? node->part.y : 0.0f;
        const float high = node->part.w > 0.0f ? node->part.h : k_plate_high[corner / 2][drawn[i].plate];
        *plate = drawn[i].plate;
        *row = from + (y - at.y0) / (at.y1 - at.y0) * high;
        found++;
    }
    return found;
}

/**
 * The covered rack of a free seat is the cartridge's column of plates: its top edge shows at the top alone, and every pixel row
 * shows the row of that column that lies there. A plate drawn twice or stretched draws a line across the rack.
 */
static void check_covers(void) {
    for (int i = 0; i < 2 * WINDOWS; i++) {
        /* from 1920 by 1080, with every seat free and then with two players */
        const float *window = k_windows[(i + 3) % WINDOWS];
        const int players = i < WINDOWS ? 2 : 0;
        seat_players(players, 0, 0);
        solve(window);
        const float cell = fminf(window[0] / 284.0f, window[1] / 222.0f), page = 0.5f * (window[1] - 222.0f * cell);
        for (int corner = players; corner < SELECT_CORNERS; corner++) {
            const float top = page + k_rack_top[corner / 2] * cell, foot = top + 82.0f * cell;
            bool astray = false;
            DrawnPlate drawn[BOXES];
            const int plates = plates_of(corner, drawn);
            for (int y = (int)floorf(top + 0.5f); y < (int)floorf(foot + 0.5f); y++) {
                int plate = 0;
                float row = 0.0f;
                Test_Check(sample_cover(corner, drawn, plates, (float)y + 0.5f, &plate, &row) == 1, "one plate covers each pixel row of a free rack");
                const bool edge_again = plate == 0 && row < 1.0f && (float)y > top + 1.5f * cell;
                float column = row;
                for (int p = 0; p < plate; p++) {
                    column += k_plate_high[corner / 2][p];
                }
                const float want = ((float)y + 0.5f - top) / cell;
                if (edge_again || !near(column, want, 1.0f / cell)) {
                    (void)fprintf(stderr, "%gx%g corner %d pixel row %d: plate %d row %.2f, column row %.2f, want %.2f\n",
                                  (double)window[0], (double)window[1], corner, y, plate, (double)row, (double)column, (double)want);
                }
                Test_Check(!edge_again, "the top edge of a rack shows at its top alone");
                astray = astray || !near(column, want, 1.0f / cell);
            }
            Test_Check(!astray, "each plate stands at its own rows of the cartridge");
        }
    }
}

/** Every weapon is cut into its tile, whoever brings it. A badge of no weapon leaves the steel whole. */
static void check_icons(void) {
    static const float window[2] = {1920, 1080};
    for (int i = 0; i < GUNS + ARMS; i++) {
        const int badge = i < GUNS ? k_guns[i] : Pack_ArsenalPictureOf(PACK_WEAPON_FIRST + i - GUNS, PACK_PICTURE_ICON);
        char key[WEAPON_ICON_KEY];
        Test_Check(WeaponIcon_Key(badge, key), "a weapon has a picture");
        const bool swung = badge == WEAPON_ICON_WARHAMMER || (i >= GUNS && i < GUNS + ARMS - 1);
        const int column = swung ? UI_SELECT_EQUIP_MELEE : 2;
        seat_players(1, 0, column);
        for (int other = 0; other < UI_SELECT_EQUIP_COLUMNS; other++) {
            s_game.loadout[0].badge[other] = other == column ? badge : -1;
        }
        solve(window);
        check_cut(key, column);
        check_cut(UI_ART_INK_OK, UI_SELECT_EQUIP_COLUMNS);
        Test_Check(lights_of(column, STEEL_AMBER) == swung, "the light under a melee weapon is amber");
    }
    Test_Check(UI_SELECT_EQUIP_MELEE == 0 && box_of(UI_SelectEquipRow(0, 0))->rect.y0 < box_of(UI_SelectEquipRow(0, 1))->rect.y0,
               "the melee weapon stands over the guns");
    seat_players(1, 0, 0);
    s_game.loadout[0].badge[2] = 1;
    solve(window);
    Test_Check(box_of(UI_SelectEquipRow(0, 2)) != nullptr, "a badge of no weapon closes no page");
}

/** The slot under the cursor of the player whose turn it is has the highlight, and no other slot has one. No line in the colour of a player
 * goes round a tile. */
static void check_highlight(void) {
    static const float window[2] = {1920, 1080};
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        seat_players(SELECT_CORNERS, 1, column);
        solve(window);
        for (int corner = 0; corner < SELECT_CORNERS; corner++) {
            for (int slot = 0; slot < UI_SELECT_EQUIP_ROWS; slot++) {
                const MwuiBox *row = box_of(UI_SelectEquipRow(corner, slot));
                const MwuiBar want = corner == 1 && slot == column ? MWUI_BAR_STANDS : MWUI_BAR_NONE;
                Test_Check(row == nullptr || row->node->bar == want, "the slot under the cursor alone has the yellow background");
            }
        }
        int lines = 0;
        for (int i = 0; i < s_count; i++) {
            const MwuiNode *node = s_boxes[i].node;
            lines += node->kind == MWUI_FILL && node->rgb == Rack_CornerOf(1).colour && (node->cells.w < 1.0f || node->cells.h < 1.0f);
        }
        Test_Check(lines == 0, "and no line goes round it");
    }
}

/** The keycap of each strap has its middle on that of the round socket: 69.5 cells from the left edge of the page, as far from the right
 * one, and 111.5 down. The words end short of it. */
static void check_sockets(void) {
    static constexpr float ACROSS = 69.5f, DOWN = 111.5f;
    for (int side = 0; side < 2; side++) {
        static const ConsoleStrap strap = {.text = "DEFAULT", .button = PAGE_STRAP_CAP_KEY, .id = UI_SELECT_ID_EQUIP_DEFAULT, .beside = true};
        ConsoleStrapPage page;
        (void)ConsoleStrap_Build(&strap, side == 0 ? CONSOLE_SIDE_LEFT : CONSOLE_SIDE_RIGHT, &page);
        const MwuiNode *nodes = page.node;
        const MwuiCells words = nodes[0].cells, cap = nodes[1].cells, button = nodes[2].cells;
        const float middle = side == 0 ? ACROSS : (float)MWUI_PAGE_COLUMNS - ACROSS;
        Test_Check(near(cap.x + 0.5f * cap.w, middle, 1e-3f) && near(cap.y + 0.5f * cap.h, DOWN, 1e-3f), "a keycap stands in the middle of its socket");
        Test_Check(near(words.y + 0.5f * words.h, DOWN, 1e-3f), "at the height of the words");
        Test_Check(side == 0 ? words.x + words.w <= cap.x : words.x >= cap.x + cap.w, "which end short of it");
        Test_Check(button.x <= fminf(words.x, cap.x) && button.x + button.w >= fmaxf(words.x + words.w, cap.x + cap.w), "and a press on either counts");
    }
}

/** Racks of one to twelve slots on either side: every icon has a wire that starts at it, whose pieces meet and that ends at one point. */
static void check_any_slots(void) {
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        const MwuiCells top = Rack_Slot(corner, 0), foot = Rack_Slot(corner, RACK_ROWS - 1);
        const bool right = corner % 2 != 0;
        float end_x = NAN;
        for (int slots = 1; slots <= 12; slots++) {
            const float high = (foot.y + foot.h - top.y) / (float)slots;
            for (int slot = 0; slot < slots; slot++) {
                MwuiNode out[WIRE_LEAD_NODES];
                const MwuiCells icon = {top.x, top.y + (float)slot * high, top.w, high};
                const int count = WeaponSelect_Wire(corner, icon, 1.0f, out);
                Test_Check(count >= 1 && count <= WIRE_LEAD_NODES, "a wire is one piece or two");
                const MwuiCells start = out[0].cells, end = out[count - 1].cells;
                Test_Check(near(start.y + 0.5f * start.h, icon.y + 0.5f * icon.h, 1e-3f), "it starts at the middle of its icon");
                Test_Check(near(right ? start.x + start.w : start.x, right ? top.x : top.x + top.w, 1e-3f), "on the edge of the rack");
                Test_Check(count == 1 || near(right ? start.x : start.x + start.w, right ? end.x + end.w : end.x, 1e-3f), "its pieces meet");
                const float at = right ? end.x : end.x + end.w;
                Test_Check(isnan(end_x) || near(at, end_x, 1e-3f), "and every icon of a corner leads to one dot");
                end_x = at;
            }
        }
    }
}

/** The boxes of the slots of a corner on the standard page, which every rack keeps. */
static void read_slots(int corner, const float window[2], MwuiRect slots[UI_SELECT_EQUIP_ROWS]) {
    seat_players(SELECT_CORNERS, corner, 0);
    solve(window);
    for (int slot = 0; slot < UI_SELECT_EQUIP_ROWS; slot++) {
        const MwuiBox *row = box_of(UI_SelectEquipRow(corner, slot));
        Test_Check(row != nullptr, "a full rack has every row");
        slots[slot] = row->rect;
    }
}

/** Tells whether the row of a column stands exactly in a slot. */
static bool stands_in(int corner, int column, const MwuiRect *slot) {
    const MwuiBox *row = box_of(UI_SelectEquipRow(corner, column));
    return row && row->rect.x0 == slot->x0 && row->rect.y0 == slot->y0 && row->rect.x1 == slot->x1 && row->rect.y1 == slot->y1;
}

/** Walks a rack from its top row down to OK and back up. The columns are what it has to visit, in order, and OK follows them. */
static void check_walk(int corner, const int *columns, int count) {
    const int ok = UI_SelectEquipRow(corner, UI_SELECT_EQUIP_COLUMNS);
    for (int i = 0; i <= count; i++) {
        const int at = i < count ? UI_SelectEquipRow(corner, columns[i]) : ok;
        const int over = i > 0 ? UI_SelectEquipRow(corner, columns[i - 1]) : at;
        const int under = i + 1 < count ? UI_SelectEquipRow(corner, columns[i + 1]) : ok;
        Test_Check(mwui_focus_step(s_boxes, s_count, at, MWUI_DIR_DOWN) == under, "down goes to the next weapon and then to OK");
        Test_Check(mwui_focus_step(s_boxes, s_count, at, MWUI_DIR_UP) == over, "up goes back the same way");
    }
}

/**
 * Checks one packed rack: its columns stand from the top slot down in order, no other column has a row, OK keeps the foot, and the wire
 * of each column leaves the slot it stands in.
 * @param corner The corner.
 * @param owned One bit for each column with a weapon.
 * @param spare One bit for each empty column an owned weapon could fill.
 */
static void check_packed_rack(int corner, unsigned owned, unsigned spare) {
    const float *window = k_windows[(owned + (unsigned)corner) % WINDOWS];
    MwuiRect slots[UI_SELECT_EQUIP_ROWS];
    int columns[UI_SELECT_EQUIP_COLUMNS], count = 0;
    read_slots(corner, window, slots);
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        if ((owned >> (unsigned)column & 1U) != 0) {
            columns[count++] = column;
        }
    }
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        if (((spare & ~owned) >> (unsigned)column & 1U) != 0) {
            columns[count++] = column;
        }
    }
    UI_SelectLoadout *loadout = &s_game.loadout[corner];
    loadout->packed = true;
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        loadout->badge[column] = (owned >> (unsigned)column & 1U) != 0 ? loadout->badge[column] : -1;
        loadout->spare[column] = (spare >> (unsigned)column & 1U) != 0;
    }
    for (int place = 0; place < count; place++) {
        loadout->column = columns[place];
        solve(window);
        Test_Check(s_page.seat_focus(s_page.state, corner) == UI_SelectEquipRow(corner, columns[place]), "the cursor is on the row of its column");
        check_wire(corner, columns[place], window);
        for (int i = 0; i < count; i++) {
            Test_Check(stands_in(corner, columns[i], &slots[i]), "the weapons fill the slots from the top one down with no gap");
        }
    }
    loadout->column = UI_SELECT_EQUIP_COLUMNS;
    solve(window);
    const MwuiBox *pieces[WIRE_LEAD_NODES];
    Test_Check(stands_in(corner, UI_SELECT_EQUIP_COLUMNS, &slots[UI_SELECT_EQUIP_COLUMNS]) && wire_of(pieces) == 0, "OK keeps its slot and has no wire");
    int rows = 0;
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        rows += box_of(UI_SelectEquipRow(corner, column)) != nullptr;
    }
    Test_Check(rows == count, "an empty column no weapon can fill has no row");
    check_walk(corner, columns, count);
}

/** A packed rack of every set of weapons, the corners taking them in turn, with no spare column, with one and with all of them. */
static void check_packed(void) {
    static constexpr unsigned COLUMNS = UI_SELECT_EQUIP_COLUMNS;
    static const float window[2] = {1920, 1080};
    for (unsigned owned = 0; owned < 1U << COLUMNS; owned++) {
        const unsigned spares[] = {0, 1U << owned % COLUMNS, (1U << COLUMNS) - 1U};
        check_packed_rack((int)((owned + owned / SELECT_CORNERS) % SELECT_CORNERS), owned, spares[owned % 3]);
    }

    /* The Boomerang alone, whose own column is the fourth one: its tile and its light are in the top slot. */
    char key[WEAPON_ICON_KEY];
    MwuiRect slots[UI_SELECT_EQUIP_ROWS];
    Test_Check(WeaponIcon_Key(179, key), "the Boomerang has a picture");
    read_slots(0, window, slots);
    seat_players(1, 0, 3);
    s_game.loadout[0].packed = true;
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        s_game.loadout[0].badge[column] = column == 3 ? 179 : -1;
    }
    solve(window);
    check_cut(key, 3);
    Test_Check(stands_in(0, 3, &slots[0]) && lights_of(3, 0x74B84E) == 1, "one weapon is cut into the top slot over the light of its column");

    /* The same weapon on a rack that is not packed. */
    s_game.loadout[0].packed = false;
    solve(window);
    check_cut(key, 3);
    static const int every[UI_SELECT_EQUIP_COLUMNS] = {0, 1, 2, 3, 4, 5};
    for (int slot = 0; slot < UI_SELECT_EQUIP_ROWS; slot++) {
        Test_Check(stands_in(0, slot, &slots[slot]), "a standard rack keeps every column in its own slot");
    }
    check_wire(0, 3, window);
    check_walk(0, every, UI_SELECT_EQUIP_COLUMNS);
}

/** Where the cursors stand and whose rack each input turns. */
static void check_focus(void) {
    static const float window[2] = {1920, 1080};
    seat_players(3, 1, 2);
    solve(window);
    Test_Check(s_focus == UI_SelectEquipRow(0, 2) && s_page.seat_focus(s_page.state, 0) == s_focus, "a player who is done keeps the cursor");
    Test_Check(s_page.seat_focus(s_page.state, 1) == UI_SelectEquipRow(1, 2), "the one whose turn it is has one");
    Test_Check(s_page.seat_focus(s_page.state, 2) == UI_SELECT_ID_NONE && s_page.seat_focus(s_page.state, 3) == UI_SELECT_ID_NONE &&
                   s_page.seat_focus(s_page.state, -1) == UI_SELECT_ID_NONE,
               "one who waits, a free seat and no seat have none");
    Test_Check(s_page.seat_driven(s_page.state, 2) == 2, "each turns the own rack");
    Test_Check(box_of(UI_SelectEquipRow(1, 0)) && !box_of(UI_SelectEquipRow(0, 0)) && !box_of(UI_SelectEquipRow(2, 0)), "and only the rack of the turn has rows");
    Test_Check(box_of(UI_SELECT_ID_EQUIP_DEFAULT) && box_of(UI_SELECT_ID_EQUIP_DEFAULT + 1), "both straps have their DEFAULT");

    seat_players(1, 0, UI_SELECT_EQUIP_COLUMNS);
    solve(window);
    const MwuiBox *pieces[WIRE_LEAD_NODES];
    Test_Check(s_focus == UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS) && wire_of(pieces) == 0 && !box_of(UI_SELECT_ID_EQUIP_ITEM_VIEW), "OK has no item and no wire");
    Test_Check(s_page.seat_driven(s_page.state, 3) == 0, "every pad is that of the one person");

    seat_players(2, 1, 0);
    s_game.second_is_bot = true;
    solve(window);
    Test_Check(s_page.seat_driven(s_page.state, 0) == UI_SELECT_SECOND && s_focus == UI_SelectEquipRow(1, 0), "the first player chooses for a bot next");

    seat_players(1, 0, 0);
    s_game.loadout[0].fixed = true;
    solve(window);
    Test_Check(s_focus == UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS) && !box_of(UI_SelectEquipRow(0, 0)) && wire_of(pieces) == 0 &&
                   box_of(UI_SELECT_ID_EQUIP_ITEM_VIEW) && !box_of(UI_SELECT_ID_EQUIP_ITEM_TURN),
               "a fixed kit shows its weapon and offers OK alone");
}

/** OK of the first player of a Trial hands the turn to the second one, a person or a bot, who starts on the first slot, and in turn to
 * any slot of any corner. The renderer draws every wire of it, or the page would lose its words. */
static void check_turn_passes(void) {
    static const float window[2] = {1920, 1080};
    const MwuiBox *pieces[WIRE_LEAD_NODES];
    for (int bot = 0; bot < 2; bot++) {
        seat_players(2, 0, 0);
        s_game.second_is_bot = bot != 0;
        solve(window);
        Test_Check(box_of(UI_SELECT_ID_EQUIP_ITEM_VIEW) && wire_of(pieces) > 0, "the first player has the turn");
        s_game.loadout[0].choosing = false;
        solve(window);
        Test_Check(box_of(UI_SELECT_ID_EQUIP_ITEM_VIEW + UI_SELECT_SECOND) && wire_of(pieces) > 0, "OK hands it to the second one");
        for (int i = 0; i < s_count; i++) {
            Test_Check(WireArt_Draws(s_boxes[i].node), "the renderer draws the page after OK");
        }
    }
    for (int i = 0; i < SELECT_CORNERS * UI_SELECT_EQUIP_COLUMNS; i++) {
        seat_players(SELECT_CORNERS, i / UI_SELECT_EQUIP_COLUMNS, i % UI_SELECT_EQUIP_COLUMNS);
        solve(window);
        for (int box = 0; box < s_count; box++) {
            Test_Check(WireArt_Draws(s_boxes[box].node), "the renderer draws the wire of every slot");
        }
    }
}

/** The words of the page, and the ids of its 3D boxes. */
static void check_words_and_ids(void) {
    seat_players(2, 0, 1);
    s_state = s_game;
    Test_Check(s_page.text(s_page.state, "select.default") == nullptr && strcmp(s_page.text(s_page.state, "select.item.1"), "SHOTGUN") == 0 &&
                   strcmp(s_page.text(s_page.state, "select.free"), "FREE") == 0 && strcmp(s_page.text(s_page.state, PAGE_STRAP_CAP_KEY), "[A]") == 0,
               "every node has its words");
    static const char *const strangers[] = {"select.item.", "select.item.4", "select.item.11", "select.named", ""};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        Test_Check(s_page.text(s_page.state, strangers[i]) == nullptr, "a key of no node has none");
    }
    memset(s_state.loadout[0].item, 'A', sizeof s_state.loadout[0].item);
    Test_Check(s_page.text(s_page.state, "select.item.0") == nullptr && s_page.text(s_page.state, nullptr) == nullptr, "nor has a name with no end");
    BayView view;
    Test_Check(!WeaponSelect_View(UI_SELECT_ID_EQUIP_VIEW - 1, &view) && !WeaponSelect_View(UI_SELECT_ID_EQUIP_VIEW + SELECT_CORNERS, &view) &&
                   !WeaponSelect_View(UI_SELECT_ID_EQUIP_ITEM_VIEW + SELECT_CORNERS, &view),
               "an id beside the boxes is none of them");
    MwuiRect picture;
    Test_Check(UI_SelectItemPicture(1920.0f, 1080.0f, &picture) == MOTECH_OK && near(picture.x1 - picture.x0, 1440.0f, 1.0f) &&
                   near(picture.y1 - picture.y0, 1080.0f, 1.0f) && near(picture.x0 + picture.x1, 1920.0f, 1.0f),
               "the camera of the items has a 4:3 picture in the middle");
}

/**
 * The steel is whole up to the edge of every bay and none of it lies over the 3D, for the bays of weapon select, those of character select
 * and every width a slide between the two passes, in every shape of window. The shapes share the widths out between them, two each.
 */
static void check_bay_edges(void) {
    static SteelPictures pictures;
    static const int widths[] = {BAY_WIDTH_CLASSIC, 120, 150, 185, BAY_WIDTH_WIDE};
    enum { WIDTHS = sizeof widths / sizeof widths[0] };
    steel_edge_load(&pictures);
    for (size_t i = 0; i < (size_t)WINDOWS * WIDTHS; i++) {
        const size_t turn = (i / WINDOWS + WIDTHS - i % WINDOWS % WIDTHS) % WIDTHS;
        if (turn != 0 && turn != 2) {
            continue;
        }
        const float *window = k_windows[i % WINDOWS];
        const float cell = fminf(window[0] / 284.0f, window[1] / 222.0f);
        const RackFit fit = {.percent = widths[i / WINDOWS], .gives = bay_motion_gives(widths[i / WINDOWS])};
        MwuiNode pages[2];
        Rack_Consoles(fit, pages);
        const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_rack_page, MWUI_CHILDREN(pages)};
        s_count = mwui_layout(&root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, window[0], window[1]}, 1.0f, s_boxes, BOXES);
        Test_Check(s_count > 0, "the steel solves");
        for (int seat = 0; seat < SELECT_CORNERS; seat++) {
            const RackCorner corner = Rack_CornerOf(seat);
            const BayView bay = Rack_Bay(seat, fit);
            /* the last column of a right bay and the last row of a lower one lie under the steel */
            BayView hole = bay;
            hole.cells.w -= corner.right ? 1.0f : 0.0f;
            hole.cells.h -= corner.lower ? 1.0f : 0.0f;
            MwuiRect drawn, open;
            Test_Check(BayView_Box(&bay, window[0], window[1], &drawn) == MOTECH_OK && BayView_Box(&hole, window[0], window[1], &open) == MOTECH_OK,
                       "a bay has its box");
            Test_Check(drawn.x0 <= open.x0 && drawn.y0 <= open.y0 && drawn.x1 >= open.x1 && drawn.y1 >= open.y1, "the 3D fills the hole");
            steel_edge_check(&pictures, s_boxes, s_count, open, cell);
        }
    }
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    WeaponSelect_Register();
    Test_Check(s_page.owner == UI_SELECT_OWNER_EQUIPMENT && s_page.build && s_page.state == &s_state, "the page registers itself");
    check_layout();
    check_slots();
    check_covers();
    check_icons();
    check_highlight();
    check_sockets();
    check_any_slots();
    check_packed();
    check_focus();
    check_turn_passes();
    check_words_and_ids();
    check_bay_edges();
    return 0;
}
