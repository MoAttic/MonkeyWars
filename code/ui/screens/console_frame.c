/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console around an options page. See console_frame.h.
 */
#include "ui/screens/console_frame.h"
#include "ui/portrait_key.h"

#include <stdio.h>

#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/seat_badge.h"
#include "ui/screens/seat_colours.h"
#include "qcommon/com_format.h"

/** The slots of a rack, and the pages that can wear the console: every options page and every player page. */
enum { RACK_SLOTS = 6, WRAPPED_PAGES = 32, BAY_NODES = 2 * CONSOLE_FIGHTER_NODES, ROOT_PAGES = CONSOLE_FRAME_PAGES + 3 };

/** One page on the glass. A page that closes and the one that follows it are drawn at once, so each keeps its own nodes. */
typedef struct WrappedPage {
    const MwuiNode *page; /* the panel, nullptr for a free slot */
    MwuiNode rows;        /* the rows of the panel in a plain column */
    MwuiNode column[3];   /* the rows between two spacers, which centre them on the glass */
    MwuiNode glass;
    ConsoleStrapPage strap;
    MwuiNode bays[BAY_NODES];
    MwuiNode pages[ROOT_PAGES];
    MwuiNode root;
} WrappedPage;

static ConsoleFrame s_frame;
static WrappedPage s_wrapped[WRAPPED_PAGES];
/** The image keys of the archive pictures the bays show, by record, and those of the pack weapons in the slots of both racks. */
static char s_keys[256][8];
static char s_arms_keys[2][RACK_SLOTS][16];
/** The glass of the page and the steel around it. */
static const MwuiNode k_glass[] = {PAGE_SETUP_GLASS};
/** The narrow bar. */
static const MwuiNode k_bar = PAGE_CONSOLE_BAR;
/** The room of the rows: the glass less the gold of its edges. */
static const MwuiCells k_rows_room = {99, 22, 166, 176};

/**
 * Names the picture of an archive record.
 * @param record The record.
 * @return The image key, or nullptr for a number that is no record.
 */
static const char *record_key(int record) {
    if (record < 0 || record >= (int)(sizeof s_keys / sizeof s_keys[0])) {
        return nullptr;
    }
    Com_Text(s_keys[record], sizeof s_keys[record], "%04d", record);
    return s_keys[record];
}

/**
 * Builds a stretched picture.
 * @param key The image key.
 * @param cells Its box.
 * @return The node.
 */
static MwuiNode picture(const char *key, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .cells = cells};
}

/**
 * Builds a picture of the rack, which stands at the inner edge of its bay.
 * @param key The image key.
 * @param cells Its box at 4:3.
 * @return The node.
 */
static MwuiNode rack_picture(const char *key, MwuiCells cells) {
    MwuiNode node = picture(key, cells);
    node.grow.x = 1.0f;
    return node;
}

/** Ends a layer of the glass so many cells further to the left. */
static MwuiNode ends_before(MwuiNode layer, float cells) {
    if (layer.hold == MWUI_HOLD_SPAN) {
        layer.cells.w -= cells;
    } else if (layer.hold == MWUI_HOLD_RIGHT) {
        layer.cells.x -= cells;
    }
    return layer;
}

void ConsoleFrame_Console(ConsoleClose close, MwuiNode pages[CONSOLE_FRAME_PAGES]) {
    enum { GLASS_LAYERS = sizeof k_glass / sizeof k_glass[0], SIDE_NODES = CONSOLE_STEEL_NODES + CONSOLE_REST_NODES };
    static MwuiNode s_glass[CONSOLE_CLOSES][GLASS_LAYERS], s_sides[CONSOLE_CLOSES][SIDE_NODES];
    MwuiNode *const glass = s_glass[close], *const sides = s_sides[close];
    static const MwuiCells bay = CONSOLE_BAY_FIGHTER;
    int count = ConsoleSteel_Build(CONSOLE_SIDE_LEFT, bay.x + bay.w, 1.0f, sides);
    const MwuiNode *const end = &sides[count];
    if (close == CONSOLE_CLOSE_DRAWER) {
        ConsoleSteel_Rest(&sides[count]);
        count += CONSOLE_REST_NODES;
    } else {
        sides[count++] = k_bar;
    }
    for (int i = 0; i < GLASS_LAYERS; i++) { /* the glass runs as far under the edge of a drawer as under the bar */
        glass[i] = ends_before(PageGlassGives(k_glass[i], 1.0f, 0.0f), k_bar.cells.x - end->cells.x);
    }
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, .children = glass, .child_count = GLASS_LAYERS};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .children = sides, .child_count = count};
}

MwuiNode ConsoleFrame_Bay(int id, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_VIEWPORT, .id = id, .window = 1, .grow = PAGE_BAY_GROWS, .cells = cells};
}

int ConsoleFrame_BayParts(MwuiNode *out, int count, const MwuiNode *parts, int part_count) {
    for (int i = 0; i < part_count; i++) {
        out[count] = parts[i];
        out[count++].grow = (MwuiGrow)PAGE_BAY_GROWS;
    }
    return count;
}

int ConsoleFrame_Rack(MwuiNode *out, int count, bool lower, const int *badge, int badges) {
    static const char *const plates[2][RACK_SLOTS] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_LEFT_LOWER};
    static const float edges[2][RACK_SLOTS + 1] = {{13, 27, 40, 53, 67, 81, 95}, {126, 139, 153, 166, 180, 194, 208}};
    const float *edge = edges[lower];

    const MwuiCells rack = lower ? (MwuiCells){52, 126, 33, 81} : (MwuiCells){52, 13, 33, 83};
    out[count++] = rack_picture(lower ? UI_ART_RACK_LEFT_LOWER : UI_ART_RACK_LEFT_UPPER, rack);
    for (int slot = 0; slot < RACK_SLOTS; slot++) {
        const bool item = slot < badges && slot < CONSOLE_FRAME_BADGES;
        const char *key = item ? record_key(badge[slot]) : nullptr;
        if (item && badge[slot] >= PACK_PICTURE_FIRST && badge[slot] <= PACK_PICTURE_LAST) {
            UI_BadgeKey(badge[slot], s_arms_keys[lower][slot]);
            key = s_arms_keys[lower][slot];
        }
        out[count++] = item ? rack_picture(key, (MwuiCells){57, edge[slot] + 2, 26, 10})
                            : rack_picture(plates[lower][slot], (MwuiCells){52, edge[slot], 33, edge[slot + 1] - edge[slot]});
    }
    return count;
}

int ConsoleFrame_Fighter(MwuiNode *out, int count, const ConsoleFighter *fighter) {
    static const MwuiCells racked[2] = {CONSOLE_BAY_FIGHTER, CONSOLE_BAY_SECOND}, wide[2] = {CONSOLE_BAY_WIDE, CONSOLE_BAY_WIDE_SECOND};
    const int player = fighter->lower ? 1 : 0;
    if (!fighter->wide) {
        out[count++] = ConsoleFrame_Bay(fighter->id, racked[player]);
        return ConsoleFrame_Rack(out, count, fighter->lower, fighter->loadout->badge, fighter->loadout->badges);
    }
    static_assert(1 + SEAT_BADGE_NODES <= CONSOLE_FIGHTER_NODES, "a fighter with no rack has room for its number");
    out[count] = ConsoleFrame_Bay(fighter->id, wide[player]);
    out[count++].grow = (MwuiGrow){0}; /* it has all of the window in every shape of the page */
    SeatBadge_Build(wide[player], false, Seat_Colour((uint32_t)player), player + 1, &out[count]);
    return count + SEAT_BADGE_NODES;
}

/**
 * Builds the two bays: the turning fighter above, and below it the window on the arena or the second fighter.
 * @param out Receives the nodes.
 * @return How many there are.
 */
static int build_bays(MwuiNode out[BAY_NODES]) {
    int count = ConsoleFrame_Fighter(out, 0, &(ConsoleFighter){.wide = s_frame.wide, .loadout = &s_frame.loadout[0]});
    if (s_frame.fighters == 1) {
        out[count++] = ConsoleFrame_Bay(0, (MwuiCells)CONSOLE_BAY_ARENA);
        return count;
    }
    return ConsoleFrame_Fighter(out, count, &(ConsoleFighter){.lower = true, .wide = s_frame.wide, .loadout = &s_frame.loadout[1]});
}

void ConsoleFrame_Set(const ConsoleFrame *frame) {
    s_frame = frame ? *frame : (ConsoleFrame){0};
}

const ConsoleFrame *ConsoleFrame_Get(void) {
    return &s_frame;
}

const MwuiNode *ConsoleFrame_Wrap(const MwuiNode *page) {
    if (!page || !s_frame.up) {
        return page;
    }
    if (s_frame.fighters < 1 || s_frame.fighters > CONSOLE_FRAME_FIGHTERS) {
        (void)fprintf(stderr, "console frame: no bays for %d fighters\n", s_frame.fighters);
        return nullptr;
    }
    WrappedPage *wrapped = nullptr;
    for (int i = 0; i < WRAPPED_PAGES && !wrapped; i++) {
        if (!s_wrapped[i].page || s_wrapped[i].page == page) {
            wrapped = &s_wrapped[i];
        }
    }
    if (!wrapped) {
        (void)fprintf(stderr, "console frame: more than %d pages\n", WRAPPED_PAGES);
        return nullptr;
    }
    wrapped->page = page;
    wrapped->rows = (MwuiNode){.kind = MWUI_VBOX, .children = page->children, .child_count = page->child_count,
                                .compact = page->compact};
    wrapped->column[0] = (MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f};
    wrapped->column[1] = wrapped->rows;
    wrapped->column[2] = wrapped->column[0];
    wrapped->glass = (MwuiNode){.kind = MWUI_VBOX, MWUI_CHILDREN(wrapped->column), .grow = PAGE_MIDDLE_GROWS,
                                .cells = k_rows_room};
    ConsoleFrame_Console(CONSOLE_CLOSE_BAR, wrapped->pages);
    wrapped->pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = wrapped->bays,
                                   .child_count = build_bays(wrapped->bays)};
    wrapped->pages[3] = (MwuiNode){.kind = MWUI_PAGE, .children = &wrapped->glass, .child_count = 1};
    wrapped->pages[4] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_LEFT, &wrapped->strap);
    wrapped->root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(wrapped->pages));
    wrapped->root.square = PageConsoleWiden(s_frame.narrow || s_frame.fighters == CONSOLE_FRAME_FIGHTERS);
    return &wrapped->root;
}
