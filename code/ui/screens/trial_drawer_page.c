/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over a map of the Trials. See trial_drawer_page.h.
 */
#include "ui/screens/trial_drawer_page.h"

#include "ui/screens/console_page.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/side_window.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"

/** A row of the drawer. */
typedef struct DrawerRow {
    int id;
    const char *words;
} DrawerRow;
/** The list in the lower window and the answers about a match in the upper one, from the top. */
static const DrawerRow k_list[] = {{TRIALS_ID_INVENTORY, "=INVENTORY"}, {TRIALS_ID_LOADOUT, "=LOADOUT"}, {TRIALS_ID_OPTIONS, TRIAL_DRAWER_OPTIONS_KEY}};
static const DrawerRow k_match[] = {{TRIALS_ID_ENTER, "=ENTER MATCH"}, {TRIALS_ID_GO_BACK, "trials.back"}};
enum { LIST_ROWS = sizeof k_list / sizeof k_list[0], MATCH_ROWS = sizeof k_match / sizeof k_match[0], ROWS_MOST = LIST_ROWS };
static_assert((int)MATCH_ROWS <= (int)ROWS_MOST, "the rows of a match fit where those of the list do");

/** What the drawer holds: its rows, the first line of the first one and what a press on one is. */
static const struct Holds {
    const DrawerRow *row;
    int rows;
    float top;
    MwuiSay say;
    MwuiPress press;
} k_holds[] = {[TRIAL_DRAWER_LIST] = {k_list, LIST_ROWS, 139.5f, MWUI_SAY_STRAP, MWUI_PRESS_KEEPS},
               [TRIAL_DRAWER_MATCH] = {k_match, MATCH_ROWS, 37.0f, MWUI_SAY_KIND, MWUI_PRESS_FOCUSES}};
/** The box of a row in the first line of the page, the cells from one to the next and how large its words are at most. */
static const MwuiCells k_row = {202, 0, 62, 16};
static constexpr float ROW_PITCH = 20.0f, ROW_LARGE = 1.5f;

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

/** Takes the words off a window while they would be seen past the page. */
static void drop_words(SideWindowPage *page) {
    int kept = 0;
    for (int i = 0; i < page->count; i++) {
        if (words_show() || page->node[i].kind != MWUI_LABEL) {
            page->node[kept++] = page->node[i];
        }
    }
    page->count = kept;
}

/** Fills the lower window with the preview of a stage. Its arena does not slide, so four dots stand there until the drawer does. */
static void add_preview(SideWindowPage *page, const MapPreview *preview) {
    MapPreview shown = *preview;
    shown.picture = TrialDrawer_ShowsArena() ? MAP_PREVIEW_FLIGHT : MAP_PREVIEW_SHUTTER;
    MapPreview_Add(page, &shown);
}

/**
 * Builds the two windows: the glass under the answers over the preview of a match, or the glass of an empty one over that of the list.
 * @param preview What the preview shows.
 * @param pages Receives the page of each.
 */
static void build_windows(const MapPreview *preview, MwuiNode pages[2]) {
    static SideWindowPage upper, lower;
    SideWindow_Begin(&upper, SIDE_WINDOW_RIGHT_UPPER);
    SideWindow_Begin(&lower, SIDE_WINDOW_RIGHT_LOWER);
    SideWindow_AddBlack(&upper);
    SideWindow_AddBlack(&lower);
    if (TrialDrawer_Holds() == TRIAL_DRAWER_MATCH) {
        SideWindow_AddGlass(&upper);
        add_preview(&lower, preview);
    } else {
        SideWindow_AddShutter(&upper);
        SideWindow_AddGlass(&lower);
    }
    slide(upper.node, upper.count);
    slide(lower.node, lower.count);
    drop_words(&upper);
    drop_words(&lower);
    pages[0] = SideWindow_Page(&upper);
    pages[1] = SideWindow_Page(&lower);
}

bool TrialDrawerPage_Has(int id) {
    const struct Holds *holds = &k_holds[TrialDrawer_Holds()];
    bool has = false;
    for (int i = 0; i < holds->rows; i++) {
        has = has || holds->row[i].id == id;
    }
    return has;
}

/**
 * Builds the rows. Up and down step through them. From the list, left and a step up from its first row go back to the room, and a press leaves
 * the cursor on its room. No step leads out of a match, which GO BACK and back leave. The rows take nothing while the drawer is on its way in.
 * @param stage The row of the chosen stage.
 * @param out Receives the rows.
 * @return How many there are.
 */
static int build_rows(int stage, MwuiNode out[ROWS_MOST]) {
    static MwuiStep steps[ROWS_MOST];
    const struct Holds *holds = &k_holds[TrialDrawer_Holds()];
    const int map = TrialDrawer_Holds() == TRIAL_DRAWER_LIST ? stage : 0;
    for (int i = 0; i < holds->rows; i++) {
        MwuiCells at = k_row;
        at.y = holds->top + ROW_PITCH * (float)i;
        const int above = i > 0 ? holds->row[i - 1].id : map;
        const int under = i + 1 < holds->rows ? holds->row[i + 1].id : 0;
        steps[i] = (MwuiStep){.left = map, .up = above, .down = under};
        out[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = holds->row[i].id, .text_key = words_show() ? holds->row[i].words : nullptr, .bare = 1, .thin = 1,
                            .bar = MWUI_BAR_CURSOR, .round = 1, .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                            .letters = ROW_LARGE, .say = holds->say, .press = holds->press, .step = &steps[i], .disabled = !TrialDrawer_IsOut(),
                            .undimmed = 1, .cells = at};
    }
    return holds->rows;
}

/**
 * Builds what takes the pointer. The rows take their own, and the steel and the glass around them take the pointer from the map under them and
 * do nothing.
 * @param stage The row of the chosen stage.
 * @return The page.
 */
static MwuiNode build_press(int stage) {
    static MwuiNode nodes[1 + ROWS_MOST];
    nodes[0] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_CONSOLE, .bare = 1, .disabled = 1, .cells = k_steel};
    const int count = 1 + build_rows(stage, &nodes[1]);
    slide(nodes, count);
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = nodes, .child_count = count};
}

void TrialDrawerPage_Build(int stage, const MapPreview *preview, MwuiNode pages[TRIAL_DRAWER_PAGES]) {
    static ConsoleStrapPage strap;
    static MwuiNode steel[CONSOLE_STEEL_NODES];
    int count = 2;

    build_windows(preview, pages);

    static const MwuiCells window = SIDE_WINDOW_RIGHT_UPPER_CELLS;
    const int pieces = ConsoleSteel_Build(CONSOLE_SIDE_RIGHT, window.x, 0.0f, steel);
    slide(steel, pieces);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = steel, .child_count = pieces};

    pages[count] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_RIGHT, &strap); /* one plain plate between the windows */
    slide(strap.node, pages[count].child_count);
    count++;

    pages[count++] = build_press(stage);
    static_assert(TRIAL_DRAWER_PAGES == 5, "the pages above");
}
