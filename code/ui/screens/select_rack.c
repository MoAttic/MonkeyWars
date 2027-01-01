/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel the select pages share. See select_rack.h.
 */
#include "ui/screens/select_rack.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/seat_colours.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* ---- a page that is filled one node at a time ------------------------------------------------------------------- */

void Sheet_Put(Sheet *sheet, const BayView *at, MwuiNode node) {
    if (at) {
        node.hold = at->hold;
        node.grow = at->grow;
    }
    if (sheet->count >= 0 && sheet->count < SHEET_NODES) {
        sheet->node[sheet->count] = node;
    }
    sheet->count++;
}

void Sheet_Fill(Sheet *sheet, const BayView *at, MwuiCells cells, uint32_t rgb) {
    Sheet_Put(sheet, at, (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = SHEET_SOLID, .cells = cells});
}

MwuiNode Sheet_Image(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells};
}

MwuiNode Sheet_Digits(int fighter, MwuiCells cells) {
    /* The bold font is 24 texels high, so the number is about seven cells high. */
    static constexpr float LETTERS = 0.26f;
    static const char *const words[COM_SEAT_MAX] = {"=1", "=2",  "=3",  "=4",  "=5",  "=6",  "=7",  "=8",
                                                    "=9", "=10", "=11", "=12", "=13", "=14", "=15", "=16"};
    const bool seated = fighter >= 1 && fighter <= COM_SEAT_MAX;
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = seated ? words[fighter - 1] : "=", .bare = 1, .bold = 1, .letters = LETTERS,
                      .align = MWUI_ALIGN_CENTRE, .cells = cells};
}

MwuiNode Sheet_Close(const Sheet *sheet) {
    if (sheet->count > SHEET_NODES) {
        (void)fprintf(stderr, "select: a page of %d nodes is past %d\n", sheet->count, SHEET_NODES);
        return (MwuiNode){.kind = MWUI_GRID}; /* a grid with no columns does not solve */
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = sheet->node, .child_count = sheet->count};
}

/* ---- the width of the bays -------------------------------------------------------------------------------------- */

/** The bays of the menu that shows them now. */
static BayMotion s_bays;

void Rack_Take(int owner, int percent) {
    if (!UI_SceneKeepsDoors(UI_LAYER_MENU, PAGE_CHROME_RACKS)) {
        /* Bays that kept the width of an earlier menu would come in with the doors and slide only once those have shut. */
        bay_motion_aim(&s_bays, owner, percent, BAY_SNAP);
        return;
    }
    /* a menu as wide as the one before keeps its pillars still and only the picture changes */
    const bool still = percent == bay_motion_width(&s_bays);
    bay_motion_aim(&s_bays, owner, percent, still ? BAY_CROSSFADE : BAY_DOOR_SLIDE);
}

RackFit Rack_Fit(void) {
    const int percent = bay_motion_width(&s_bays);
    return (RackFit){.percent = percent, .gives = bay_motion_gives(percent)};
}

int Rack_Step(double seconds) {
    const bool shut = UI_ScreenTop(UI_LAYER_MENU) == s_bays.menu && UI_SceneSettled(UI_LAYER_MENU);
    if (!shut || !bay_motion_moves(&s_bays)) {
        return MOTECH_OK; /* the bays move once the doors of their menu have shut */
    }
    return bay_motion_step(&s_bays, seconds) ? UI_ScreenRefresh(s_bays.menu) : MOTECH_OK;
}

/* ---- the corners ------------------------------------------------------------------------------------------------ */

/** The bay of each corner in the cartridge, and the words of a free seat in it. */
static const MwuiCells k_bays[SELECT_CORNERS] = {CONSOLE_BAY_FIGHTER, {232, 15, 35, 79}, CONSOLE_BAY_SECOND, {232, 128, 35, 79}};
static const MwuiCells k_dots[SELECT_CORNERS] = {{26, 47, 21, 12}, {241, 47, 21, 12}, {26, 160, 21, 12}, {242, 160, 21, 12}};

/** The plates the archive has for a rack. */
enum { RACK_PLATES = 6 };
/** The rack of each corner: its picture, its box, the plates that cover it and the rows they start and end at. The plates make one column,
 * each as high as its picture, and the slots share the rows of that column. */
static const struct {
    const char *art;
    MwuiCells cells;
    const char *plate[RACK_PLATES];
    float edge[RACK_PLATES + 1];
} k_racks[SELECT_CORNERS] = {
    {UI_ART_RACK_LEFT_UPPER, {52, 13, 33, 83}, UI_ART_PLATES_LEFT_UPPER, {13, 27, 40, 53, 67, 81, 95}},
    {UI_ART_RACK_RIGHT_UPPER, {199, 13, 33, 83}, UI_ART_PLATES_RIGHT_UPPER, {13, 27, 40, 53, 67, 81, 95}},
    {UI_ART_RACK_LEFT_LOWER, {52, 126, 33, 81}, UI_ART_PLATES_LEFT_LOWER, {126, 140, 155, 167, 181, 195, 208}},
    {UI_ART_RACK_RIGHT_LOWER, {199, 126, 33, 81}, UI_ART_PLATES_RIGHT_LOWER, {126, 140, 155, 167, 181, 195, 208}},
};
/** An icon: its size, the rows over it and its middle from the outer edge of the rack on each side. */
static constexpr float ICON_WIDE = 20.8f, ICON_HIGH = 8.0f, ICON_DOWN = 1.5f, ICON_MIDDLE_LEFT = 18.0f, ICON_MIDDLE_RIGHT = 15.0f;

RackCorner Rack_CornerOf(int seat) {
    const int index = seat % SELECT_CORNERS;
    return (RackCorner){.index = index, .right = index % 2 != 0, .lower = index >= 2, .colour = Seat_Colour((uint32_t)index)};
}

/** Finds what stays at the outer edge of a side. */
static BayView outer_of(bool right) {
    return (BayView){.widen = &k_rack_page, .hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT};
}

BayView Rack_Bay(int seat, RackFit fit) {
    const RackCorner corner = Rack_CornerOf(seat);
    const MwuiCells own = k_bays[corner.index];
    const float width = fit.percent > BAY_WIDTH_CLASSIC ? floorf(own.w * (float)fit.percent / 100.0f + 0.5f) : own.w;
    BayView bay = outer_of(corner.right);
    bay.cells = (MwuiCells){corner.right ? own.x + own.w - width : own.x, own.y, width, own.h};
    bay.grow = (MwuiGrow){.x = corner.right ? -fit.gives : 0.0f, .w = fit.gives};
    return bay;
}

BayView Rack_Inner(int seat, RackFit fit) {
    const bool right = Rack_CornerOf(seat).right;
    BayView inner = outer_of(right);
    inner.grow.x = right ? -fit.gives : fit.gives;
    return inner;
}

MwuiCells Rack_Slot(int seat, int slot) {
    const int corner = Rack_CornerOf(seat).index;
    const MwuiCells rack = k_racks[corner].cells;
    const float top = k_racks[corner].edge[0], high = (k_racks[corner].edge[RACK_PLATES] - top) / (float)RACK_ROWS;
    return (MwuiCells){rack.x, top + (float)slot * high, rack.w, high};
}

MwuiCells Rack_Icon(int seat, int slot) {
    const MwuiCells at = Rack_Slot(seat, slot);
    const float middle = Rack_CornerOf(seat).right ? ICON_MIDDLE_RIGHT : ICON_MIDDLE_LEFT;
    return (MwuiCells){at.x + middle - 0.5f * ICON_WIDE, at.y + ICON_DOWN, ICON_WIDE, ICON_HIGH};
}

/** Finds the part of the rack of a corner its bay leaves free: all of it beside a bay of the cartridge, and none, with no width, under a wide
 * one. */
static MwuiCells uncovered(int corner, RackFit fit) {
    const MwuiCells rack = k_racks[corner].cells, bay = Rack_Bay(corner, fit).cells;
    const bool right = Rack_CornerOf(corner).right;
    const float from = right ? rack.x : fmaxf(bay.x + bay.w, rack.x);
    const float to = right ? fminf(bay.x, rack.x + rack.w) : rack.x + rack.w;
    return (MwuiCells){from, rack.y, fmaxf(to - from, 0.0f), rack.h};
}

void Rack_Put(Sheet *sheet, int seat, RackFit fit, MwuiNode node) {
    const BayView inner = Rack_Inner(seat, fit);
    if (fit.percent > BAY_WIDTH_CLASSIC) {
        node.seen = uncovered(Rack_CornerOf(seat).index, fit);
        if (!(node.seen.w > 0.0f)) {
            return;
        }
    }
    Sheet_Put(sheet, &inner, node);
}

void Rack_Cover(Sheet *sheet, int seat, int slot, RackFit fit) {
    const int corner = Rack_CornerOf(seat).index;
    const MwuiCells at = Rack_Slot(seat, slot);
    const float *edge = k_racks[corner].edge;
    for (int plate = 0; plate < RACK_PLATES; plate++) {
        const float from = fmaxf(at.y, edge[plate]), to = fminf(at.y + at.h, edge[plate + 1]);
        if (to > from) {
            MwuiNode piece = Sheet_Image(k_racks[corner].plate[plate], (MwuiCells){at.x, from, at.w, to - from}, 0);
            piece.part = (MwuiCells){0.0f, from - edge[plate], at.w, to - from};
            Rack_Put(sheet, seat, fit, piece);
        }
    }
}

/* ---- what stands in a bay --------------------------------------------------------------------------------------- */

void Rack_Window(Sheet *sheet, int id, const BayView *bay) {
    const int black = bay_motion_black(&s_bays);
    Sheet_Put(sheet, bay, (MwuiNode){.kind = MWUI_VIEWPORT, .id = id, .window = 1, .cells = bay->cells});
    if (black > 0) {
        Sheet_Put(sheet, bay, (MwuiNode){.kind = MWUI_FILL, .alpha = black, .cells = bay->cells});
    }
}

void Rack_Dark(Sheet *sheet, const BayView *bay) {
    const MwuiCells at = bay->cells;
    const MwuiNode glass[] = {SIDE_WINDOW_GLASS(at.x, at.y, at.w, at.h)};
    for (size_t i = 0; i < sizeof glass / sizeof glass[0]; i++) {
        Sheet_Put(sheet, bay, glass[i]);
    }
}

void Rack_Free(Sheet *sheet, int seat, const BayView *bay) {
    const int corner = Rack_CornerOf(seat).index;
    const MwuiCells whole = k_bays[corner];
    MwuiCells dots = k_dots[corner];
    dots.x += bay->cells.x - whole.x + floorf(0.5f * (bay->cells.w - whole.w));
    BayView middle = *bay;
    middle.grow = (MwuiGrow){.x = bay->grow.x + 0.5f * bay->grow.w};
    Rack_Dark(sheet, bay);
    Sheet_Put(sheet, &middle, (MwuiNode){.kind = MWUI_LABEL, .text_key = "select.free", .bare = 1, .thin = 1,
                                         .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_LEFT, .cells = dots});
}

void Rack_Number(Sheet *sheet, int seat, const BayView *bay, int fighter) {
    /* its side, the widths of its rim and of its bar in cells, and the colour of the rim */
    static constexpr float SIDE = 10.0f, RIM = 0.5f, BAR = 1.5f;
    enum { RIM_RGB = 0x8A919C };
    const RackCorner corner = Rack_CornerOf(seat);
    const float inner = corner.right ? bay->cells.x : bay->cells.x + bay->cells.w - SIDE;
    /* it moves with the wall it stands at */
    BayView wall = *bay;
    wall.grow = (MwuiGrow){.x = corner.right ? bay->grow.x : bay->grow.x + bay->grow.w};
    const MwuiCells plate = {inner + (corner.right ? BAR : RIM), bay->cells.y + RIM, SIDE - RIM - BAR, SIDE - 2.0f * RIM};
    Sheet_Fill(sheet, &wall, (MwuiCells){inner, bay->cells.y, SIDE, SIDE}, RIM_RGB);
    Sheet_Fill(sheet, &wall, plate, RACK_PLATE_RGB);
    Sheet_Fill(sheet, &wall, (MwuiCells){corner.right ? inner : inner + SIDE - BAR, bay->cells.y, BAR, SIDE}, corner.colour);
    Sheet_Put(sheet, &wall, Sheet_Digits(fighter, plate));
}

/* ---- the steel and the glass around them ------------------------------------------------------------------------ */

/**
 * Adds the part of a rack its bay leaves free: the whole rack beside a bay of the cartridge, and less of it while the bay slides over it.
 * @param sheet The sheet.
 * @param corner The corner.
 * @param fit The width of the bays.
 */
static void add_uncovered(Sheet *sheet, int corner, RackFit fit) {
    const MwuiCells rack = k_racks[corner].cells, free = uncovered(corner, fit);
    if (!(free.w > 0.0f)) {
        return;
    }
    const BayView inner = Rack_Inner(corner, fit);
    MwuiNode piece = Sheet_Image(k_racks[corner].art, free, 0);
    piece.part = (MwuiCells){free.x - rack.x, 0, free.w, rack.h};
    Sheet_Put(sheet, &inner, piece);
}

void Rack_Consoles(RackFit fit, MwuiNode pages[2]) {
    static Sheet sides[2];
    for (int side = 0; side < 2; side++) {
        const MwuiCells bay = Rack_Bay(side, fit).cells;
        MwuiNode steel[CONSOLE_STEEL_NODES];
        const int count = ConsoleSteel_Build((ConsoleSide)side, side == CONSOLE_SIDE_RIGHT ? bay.x : bay.x + bay.w, fit.gives, steel);
        sides[side].count = 0;
        for (int i = 0; i < count; i++) {
            Sheet_Put(&sides[side], nullptr, steel[i]);
        }
        add_uncovered(&sides[side], side, fit);
        add_uncovered(&sides[side], side + 2, fit);
        pages[side] = Sheet_Close(&sides[side]);
    }
}

/** Some rows of a glow of the pane. */
#define RACK_GLOW(key, side, bx, by, row, rows) PAGE_WIDE_GLOW(key, side, bx, by, row, rows, RACK_GLASS_TOP, RACK_GLASS_FOOT)

MwuiNode Rack_Glass(RackFit fit) {
    /* As tall as the grid of portraits. The bands of the glows run on into the rows above and under. */
    static const MwuiNode panes[] = {
        PAGE_WIDE_GLASS(RACK_GLASS_LEFT, RACK_GLASS_TOP, RACK_GLASS_RIGHT - RACK_GLASS_LEFT, RACK_GLASS_FOOT - RACK_GLASS_TOP),
        RACK_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 8, 2, 10),
        RACK_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183),
        RACK_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 201, 171, 11),
        RACK_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 8, 2, 10),
        RACK_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 18, 0, 183),
        RACK_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 173, 201, 171, 11),
    };
    enum { PANES = sizeof panes / sizeof panes[0] };
    static MwuiNode layers[PANES];
    for (int i = 0; i < PANES; i++) {
        layers[i] = PageGlassGives(panes[i], fit.gives, fit.gives);
    }
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(layers)};
}

const char *Rack_Text(const char *key) {
    return strcmp(key, "select.free") == 0 ? RomText(ROM_TEXT_FREE_SEAT) : nullptr;
}

int Rack_Register(const UI_ScreenDef *def) {
    char why[96];
    int status = UI_ScreenCheck(def, why, sizeof why);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "select screen %d refused: %s\n", def->owner, why);
        return status;
    }
    status = UI_ScreenRegister(def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "select screen %d not registered: status %d\n", def->owner, status);
    }
    return status;
}
