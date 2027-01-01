/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console around an options page. See console_frame.h.
 */
#include "ui/screens/console_frame.h"

#include <stdio.h>

#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/seat_badge.h"
#include "ui/screens/seat_colours.h"
#include "ui/weapon_icon.h"

/** The slots of a rack, and the pages that can wear the console: every options page and every player page. */
enum { RACK_SLOTS = 6, WRAPPED_PAGES = 32, BAY_NODES = CONSOLE_CREW_NODES + 1, ROOT_PAGES = CONSOLE_FRAME_PAGES + 3 };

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
/** The image keys of the weapons in the slots of the rack. */
static char s_icon_keys[RACK_SLOTS][WEAPON_ICON_KEY];
/** The glass of the page and the steel around it. */
static const MwuiNode k_glass[] = {PAGE_SETUP_GLASS};
/** The narrow bar. */
static const MwuiNode k_bar = PAGE_CONSOLE_BAR;
/** The room of the rows: the glass less the gold of its edges. */
static const MwuiCells k_rows_room = {99, 22, 166, 176};

/**
 * Builds a picture of the rack, stretched over its box, which stands at the inner edge of its bay.
 * @param key The image key.
 * @param cells Its box at 4:3.
 * @return The node.
 */
static MwuiNode rack_picture(const char *key, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .grow = {.x = 1.0f}, .cells = cells};
}

/**
 * Adds the tile of a weapon in a slot of the rack, as weapon select draws it with every weapon in force.
 * @param out The nodes, with room for STEEL_TILE_NODES more.
 * @param count How many nodes it holds.
 * @param slot The slot.
 * @param badge The badge of the weapon.
 * @param cells The box of the tile.
 * @return The new count.
 */
static int add_tile(MwuiNode *out, int count, int slot, int badge, MwuiCells cells) {
    SteelTile tile = SteelTile_OfWeapon(cells);
    tile.shape = WeaponIcon_Key(badge, s_icon_keys[slot]) ? s_icon_keys[slot] : nullptr;
    tile.lit = true;
    const int added = SteelTile_Build(&tile, &out[count]);
    for (int i = 0; i < added; i++) {
        out[count + i].grow.x = 1.0f;
    }
    return count + added;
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

int ConsoleFrame_Rack(MwuiNode *out, int count, const int *badge, int badges) {
    static const char *const plates[RACK_SLOTS] = UI_ART_PLATES_LEFT_UPPER;
    static const float edge[RACK_SLOTS + 1] = {13, 27, 40, 53, 67, 81, 95};

    const float high = edge[RACK_SLOTS] - edge[0];
    out[count] = rack_picture(UI_ART_RACK_LEFT_UPPER, (MwuiCells){52, edge[0], 33, high});
    /* cut, not squeezed: the picture has a dark row more than its plates, which would show as a seam */
    out[count++].part = (MwuiCells){0, 0, 33, high};
    for (int slot = 0; slot < RACK_SLOTS; slot++) {
        const float slot_high = edge[slot + 1] - edge[slot];
        if (slot < badges && slot < CONSOLE_FRAME_BADGES) {
            count = add_tile(out, count, slot, badge[slot],
                             (MwuiCells){52 + 33 - STEEL_WEAPON_WIDE, edge[slot], STEEL_WEAPON_WIDE, slot_high});
        } else {
            out[count++] = rack_picture(plates[slot], (MwuiCells){52, edge[slot], 33, slot_high});
        }
    }
    return count;
}

/** Adds the window on a fighter with no rack. It keeps its width in every shape of the page. */
static void add_plain_bay(MwuiNode *out, int *count, const ConsoleCrew *crew, int player, MwuiCells bay) {
    out[*count] = ConsoleFrame_Bay(crew->id[player], bay);
    out[*count].grow = (MwuiGrow){0};
    out[(*count)++].floats = crew->floats;
}

/** Adds the number of a player over the window. */
static void add_number(MwuiNode *out, int *count, int player, MwuiCells bay) {
    SeatBadge_Build(bay, false, Seat_Colour((uint32_t)player), player + 1, &out[*count]);
    *count += SEAT_BADGE_NODES;
}

int ConsoleFrame_Crew(MwuiNode out[CONSOLE_CREW_NODES], const ConsoleCrew *crew) {
    static const MwuiCells racked = CONSOLE_BAY_FIGHTER, wide = CONSOLE_BAY_WIDE;
    static const MwuiCells shared[CONSOLE_FRAME_FIGHTERS] = {CONSOLE_BAY_SHARED, CONSOLE_BAY_SHARED_SECOND};
    static constexpr float LINE = 0.5f; /* the cells of the line between two fighters */
    enum { LINE_RGB = 0x8A919C };
    static_assert(CONSOLE_PAIR_NODES == CONSOLE_FRAME_FIGHTERS * (1 + SEAT_BADGE_NODES) + 1 && CONSOLE_CREW_NODES >= CONSOLE_PAIR_NODES,
                  "two fighters and a fighter beside a rack both fit");
    int count = 0;
    if (crew->fighters == CONSOLE_FRAME_FIGHTERS) {
        for (int i = 0; i < CONSOLE_FRAME_FIGHTERS; i++) {
            add_plain_bay(out, &count, crew, i, shared[i]);
        }
        for (int i = 0; i < CONSOLE_FRAME_FIGHTERS; i++) {
            add_number(out, &count, i, shared[i]);
        }
        out[count++] = (MwuiNode){.kind = MWUI_FILL, .rgb = LINE_RGB, .cells = {shared[1].x - 0.5f * LINE, shared[1].y, LINE, shared[1].h}};
        return count;
    }
    if (crew->wide) {
        add_plain_bay(out, &count, crew, 0, wide);
        add_number(out, &count, 0, wide);
        return count;
    }
    out[count] = ConsoleFrame_Bay(crew->id[0], racked);
    out[count++].floats = crew->floats;
    return ConsoleFrame_Rack(out, count, crew->loadout->badge, crew->loadout->badges);
}

/**
 * Builds the two bays: the turning fighters above, and below them the window on the arena.
 * @param out Receives the nodes.
 * @return How many there are.
 */
static int build_bays(MwuiNode out[BAY_NODES]) {
    const int count = ConsoleFrame_Crew(out, &(ConsoleCrew){.fighters = s_frame.fighters, .wide = s_frame.wide, .loadout = &s_frame.loadout});
    out[count] = ConsoleFrame_Bay(0, (MwuiCells)CONSOLE_BAY_ARENA);
    return count + 1;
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
