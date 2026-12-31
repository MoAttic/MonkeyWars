/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console around an options page. See console_frame.h.
 */
#include "ui/screens/console_frame.h"
#include "ui/portrait_key.h"

#include <stdio.h>

#include "ui/screens/console_page.h"
#include "qcommon/com_format.h"

/** The slots of a rack, and the pages that can wear the console: every options page and every player page. */
enum { RACK_SLOTS = 6, WRAPPED_PAGES = 32, BAY_NODES = 2 * (1 + CONSOLE_RACK_NODES), ROOT_PAGES = CONSOLE_FRAME_PAGES + 2 };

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
/** The picture of the left console and its box, and the narrow bar. */
static const MwuiCells k_console = {2, 2, 100, 217};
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

/**
 * Builds some columns of the steel of the left console.
 * @param from The cell they start at.
 * @param to The cell they end at.
 * @param grow What they do with the cells the bays gain.
 * @return The node.
 */
static MwuiNode steel(float from, float to, MwuiGrow grow) {
    MwuiNode node = picture(UI_ART_CONSOLE_LEFT, (MwuiCells){from, k_console.y, to - from, k_console.h});
    node.part = (MwuiCells){from - k_console.x, 0, to - from, k_console.h};
    node.hold = MWUI_HOLD_LEFT;
    node.grow = grow;
    return node;
}

/**
 * Moves the two ends of a layer of the glass to those of the glass under a bar.
 * @param layer The layer.
 * @return The layer.
 */
static MwuiNode under_bar(MwuiNode layer) {
    const float down = (float)CONSOLE_BAR_GLASS_TOP - layer.soft.top, longer = (float)CONSOLE_BAR_GLASS_FOOT - layer.soft.bottom - down;
    layer.cells.y += down;
    layer.cells.h += longer;
    layer.part.h += layer.part.h > 0.0f ? longer : 0.0f;
    layer.soft.top = (float)CONSOLE_BAR_GLASS_TOP;
    layer.soft.bottom = (float)CONSOLE_BAR_GLASS_FOOT;
    return layer;
}

void ConsoleFrame_Console(bool barred, MwuiNode pages[CONSOLE_FRAME_PAGES]) {
    enum { GLASS_LAYERS = sizeof k_glass / sizeof k_glass[0] };
    static MwuiNode glasses[2][GLASS_LAYERS], sides[4]; /* a page that leaves and the one that follows may stand at once */
    MwuiNode *glass = glasses[barred];
    for (int i = 0; i < GLASS_LAYERS; i++) {
        const MwuiNode layer = PageGlassGives(k_glass[i], 1.0f, 0.0f);
        glass[i] = barred ? under_bar(layer) : layer;
    }
    const float seam = PAGE_SEAM_LEFT, seam_end = PAGE_SEAM_LEFT + PAGE_SEAM_COLUMNS;
    sides[0] = steel(k_console.x, seam, (MwuiGrow){0});
    sides[1] = steel(seam, seam_end, (MwuiGrow){.w = 1.0f});
    sides[2] = steel(seam_end, k_console.x + k_console.w, (MwuiGrow){.x = 1.0f});
    sides[3] = k_bar;
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, .children = glass, .child_count = GLASS_LAYERS};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(sides)};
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

/**
 * Builds the two bays: the window on the turning fighter with the rack beside it, and below it the window on the arena or on
 * the second fighter with their rack.
 * @param out Receives the nodes.
 * @return How many there are.
 */
static int build_bays(MwuiNode out[BAY_NODES]) {
    int count = 0;
    out[count++] = ConsoleFrame_Bay(0, (MwuiCells)CONSOLE_BAY_FIGHTER);
    count = ConsoleFrame_Rack(out, count, false, s_frame.loadout[0].badge, s_frame.loadout[0].badges);
    if (s_frame.fighters == 1) {
        out[count++] = ConsoleFrame_Bay(0, (MwuiCells)CONSOLE_BAY_ARENA);
        return count;
    }
    out[count++] = ConsoleFrame_Bay(0, (MwuiCells)CONSOLE_BAY_SECOND);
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
    wrapped->rows = (MwuiNode){.kind = MWUI_VBOX, .children = page->children, .child_count = page->child_count,
                                .compact = page->compact};
    wrapped->column[0] = (MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f};
    wrapped->column[1] = wrapped->rows;
    wrapped->column[2] = wrapped->column[0];
    wrapped->glass = (MwuiNode){.kind = MWUI_VBOX, MWUI_CHILDREN(wrapped->column), .grow = PAGE_MIDDLE_GROWS,
                                .cells = k_rows_room};
    ConsoleFrame_Console(false, wrapped->pages);
    wrapped->pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = wrapped->bays,
                                   .child_count = build_bays(wrapped->bays)};
    wrapped->pages[3] = (MwuiNode){.kind = MWUI_PAGE, .children = &wrapped->glass, .child_count = 1};
    wrapped->root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(wrapped->pages));
    wrapped->root.square = PageConsoleWiden(s_frame.narrow || s_frame.fighters == CONSOLE_FRAME_FIGHTERS);
    return &wrapped->root;
}
