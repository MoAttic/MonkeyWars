/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over the map of a run. See trial_drawer_page.h.
 */
#include "ui/screens/trial_drawer_page.h"

#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/side_window.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"

/** The list in the lower window, from the top. */
static const struct ListRow {
    int id;
    const char *words;
} k_list[] = {{TRIALS_ID_INVENTORY, "=INVENTORY"}, {TRIALS_ID_LOADOUT, "=LOADOUT"}, {TRIALS_ID_OPTIONS, TRIAL_DRAWER_OPTIONS_KEY}};
enum { LIST_ROWS = sizeof k_list / sizeof k_list[0] };
/** The box of its first row, the cells from one to the next and how large its words are at most. */
static const MwuiCells k_first_row = {202, 139.5f, 62, 16};
static constexpr float LIST_PITCH = 20.0f, LIST_LARGE = 1.5f;

/** The box of the steel, and the columns it shows in, which end at the edge of the page: a wider window has free room past that. */
static const MwuiCells k_steel = {TRIAL_DRAWER_LEFT, 2, 100, 217}, k_seen = {TRIAL_DRAWER_LEFT, 0, (float)MWUI_PAGE_COLUMNS - TRIAL_DRAWER_LEFT, 0};

/**
 * Tells whether the words can be on the page now. A window as wide as the page cuts them as they slide. A wider one shows them past its
 * edge, so there they come once all of their room is on it.
 */
static bool words_show(void) {
    const MwuiCells room = SideWindow_Room(SIDE_WINDOW_RIGHT_LOWER);
    return !TrialDrawer_Spills() || room.x + room.w + TrialDrawer_Shift() <= (float)MWUI_PAGE_COLUMNS;
}

/** Moves nodes to where the drawer is and cuts its pictures at the edge of the page. */
static void slide(MwuiNode *nodes, int count) {
    const float shift = TrialDrawer_Shift();
    for (int i = 0; i < count; i++) {
        nodes[i].cells.x += shift;
        if (nodes[i].kind == MWUI_FILL || nodes[i].kind == MWUI_IMAGE) {
            nodes[i].seen = k_seen;
        }
    }
}

/**
 * Builds the two windows: the glass of an empty one over that of the list.
 * @param pages Receives the page of each.
 */
static void build_windows(MwuiNode pages[2]) {
    static SideWindowPage upper, lower;
    SideWindow_Begin(&upper, SIDE_WINDOW_RIGHT_UPPER);
    SideWindow_AddBlack(&upper);
    SideWindow_AddShutter(&upper);
    SideWindow_Begin(&lower, SIDE_WINDOW_RIGHT_LOWER);
    SideWindow_AddBlack(&lower);
    SideWindow_AddGlass(&lower);
    slide(upper.node, upper.count);
    slide(lower.node, lower.count);
    upper.count -= words_show() ? 0 : 1; /* the dots come last and are words */
    pages[0] = SideWindow_Page(&upper);
    pages[1] = SideWindow_Page(&lower);
}

bool TrialDrawerPage_Lists(int id) {
    bool listed = false;
    for (int i = 0; i < LIST_ROWS; i++) {
        listed = listed || k_list[i].id == id;
    }
    return listed;
}

/**
 * Builds the list. Up and down step through it, and left and a step up from its first row go back to the room. A press leaves the cursor on
 * its room. The rows take nothing while the drawer is on its way in.
 * @param room The row of the chosen room.
 * @param out Receives the rows.
 */
static void build_list(int room, MwuiNode out[LIST_ROWS]) {
    static MwuiStep steps[LIST_ROWS];
    for (int i = 0; i < LIST_ROWS; i++) {
        MwuiCells at = k_first_row;
        at.y += LIST_PITCH * (float)i;
        const int above = i > 0 ? k_list[i - 1].id : room;
        const int under = i + 1 < LIST_ROWS ? k_list[i + 1].id : 0;
        steps[i] = (MwuiStep){.left = room, .up = above, .down = under};
        out[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = k_list[i].id, .text_key = words_show() ? k_list[i].words : nullptr, .bare = 1, .thin = 1,
                            .bar = MWUI_BAR_CURSOR, .round = 1, .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                            .letters = LIST_LARGE, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .step = &steps[i], .disabled = !TrialDrawer_IsOut(),
                            .undimmed = 1, .cells = at};
    }
}

/**
 * Builds what takes the pointer. The list takes its own, and the steel and the glass around it take the pointer from the map under them and do
 * nothing.
 * @param room The row of the chosen room.
 * @return The page.
 */
static MwuiNode build_press(int room) {
    static MwuiNode nodes[1 + LIST_ROWS];
    nodes[0] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_CONSOLE, .bare = 1, .disabled = 1, .cells = k_steel};
    build_list(room, &nodes[1]);
    slide(nodes, 1 + LIST_ROWS);
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, MWUI_CHILDREN(nodes)};
}

void TrialDrawerPage_Build(int room, MwuiNode pages[TRIAL_DRAWER_PAGES]) {
    static ConsoleStrapPage strap;
    static MwuiNode steel[CONSOLE_STEEL_NODES];
    int count = 2;

    build_windows(pages);

    static const MwuiCells window = SIDE_WINDOW_RIGHT_UPPER_CELLS;
    const int pieces = ConsoleSteel_Build(CONSOLE_SIDE_RIGHT, window.x, 0.0f, steel);
    slide(steel, pieces);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = steel, .child_count = pieces};

    pages[count] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &strap); /* one plain plate between the windows */
    slide(strap.node, pages[count].child_count);
    count++;

    pages[count++] = build_press(room);
    static_assert(TRIAL_DRAWER_PAGES == 5, "the pages above");
}
