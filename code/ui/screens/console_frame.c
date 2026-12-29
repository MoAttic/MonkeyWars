/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console around an options page. See console_frame.h.
 */
#include "ui/screens/console_frame.h"
#include "ui/portrait_key.h"

#include <stdio.h>

#include "ui/screens/console_page.h"

/** The slots of a rack, and the pages that can wear the console: every options page and every player page. */
enum { RACK_SLOTS = 6, WRAPPED_PAGES = 32, BAY_NODES = 2 * (1 + CONSOLE_RACK_NODES), ROOT_PAGES = 4 };

/** One page on the glass. A page that closes and the one that follows it are drawn at once, so each keeps its own nodes. */
typedef struct WrappedPage {
    const MwuiNode *page; /* the panel, nullptr for a free slot */
    MwuiNode rows;        /* the rows of the panel in a plain column */
    MwuiNode column[3];   /* the rows between two spacers, which centre them on the glass */
    MwuiNode glass;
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
static const MwuiNode k_steel[] = {PAGE_CONSOLE_LEFT, PAGE_CONSOLE_BAR};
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
    (void)snprintf(s_keys[record], sizeof s_keys[record], "%04d", record);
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

int ConsoleFrame_Rack(MwuiNode *out, int count, bool lower, const int *badge, int badges) {
    static const char *const plates[2][RACK_SLOTS] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_LEFT_LOWER};
    static const float edges[2][RACK_SLOTS + 1] = {{13, 27, 40, 53, 67, 81, 95}, {126, 139, 153, 166, 180, 194, 208}};
    const float *edge = edges[lower];

    const MwuiCells rack = lower ? (MwuiCells){52, 126, 33, 81} : (MwuiCells){52, 13, 33, 83};
    out[count++] = picture(lower ? UI_ART_RACK_LEFT_LOWER : UI_ART_RACK_LEFT_UPPER, rack);
    for (int slot = 0; slot < RACK_SLOTS; slot++) {
        const bool item = slot < badges && slot < CONSOLE_FRAME_BADGES;
        const char *key = item ? record_key(badge[slot]) : nullptr;
        if (item && badge[slot] >= PACK_PICTURE_FIRST && badge[slot] <= PACK_PICTURE_LAST) {
            UI_BadgeKey(badge[slot], s_arms_keys[lower][slot]);
            key = s_arms_keys[lower][slot];
        }
        out[count++] = item ? picture(key, (MwuiCells){57, edge[slot] + 2, 26, 10})
                            : picture(plates[lower][slot], (MwuiCells){52, edge[slot], 33, edge[slot + 1] - edge[slot]});
    }
    return count;
}

/**
 * Builds the two bays: the window on the turning fighter with the rack beside it, and below it the window on the arena or on
 * the second fighter with their rack.
 * @param out Receives the nodes.
 * @return How many there are.
 */
static int build_bays(MwuiNode out[BAY_NODES]) {
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_VIEWPORT, .window = 1, .cells = CONSOLE_BAY_FIGHTER};
    count = ConsoleFrame_Rack(out, count, false, s_frame.loadout[0].badge, s_frame.loadout[0].badges);
    if (s_frame.fighters == 1) {
        out[count++] = (MwuiNode){.kind = MWUI_VIEWPORT, .window = 1, .cells = CONSOLE_BAY_ARENA};
        return count;
    }
    out[count++] = (MwuiNode){.kind = MWUI_VIEWPORT, .window = 1, .cells = CONSOLE_BAY_SECOND};
    return ConsoleFrame_Rack(out, count, true, s_frame.loadout[1].badge, s_frame.loadout[1].badges);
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
    wrapped->rows = (MwuiNode){.kind = MWUI_VBOX, .children = page->children, .child_count = page->child_count};
    wrapped->column[0] = (MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f};
    wrapped->column[1] = wrapped->rows;
    wrapped->column[2] = wrapped->column[0];
    wrapped->glass = (MwuiNode){.kind = MWUI_VBOX, MWUI_CHILDREN(wrapped->column), .cells = k_rows_room};
    wrapped->pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};
    wrapped->pages[1] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_steel)};
    wrapped->pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = wrapped->bays,
                                   .child_count = build_bays(wrapped->bays)};
    wrapped->pages[3] = (MwuiNode){.kind = MWUI_PAGE, .children = &wrapped->glass, .child_count = 1};
    wrapped->root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(wrapped->pages));
    return &wrapped->root;
}
