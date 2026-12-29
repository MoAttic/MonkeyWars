/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree, its quit question, the list and the notice of the Trials and the Badges screen as
 * UI_Scene trees registered into the screen registry. The mission tree and Badges are cartridge pages: every box is in cells of the menu grid, read from
 * pages 10, 15 and 16 of the menu resource archive. Badges is the page HONORS opens as N64 MEDALS: the player the page shows with
 * the rank and the counts, the 50 medals with the cursor on one of them, and the medal under it turning in the lower bay.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The most words one screen asks for at once, each formatted into its own buffer. */
constexpr int TRIALS_TEXT_SLOTS = 12;
constexpr int TRIALS_TEXT_SIZE = 64;

/** The strap: its words, its keycap and the button the options input presses, which leaves the cursor where it stands. */
#define STRAP(key, row)                                                                                                 \
    PAGE_STRAP_WORDS(key), PAGE_STRAP_KEYCAP,                                                                           \
        {.kind = MWUI_BUTTON, .id = (row), .bare = 1, .strap = 1, .press = MWUI_PRESS_KEEPS, .hold = MWUI_HOLD_LEFT, .cells = {15, 103, 62, 15}}

/* ---- the mission tree, owners 10 and 15 -------------------------------------------------------------------------- */

static const MwuiNode k_tree_words[] = {
    PAGE_WORDS("trials.heading", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
    PAGE_WORDS("trials.name", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 104, 204, 160, 9),
};

/** The words over the map of a run. The name of its room stands beside the steel bar under it. */
static const MwuiNode k_run_words[] = {
    PAGE_WORDS("trials.heading", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
};

/** The steel of the bar of two fighters from its edge inward: the width of each frame in cells and its colours above and to the
 * left and below and to the right. The last one is the rim of the picture. */
static const struct BarFrame {
    float width;
    uint32_t light, shade;
} k_bar_frames[] = {{0.5f, 0x69656A, 0x2A292B}, {1.2f, 0xA29DA4, 0x6E6B70}, {1.7f, 0x565358, 0x3C3A3E}, {1.0f, 0x060606, 0x060606}},
  k_bar_rim = {1.0f, 0xDBD5DE, 0x918F94};
/** The plate behind the words of the bar. */
static constexpr uint32_t BAR_PLATE = 0x141515;
/** The frames of the bar, the sides of a frame, the parts of the plate around the picture and the layers of the window. */
enum { BAR_FRAMES = sizeof k_bar_frames / sizeof k_bar_frames[0], BAR_SIDES = 4, BAR_PLATES = 4, BAR_VIEW = 5,
       BAR_NODES = BAR_SIDES * (BAR_FRAMES + 1) + BAR_PLATES + BAR_VIEW };

/** The name and the goal of the trial beside the picture. The name is as large as the bar allows, and both shrink to fit it. */
#define BAR_WORDS(key, bank_of_font, size, by, bh)                                                                      \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = (bank_of_font), .align = MWUI_ALIGN_LEFT,     \
     .letters = (size), .fits = 1, .hold = MWUI_HOLD_SPAN, .cells = {205, (by), 53, (bh)}}
static const MwuiNode k_bar_words[] = {
    BAR_WORDS("trials.name", UI_FONT_STYLE_THIN_WHITE, 1.9f, 13, 18),
    BAR_WORDS("trials.goal", UI_FONT_STYLE_THIN_GOLD, 1.45f, 33.5f, 14),
};

/** The strap of the mission tree, held with the left console. */
static const MwuiNode k_tree_strap[] = {STRAP("trials.strap", TRIALS_ID_OPTIONS)};

/** The strap of the map of a run, whose options stand on the steel bar: who plays, with the number in the round socket. */
#define RUN_STRAP(words, number)                                                                                        \
    PAGE_STRAP_WORDS(words),                                                                                            \
        {.kind = MWUI_LABEL, .text_key = (number), .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,              \
         .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_LEFT, .cells = {62, 105, 15, 13}}
static const MwuiNode k_run_strap[] = {RUN_STRAP("=PLAYER", "=1")};
static const MwuiNode k_run_pair_strap[] = {RUN_STRAP("=PLAYERS", "=2")};

/** The buttons on the steel bar under the map of a run, from the left. */
static const struct RunButton {
    int id;
    const char *words;
} k_run_buttons[] = {{TRIALS_ID_LOADOUT, "=LOADOUT"}, {TRIALS_ID_ITEMS, "=ITEMS"}, {TRIALS_ID_OPTIONS, "trials.strap"}};
enum { RUN_BUTTONS = sizeof k_run_buttons / sizeof k_run_buttons[0] };
/** The box of the bar, how far its first button stands in from its corner, the box of a button and the cells from one to the next. */
static const MwuiCells k_run_bar = {143.0f, 202.5f, 119.0f, 13.0f};
static constexpr float RUN_INSET = 1.5f, RUN_BUTTON_W = 38.0f, RUN_BUTTON_H = 10.0f, RUN_BUTTON_STEP = 39.0f;
/** The steel of the bar and of a button: the frame of each and the face inside it. */
static const struct BarFrame k_run_frame = {0.6f, 0x69656A, 0x2A292B}, k_run_edge = {0.8f, 0xA29DA4, 0x3C3A3E};
static constexpr uint32_t RUN_PLATE = 0x3C3A3E, RUN_FACE = 0x565358;
/** The name of the room, the plate and the frame of the bar, and the face, the frame and the words of each button. */
enum { RUN_NODES = 1 + 1 + BAR_SIDES + RUN_BUTTONS * (1 + BAR_SIDES + 1) };

/** The pages of the tree screen: the console, the bays, the tree and the words. */
enum {
    TREE_BAYS = CONSOLE_FRAME_PAGES,
    TREE_FIRST = TREE_BAYS + 1,
    TREE_WORDS = TREE_FIRST + TRIAL_TREE_PAGES,
    TREE_STRAP = TREE_WORDS + 1,
    TREE_MORE = TREE_STRAP + 1, /* the bar of two fighters and the steel bar of a run, each where it stands */
    TREE_PAGES = TREE_MORE + 2
};

/**
 * Builds a flat part of the bar. It comes with the glass, once the doors have shut.
 * @param cells Its box.
 * @param hold Where its sides stay in a wide window.
 * @param rgb Its colour.
 * @return The node.
 */
static MwuiNode bar_part(MwuiCells cells, MwuiHold hold, uint32_t rgb) {
    return (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .pane = 1, .hold = hold, .cells = cells};
}

/**
 * Adds the four sides of a frame.
 * @param out The nodes.
 * @param count How many there are.
 * @param at The outer box of the frame.
 * @param frame Its width and colours.
 * @param hold The side of the window it stays at, or MWUI_HOLD_SPAN for a frame that widens with the window.
 * @return The new count.
 */
static int add_bar_frame(MwuiNode *out, int count, MwuiCells at, const struct BarFrame *frame, MwuiHold hold) {
    const bool wide = hold == MWUI_HOLD_SPAN;
    const MwuiHold left = wide ? MWUI_HOLD_LEFT : hold;
    const MwuiHold right = wide ? MWUI_HOLD_RIGHT : hold;
    const float width = frame->width;
    out[count++] = bar_part((MwuiCells){at.x, at.y + at.h - width, at.w, width}, hold, frame->shade);
    out[count++] = bar_part((MwuiCells){at.x + at.w - width, at.y, width, at.h}, right, frame->shade);
    out[count++] = bar_part((MwuiCells){at.x, at.y, at.w - width, width}, hold, frame->light);
    out[count++] = bar_part((MwuiCells){at.x, at.y, width, at.h - width}, left, frame->light);
    return count;
}

/**
 * Tells whether a row stands on the steel bar of a run.
 * @param id The row.
 * @return True when it is so.
 */
static bool on_run_bar(int id) {
    bool found = false;
    for (int i = 0; i < RUN_BUTTONS; i++) {
        found = found || k_run_buttons[i].id == id;
    }
    return found;
}

/**
 * Builds the steel bar under the map of a run. Its buttons press at the first click and leave the cursor on its room. Left and
 * right step between them and up goes back to the room.
 * @param room The row of the room under the cursor.
 * @param named True to show the name of the room beside the bar, which the bar of two fighters shows for itself.
 * @return The page.
 */
static MwuiNode build_run_bar(int room, bool named) {
    static MwuiNode nodes[RUN_NODES];
    static MwuiStep steps[RUN_BUTTONS];
    int count = 0;
    if (named) {
        /* It has the room between the bays, which widen with the window, and the bar. */
        nodes[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "trials.name", .bare = 1, .thin = 1,
                                    .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_LEFT, .letters = 1.0f, .fits = 1,
                                    .hold = MWUI_HOLD_SPAN, .grow = {.x = 1.0f, .w = -1.0f}, .cells = {104, 204, 37, 9}};
    }
    nodes[count++] = bar_part(k_run_bar, MWUI_HOLD_RIGHT, RUN_PLATE);
    count = add_bar_frame(nodes, count, k_run_bar, &k_run_frame, MWUI_HOLD_RIGHT);
    for (int i = 0; i < RUN_BUTTONS; i++) {
        const int id = k_run_buttons[i].id;
        const MwuiCells at = {k_run_bar.x + RUN_INSET + RUN_BUTTON_STEP * (float)i, k_run_bar.y + RUN_INSET, RUN_BUTTON_W, RUN_BUTTON_H};
        steps[i] = (MwuiStep){.up = room};
        if (i > 0) {
            steps[i].left = k_run_buttons[i - 1].id;
            steps[i - 1].right = id;
        }
        nodes[count++] = bar_part(at, MWUI_HOLD_RIGHT, RUN_FACE);
        count = add_bar_frame(nodes, count, at, &k_run_edge, MWUI_HOLD_RIGHT);
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = k_run_buttons[i].words, .bare = 1, .thin = 1,
                                    .bank = UI_FONT_STYLE_THIN_STRAP, .align = MWUI_ALIGN_CENTRE, .letters = 1.0f,
                                    .strap = id == TRIALS_ID_OPTIONS, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .step = &steps[i],
                                    .pane = 1, .hold = MWUI_HOLD_RIGHT, .cells = at};
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Builds the bar of two fighters: its steel, the plate and the window on the arena, which nothing of the bar lies over.
 * @param words Receives the page of the words.
 * @return The page of the bar.
 */
static MwuiNode build_bar(MwuiNode *words) {
    static MwuiNode nodes[BAR_NODES];
    static const MwuiCells view = CONSOLE_BAR_ARENA;
    MwuiCells at = CONSOLE_BAR;
    int count = 0;
    for (int i = 0; i < BAR_FRAMES; i++) {
        const float width = k_bar_frames[i].width;
        count = add_bar_frame(nodes, count, at, &k_bar_frames[i], MWUI_HOLD_SPAN);
        at = (MwuiCells){at.x + width, at.y + width, at.w - 2.0f * width, at.h - 2.0f * width};
    }
    const float rim = k_bar_rim.width;
    const MwuiCells picture = {view.x - rim, view.y - rim, view.w + 2.0f * rim, view.h + 2.0f * rim};
    const float end = picture.x + picture.w, foot = picture.y + picture.h;
    count = add_bar_frame(nodes, count, picture, &k_bar_rim, MWUI_HOLD_LEFT);
    nodes[count++] = bar_part((MwuiCells){at.x, at.y, picture.x - at.x, at.h}, MWUI_HOLD_LEFT, BAR_PLATE);
    nodes[count++] = bar_part((MwuiCells){picture.x, at.y, picture.w, picture.y - at.y}, MWUI_HOLD_LEFT, BAR_PLATE);
    nodes[count++] = bar_part((MwuiCells){picture.x, foot, picture.w, at.y + at.h - foot}, MWUI_HOLD_LEFT, BAR_PLATE);
    nodes[count++] = bar_part((MwuiCells){end, at.y, at.x + at.w - end, at.h}, MWUI_HOLD_SPAN, BAR_PLATE);
    /* The window on the arena, and the empty glass that stands in it until the arena has a picture, as in a bay. */
    const MwuiNode layers[BAR_VIEW] = {
        {.kind = MWUI_VIEWPORT, .id = TRIALS_ID_VIEW_BAR, .window = MWUI_WINDOW_ARENA},
        {.kind = MWUI_FILL, .waits = 1},
        {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .waits = 1},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA, .waits = 1},
        {.kind = MWUI_LABEL, .text_key = "=. . . .", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
         .align = MWUI_ALIGN_CENTRE, .waits = 1},
    };
    for (int i = 0; i < BAR_VIEW; i++) {
        nodes[count] = layers[i];
        nodes[count].pane = 1;
        nodes[count].hold = MWUI_HOLD_LEFT;
        nodes[count++].cells = view;
    }
    *words = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_bar_words)};
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Gives the mission tree or the map of a run and puts the cursor on the stage the game suggests. On the steel bar of a run it
 * stays where it is, also while the map glides under it.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, or nullptr when the game holds no mission tree.
 */
static const MwuiNode *trials_build_catalog(void *state, int *focus_id) {
    static MwuiNode bays[1 + PAGE_ARENA_BAY_NODES + 2 * CONSOLE_RACK_NODES], pages[TREE_PAGES], root;
    TrialsCatalog catalog = {0};
    int count = 0;
    (void)state;
    if (G_TrialsCatalog(&catalog) != MOTECH_OK) {
        return nullptr;
    }
    const bool off_tree = catalog.focus < 0 || catalog.focus >= TRIALS_LEVEL_COUNT;
    if (off_tree && catalog.map == nullptr) {
        (void)fprintf(stderr, "trials: focus on trial %d\n", catalog.focus);
        return nullptr;
    }
    bays[count++] = ConsoleFrame_Bay(TRIALS_ID_VIEW_UPPER, (MwuiCells)CONSOLE_BAY_FIGHTER);
    count = ConsoleFrame_Rack(bays, count, false, catalog.loadout[0].badge, catalog.loadout[0].badges);
    const bool pair = catalog.fighters == TRIALS_FIGHTERS;
    if (pair) {
        bays[count++] = ConsoleFrame_Bay(TRIALS_ID_VIEW_LOWER, (MwuiCells)CONSOLE_BAY_SECOND);
        count = ConsoleFrame_Rack(bays, count, true, catalog.loadout[1].badge, catalog.loadout[1].badges);
    } else {
        static const MwuiNode arena[] = {PAGE_ARENA_BAY(TRIALS_ID_VIEW_LOWER)};
        static_assert(sizeof arena / sizeof arena[0] == PAGE_ARENA_BAY_NODES);
        count = ConsoleFrame_BayParts(bays, count, arena, PAGE_ARENA_BAY_NODES);
    }
    ConsoleFrame_Console(pair, pages);
    pages[TREE_BAYS] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bays, .child_count = count};
    static_assert((int)TRIAL_MAP_PAGES == (int)TRIAL_TREE_PAGES, "the map of a run takes the pages of the tree");
    int page = TREE_MORE;
    pages[TREE_WORDS] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_tree_words)};
    pages[TREE_STRAP] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_tree_strap)};
    if (catalog.map != nullptr) {
        const int room = TrialMap_Build(catalog.map, &pages[TREE_FIRST]);
        *focus_id = on_run_bar(*focus_id) ? *focus_id : room;
        pages[TREE_WORDS] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_run_words)};
        pages[TREE_STRAP].children = pair ? k_run_pair_strap : k_run_strap;
        pages[TREE_STRAP].child_count = sizeof k_run_strap / sizeof k_run_strap[0];
        pages[page++] = build_run_bar(room, !pair);
    } else {
        TrialTree_Build(&catalog, &pages[TREE_FIRST]);
        *focus_id = TRIALS_ID_LEVEL_FIRST + catalog.focus;
    }
    if (pair) {
        pages[page++] = build_bar(&pages[TREE_WORDS]);
    }
    for (int i = TREE_FIRST; i <= TREE_WORDS; i++) {
        pages[i].grow = (MwuiGrow)PAGE_MIDDLE_GROWS;
    }
    root = (MwuiNode)PAGE_SETUP_ROOT(.children = pages, .child_count = page);
    root.square = PageConsoleWiden(pair);
    return &root;
}

/* ---- the list, the notice and the quit question, owners 20020, 20021 and 20047 ------------------------------------ */

static const MwuiNode notice_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.notice.head"},
    {.kind = MWUI_LABEL, .text_key = "trials.notice.body"},
    {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_OK, .text_key = "trials.ok"},
};
static const MwuiNode notice_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(notice_children)};

/* NO stands above YES, so one step down then accept leaves the map. */
static const MwuiNode quit_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.quit.ask"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_NO, .text_key = "trials.quit.no"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_YES, .text_key = "trials.quit.yes"},
};
static const MwuiNode quit_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(quit_children)};

/**
 * Builds the list of the Trials. A list longer than the page shows the rows around the cursor, so the entry before and after
 * it is always a row.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, or nullptr for a list that does not read.
 */
static const MwuiNode *trials_build_list(void *state, int *focus_id) {
    static char keys[TRIALS_LIST_ROWS][TRIALS_TEXT_SIZE];
    static MwuiNode rows[TRIALS_LIST_ROWS + 2], root;
    TrialsList list;
    int count = 0;
    (void)state;
    if (G_TrialsList(&list) != MOTECH_OK || list.count < 1) {
        return nullptr;
    }
    if (*focus_id == 0) {
        *focus_id = TRIALS_ID_LIST_FIRST + list.place;
    }
    /* From Go Back the cursor returns to the end of the list. */
    const int under = *focus_id >= TRIALS_ID_LIST_FIRST ? *focus_id - TRIALS_ID_LIST_FIRST : list.count - 1;
    const int last = list.count > TRIALS_LIST_ROWS ? list.count - TRIALS_LIST_ROWS : 0;
    int first = under - TRIALS_LIST_ROWS / 2;
    first = first < 0 ? 0 : first;
    first = first > last ? last : first;
    for (int i = 0; i < TRIALS_LIST_ROWS && first + i < list.count; i++) {
        const char *title = G_TrialsListTitle(first + i);
        if (title == nullptr) {
            return nullptr;
        }
        Com_Text(keys[i], sizeof keys[i], "%c%s", MWUI_LITERAL_PREFIX, title);
        rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_LIST_FIRST + first + i, .text_key = keys[i]};
    }
    rows[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP};
    rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"};
    root = (MwuiNode){.kind = MWUI_PANEL, .children = rows, .child_count = count};
    return &root;
}

/**
 * Gives the Trials notice tree and focuses its only row.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_notice(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_OK;
    return &notice_root;
}

/**
 * Gives the question the mission tree asks before it is left and focuses NO, so a stray accept keeps the map.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_quit(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_NO;
    return &quit_root;
}

/* ---- Badges, owner 16 ---------------------------------------------------------------------------------------------- */

/* The page is square: its console and its bar keep the shape of their pictures and stay at the two sides of the window. The 50
 * sockets keep their place in the middle of the glass, and a wide window shows columns of dimmed sockets beside them, fainter
 * the farther out they stand. */

/** The columns of the medal grid. The last row holds two medals under the middle columns. */
enum { MEDAL_COLUMNS = 6, MEDAL_FULL_ROWS = 8, MEDAL_LAST_COLUMN = 2, CURSOR_PARTS = 8 };
/** The corner of the medal grid and the cells from one medal to the next. */
static const float k_medal_x = 105.5f;
enum { MEDAL_Y = 20, MEDAL_PITCH_X = 27, MEDAL_PITCH_Y = 20 };
/** The alpha of the empty socket under a medal. A socket beside the grid is drawn with a share of it. */
enum { MEDAL_CELL_ALPHA = 110 };
/** The columns of dimmed sockets on each side of the grid, and the sockets they hold. */
enum { MEDAL_RINGS = 7, MEDAL_SQUARES = 2 * MEDAL_RINGS * MEDAL_FULL_ROWS };

/** The page takes every width. The squares stand between the console and the bar. */
static const MwuiWiden k_badges_widen = {.left = 102, .right = 20};

static const MwuiNode k_badges_glass[] = {
    PAGE_WIDE_GLASS(90, 18, 187, 183),
    PAGE_WIDE_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183, 18, 201),
    PAGE_WIDE_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 255, 18, 0, 183, 18, 201),
};
static const MwuiNode k_badges_steel[] = {
    PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217),
    {.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_BAR, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_RIGHT,
     .cells = {264, 5, 26, 209}},
};

/** The pictures of the medals, in the order of the achievements. */
static const char *const k_medals[BADGES_MEDAL_TOTAL] = {
    "0107", "0108", "0109", "0110", "0102", "0112", "0113", "0114", "0115", "0116", "0117", "0118", "0119",
    "0120", "0121", "0122", "0123", "0124", "0125", "0126", "0127", "0128", "0129", "0130", "0131", "0132",
    "0133", "0134", "0135", "0136", "0137", "0138", "0139", "0140", "0141", "0142", "0143", "0144", "0111",
    "0146", "0147", "0148", "0106", "0104", "0105", "0103", "0150", "0151", "0149", "0145",
};

/** One count of the upper bay: its words flush left and its value flush right. */
#define STAT_LINE(key, y)                                                                                               \
    PAGE_WORDS(key, UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_LEFT, 20, y, 34, 9),                                            \
        PAGE_WORDS(key ".value", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_RIGHT, 50, y, 34, 9)

static const MwuiNode k_badges_bays[] = {
    PAGE_BAY_GLASS(18, 15, 66, 80),
    PAGE_BAY_GLASS(18, 128, 66, 79),
};
static const MwuiNode k_badges_words[] = {
    {.kind = MWUI_LABEL, .text_key = "badges.name", .bare = 1, .align = MWUI_ALIGN_CENTRE, .cells = {20, 18, 62, 12}},
    PAGE_WORDS("badges.dots", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 20, 26, 62, 10),
    PAGE_WORDS("badges.rank", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 20, 35, 62, 9),
    STAT_LINE("badges.wins", 45),
    STAT_LINE("badges.kills", 55),
    STAT_LINE("badges.deaths", 65),
    STAT_LINE("badges.medals", 75),
    STAT_LINE("badges.icons", 85),
    STRAP("badges.strap", BADGES_ID_PLAYER),
};
static const MwuiNode k_badges_empty[] = {
    PAGE_WORDS("badges.dots", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, 159, 66, 11),
};
static const MwuiNode k_badges_medal[] = {
    PAGE_WORDS("badges.title", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 107, 8, 158, 9),
    PAGE_WORDS("badges.medal", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 107, 204, 158, 9),
};

/** The medal under the cursor, whose words stand under the grid. */
static int s_medal;

/**
 * Finds the corner of a medal's cell.
 * @param medal The medal.
 * @return Its box in cells, one cell wider than the picture on each side.
 */
static MwuiCells medal_cells(int medal) {
    const int row = medal / MEDAL_COLUMNS;
    const int column = medal % MEDAL_COLUMNS + (row == MEDAL_FULL_ROWS ? MEDAL_LAST_COLUMN : 0);
    return (MwuiCells){k_medal_x + (float)(MEDAL_PITCH_X * column), (float)(MEDAL_Y + MEDAL_PITCH_Y * row), 20, 19};
}

int UI_BadgesLeft(MwuiNode pages[UI_BADGES_LEFT_PAGES]) {
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_badges_steel)};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_badges_bays)};
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_badges_words)};
    return UI_BADGES_LEFT_PAGES;
}

const char *UI_BadgesPicture(int medal) {
    return medal >= 0 && medal < BADGES_MEDAL_TOTAL ? k_medals[medal] : nullptr;
}

bool UI_BadgesModel(float target_w, float target_h, int *medal, MwuiRect *picture) {
    /* The picture of the camera is 4:3 and as tall as the page, about the middle of the menu grid. */
    static constexpr float PICTURE_W = MWUI_PAGE_ROWS * 4.0f / 3.0f;
    static const MwuiCells whole = {0.5f * (MWUI_PAGE_COLUMNS - PICTURE_W), 0.0f, PICTURE_W, MWUI_PAGE_ROWS};
    BadgesPlayer shown;
    int player = 0;
    const bool sized = target_w > 0.0f && target_h > 0.0f;
    if (!sized || G_BadgesChoices(&player) != MOTECH_OK || G_BadgesPlayer(player, &shown) != MOTECH_OK || !shown.medal[s_medal]) {
        return false;
    }
    *medal = s_medal;
    *picture = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_badges_widen, whole, MWUI_HOLD_LEFT);
    return true;
}

/**
 * Builds the dimmed sockets a wide window shows on both sides of the medal grid, each on the pitch and row of the grid.
 * @param squares Receives MEDAL_SQUARES nodes.
 */
static void medal_squares(MwuiNode squares[MEDAL_SQUARES]) {
    for (int i = 0; i < MEDAL_SQUARES; i++) {
        const int row = i % MEDAL_FULL_ROWS, ring = i / MEDAL_FULL_ROWS / 2;
        const bool right = i / MEDAL_FULL_ROWS % 2 != 0;
        const MwuiCells beside = medal_cells(MEDAL_COLUMNS * row + (right ? MEDAL_COLUMNS - 1 : 0));
        const float shift = (float)(MEDAL_PITCH_X * (ring + 1)) * (right ? 1.0f : -1.0f);
        squares[i] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SOCKET, .fit = MWUI_FIT_STRETCH, .spare = 1,
                                .alpha = PageRingAlpha(ring, MEDAL_CELL_ALPHA),
                                .cells = {beside.x + 1.5f + shift, beside.y + 2, 17, 17}};
    }
}

/**
 * Builds the page of the player on show. The cursor is the four gold corners around a medal, and the grid keeps it over a
 * refresh.
 * @param state Unused.
 * @param focus_id Holds the medal under the cursor or 0, and receives the one to focus.
 * @return The root, or nullptr for a player the game does not hold.
 */
static const MwuiNode *trials_build_badges(void *state, int *focus_id) {
    /* The two strokes of each corner, from the corner of the cell. */
    static const MwuiCells corners[CURSOR_PARTS] = {{0, 0, 1, 5},   {1, 0, 4, 1},   {19, 0, 1, 5},  {15, 0, 4, 1},
                                                    {0, 14, 1, 5},  {1, 18, 4, 1},  {19, 13, 1, 5}, {16, 18, 4, 1}};
    static MwuiNode cells[BADGES_MEDAL_TOTAL], medals[BADGES_MEDAL_TOTAL], rows[BADGES_MEDAL_TOTAL], cursor[CURSOR_PARTS];
    static MwuiNode squares[MEDAL_SQUARES], pages[11], root;
    BadgesPlayer shown;
    int player = 0, held = 0;
    (void)state;
    if (G_BadgesChoices(&player) != MOTECH_OK || G_BadgesPlayer(player, &shown) != MOTECH_OK) {
        return nullptr;
    }
    s_medal = *focus_id >= BADGES_ID_MEDAL_FIRST && *focus_id < BADGES_ID_MEDAL_FIRST + BADGES_MEDAL_TOTAL
                  ? *focus_id - BADGES_ID_MEDAL_FIRST
                  : 0;
    for (int i = 0; i < BADGES_MEDAL_TOTAL; i++) {
        const MwuiCells at = medal_cells(i);
        cells[i] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SOCKET, .fit = MWUI_FIT_STRETCH, .alpha = MEDAL_CELL_ALPHA,
                              .cells = {at.x + 1.5f, at.y + 2, 17, 17}};
        rows[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = BADGES_ID_MEDAL_FIRST + i, .bare = 1, .cells = at};
        if (shown.medal[i]) {
            medals[held++] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = k_medals[i], .fit = MWUI_FIT_STRETCH,
                                        .cells = {at.x + 1.5f, at.y, 17, 18}};
        }
    }
    for (int i = 0; i < CURSOR_PARTS; i++) {
        const MwuiCells at = medal_cells(s_medal);
        cursor[i] = (MwuiNode){.kind = MWUI_FILL, .gold = 1,
                               .cells = {at.x + corners[i].x, at.y + corners[i].y, corners[i].w, corners[i].h}};
    }
    medal_squares(squares);
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_badges_glass)};
    int count = 1 + UI_BadgesLeft(&pages[1]);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(squares)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(cells)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = medals, .child_count = held};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(rows)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(cursor)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_badges_medal)};
    if (!shown.medal[s_medal]) {
        pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_badges_empty)};
    }
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_badges_widen, .chrome = PAGE_CHROME_BADGES, .children = pages,
                      .child_count = count};
    *focus_id = BADGES_ID_MEDAL_FIRST + s_medal;
    return &root;
}

/* ---- words --------------------------------------------------------------------------------------------------------- */

/**
 * Takes the next of a ring of buffers, so one frame can hold several live words.
 * @return The buffer, valid for the next TRIALS_TEXT_SLOTS calls.
 */
static char *trials_slot(void) {
    static char ring[TRIALS_TEXT_SLOTS][TRIALS_TEXT_SIZE];
    static int next;
    char *slot = ring[next];
    next = (next + 1) % TRIALS_TEXT_SLOTS;
    return slot;
}

/** One count of the Badges page. */
typedef struct BadgesRow {
    const char *key;
    int rom_id;
    int stat;
    int total; /* what the count is out of, 0 for a plain count */
} BadgesRow;

static const BadgesRow k_badges_rows[] = {{"badges.wins", ROM_TEXT_WINS, BADGES_STAT_WINS, 0},
                                          {"badges.kills", ROM_TEXT_KILLS, BADGES_STAT_KILLS, 0},
                                          {"badges.deaths", ROM_TEXT_DEATHS, BADGES_STAT_DEATHS, 0},
                                          {"badges.medals", ROM_TEXT_MEDALS, BADGES_STAT_MEDALS, BADGES_MEDAL_TOTAL},
                                          {"badges.icons", ROM_TEXT_ICONS, BADGES_STAT_ICONS, BADGES_ICON_TOTAL}};

const char *UI_BadgesWords(const char *key) {
    BadgesPlayer shown;
    int player = 0;
    if (G_BadgesChoices(&player) != MOTECH_OK || G_BadgesPlayer(player, &shown) != MOTECH_OK) {
        return nullptr;
    }
    if (strcmp(key, "badges.name") == 0) {
        char *slot = trials_slot();
        (void)snprintf(slot, TRIALS_TEXT_SIZE, "%.*s", (int)sizeof shown.name, shown.name);
        return slot;
    }
    if (strcmp(key, "badges.rank") == 0) {
        return shown.rank;
    }
    if (strcmp(key, "badges.dots") == 0) {
        return RomText(ROM_TEXT_FREE_SEAT);
    }
    if (strcmp(key, "badges.strap") == 0) {
        return RomText(ROM_TEXT_PLAYERS);
    }
    if (strcmp(key, "badges.title") == 0) {
        return "N64 MEDALS";
    }
    if (strcmp(key, "badges.medal") == 0) {
        return shown.medal[s_medal] ? G_BadgesMedalName(s_medal) : "";
    }
    for (size_t i = 0; i < sizeof k_badges_rows / sizeof k_badges_rows[0]; ++i) {
        const BadgesRow *row = &k_badges_rows[i];
        const size_t length = strlen(row->key);
        int value = 0;
        if (strncmp(key, row->key, length) != 0) {
            continue;
        }
        if (key[length] == '\0') {
            return RomText(row->rom_id);
        }
        if (strcmp(key + length, ".value") != 0 || G_BadgesStat(player, row->stat, &value) != MOTECH_OK) {
            return nullptr;
        }
        char *slot = trials_slot();
        (void)snprintf(slot, TRIALS_TEXT_SIZE, row->total ? "%d/%d" : "%d", value, row->total);
        return slot;
    }
    return nullptr;
}

/** One fixed word of a key. */
typedef struct TrialsWord {
    const char *key;
    int rom_id;
} TrialsWord;

static const TrialsWord trials_fixed[] = {
    {"trials.back", ROM_TEXT_GO_BACK},
    {"trials.ok", ROM_TEXT_GO_BACK},
    {"trials.quit.ask", ROM_TEXT_QUIT_GAME_ASK},
    {"trials.quit.no", ROM_TEXT_NO},
    {"trials.quit.yes", ROM_TEXT_YES},
};

/**
 * Words of one key of the notice, which the game decides.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key of another page.
 */
static const char *trials_notice_text(const char *key) {
    if (strcmp(key, "trials.notice.head") == 0) {
        return G_TrialsNotice().head;
    }
    return strcmp(key, "trials.notice.body") == 0 ? G_TrialsNotice().body : nullptr;
}

/**
 * Words of one key of any trials screen.
 * @param state Unused.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no trials screen knows, which the scene reports as an error.
 */
static const char *trials_text(void *state, const char *key) {
    (void)state;
    if (!key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof trials_fixed / sizeof trials_fixed[0]; ++i) {
        if (strcmp(key, trials_fixed[i].key) == 0) {
            return RomText(trials_fixed[i].rom_id);
        }
    }
    if (strcmp(key, "trials.name") == 0) {
        return G_TrialsName();
    }
    if (strcmp(key, "trials.goal") == 0) {
        return G_TrialsGoal();
    }
    if (strcmp(key, "trials.heading") == 0) {
        return G_TrialsHeading();
    }
    if (strcmp(key, "trials.strap") == 0) {
        return RomText(ROM_TEXT_OPTIONS);
    }
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strncmp(key, "badges.", 7) == 0) {
        return UI_BadgesWords(key);
    }
    return trials_notice_text(key);
}

/** The six screens of this slice, registered in owner order. */
static const UI_ScreenDef trials_defs[] = {
    {.owner = TRIALS_OWNER_CATALOG, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Trial catalog",
     .type = &UI_SCREEN_MAP,
     .build = trials_build_catalog, .text = trials_text},
    {.owner = TRIALS_OWNER_OPTIONS, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU,
     .name = "Trial map",
     .type = &UI_SCREEN_MAP, .build = trials_build_catalog, .text = trials_text},
    {.owner = BADGES_OWNER, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "N64 medals",
     .type = &UI_SCREEN_MEDALS,
     .build = trials_build_badges, .text = trials_text},
    {.owner = TRIALS_OWNER_SUBMENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Trials",
     .type = &UI_SCREEN_MENU,
     .build = trials_build_list, .text = trials_text},
    {.owner = TRIALS_OWNER_NOTICE, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_NOTICE,
     .name = "Trials input notice",
     .type = &UI_SCREEN_DIALOG, .build = trials_build_notice, .text = trials_text},
    {.owner = TRIALS_OWNER_QUIT, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_NOTICE, .name = "Trial map quit",
     .type = &UI_SCREEN_DIALOG, .build = trials_build_quit, .text = trials_text},
};

/**
 * Registers the six trials screens.
 * @behavior A refused registration is reported to stderr with the screen name and the status, never skipped silently.
 */
void UI_ScreensTrials(void) {
    for (size_t i = 0; i < sizeof trials_defs / sizeof trials_defs[0]; ++i) {
        const int status = UI_ScreenRegister(&trials_defs[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "trials screen %s refused, status %d\n", trials_defs[i].name, status);
        }
    }
}
