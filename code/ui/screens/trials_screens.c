/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree, its quit question, the list and the notice of the Trials, and the intro of a new climb of The
 * Netherscape, as UI_Scene trees registered into the screen registry. The mission tree is a cartridge page: every box is in
 * cells of the menu grid, read from pages 10 and 15 of the menu resource archive.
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
#include "ui/screens/trial_box.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** Room for the words of one row. */
constexpr int TRIALS_TEXT_SIZE = 64;

/** The strap: its words, its keycap and the button the options input presses, which leaves the cursor where it stands. */
#define STRAP(key, row)                                                                                                 \
    PAGE_STRAP_WORDS(key), PAGE_STRAP_KEYCAP,                                                                           \
        {.kind = MWUI_BUTTON, .id = (row), .bare = 1, .bar = MWUI_BAR_CURSOR, .strap = 1, .press = MWUI_PRESS_KEEPS,    \
         .hold = MWUI_HOLD_LEFT, .cells = {15, 103, 62, 15}}

/* ---- the mission tree, owners 10 and 15 -------------------------------------------------------------------------- */

static const MwuiNode k_tree_words[] = {
    PAGE_WORDS("trials.heading", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
    PAGE_WORDS("trials.name", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 104, 204, 160, 9),
};

/** The words over the map of a run. The name and the mode of its room stand beside the steel bar under it. */
static const MwuiNode k_run_words[] = {
    PAGE_WORDS("trials.heading", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
};

/** A frame of steel: its width in cells and its colours above and to the left and below and to the right. */
struct BarFrame {
    float width;
    uint32_t light, shade;
};
/** The dark plate of the box of two fighters. */
static constexpr uint32_t BOX_PLATE = 0x141515;
/** The width of the one gold line around the box and around its picture, which is that of every gold line of the cartridge. */
static constexpr float BOX_LINE = 1.0f;
/** The sides of a frame, the parts of the plate around the picture and the layers of the window. */
enum { BAR_SIDES = 4, BOX_PLATES = 4, BOX_VIEW = 5, BOX_NODES = 2 * BAR_SIDES + BOX_PLATES + BOX_VIEW };

/** The name and the goal of the trial beside the picture, down from the top of the box. The name is as large as the box allows, and
 * both shrink to fit it. */
#define BOX_WORDS(key, bank_of_font, size, by, bh)                                                                      \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = (bank_of_font), .align = MWUI_ALIGN_LEFT,     \
     .letters = (size), .fits = 1, .hold = MWUI_HOLD_SPAN, .cells = {205, (by), 53, (bh)}}
static const MwuiNode k_box_words[] = {
    BOX_WORDS("trials.name", UI_FONT_STYLE_THIN_WHITE, 1.9f, 10, 18),
    BOX_WORDS("trials.goal", UI_FONT_STYLE_THIN_GOLD, 1.45f, 30.5f, 14),
};
enum { BOX_LINES = sizeof k_box_words / sizeof k_box_words[0] };

/** The strap of the mission tree, held with the left console. */
static const MwuiNode k_tree_strap[] = {STRAP("trials.strap", TRIALS_ID_OPTIONS)};

/** The strap of the map of a run, whose options stand on the steel bar: who plays, with the number in the round socket. */
#define RUN_STRAP(words, number)                                                                                        \
    PAGE_STRAP_WORDS(words),                                                                                            \
        {.kind = MWUI_LABEL, .text_key = (number), .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,              \
         .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_LEFT, .cells = PAGE_SOCKET_LEFT}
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
/** The words left of the bar: how large they are and their rows. The mode stands under the name, or alone in the middle. */
static const struct RunWords {
    float letters, y, h;
} k_run_name = {0.75f, 202.5f, 6.5f}, k_run_mode = {0.75f, 209.0f, 6.5f}, k_run_mode_alone = {1.0f, 204.0f, 9.0f};
/** The name and the mode of the room, the plate and the frame of the bar, and the face, the frame and the words of each button. */
enum { RUN_NODES = 2 + 1 + BAR_SIDES + RUN_BUTTONS * (1 + BAR_SIDES + 1) };

/** The pages of the tree screen: the console, the bays, the tree and the words. */
enum {
    TREE_BAYS = CONSOLE_FRAME_PAGES,
    TREE_FIRST = TREE_BAYS + 1,
    TREE_WORDS = TREE_FIRST + TRIAL_TREE_PAGES,
    TREE_STRAP = TREE_WORDS + 1,
    TREE_MORE = TREE_STRAP + 1, /* the steel bar of a run, and the box of two fighters over all the rest */
    TREE_PAGES = TREE_MORE + 2
};

/**
 * Builds a flat part of a bar or a box. It comes with the glass, once the doors have shut.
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
 * Builds words of the room left of the steel bar. They have the room between the bays, which widen with the window, and the bar,
 * and shrink to fit it.
 * @param key The key of the words.
 * @param bank The font.
 * @param at Their size and row.
 * @return The node.
 */
static MwuiNode run_words(const char *key, int bank, const struct RunWords *at) {
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .thin = 1, .bank = bank, .align = MWUI_ALIGN_LEFT,
                      .letters = at->letters, .fits = 1, .hold = MWUI_HOLD_SPAN, .grow = {.x = 1.0f, .w = -1.0f},
                      .cells = {104, at->y, 37, at->h}};
}

/**
 * Builds the steel bar under the map of a run, with what the room plays beside it. Its buttons press at the first click and leave the cursor on its room. Left and
 * right step between them and up goes back to the room.
 * @param room The row of the room under the cursor.
 * @param named True to show the name of the room beside the bar, which the box of two fighters shows for itself.
 * @return The page.
 */
static MwuiNode build_run_bar(int room, bool named) {
    static MwuiNode nodes[RUN_NODES];
    static MwuiStep steps[RUN_BUTTONS];
    int count = 0;
    if (named) {
        nodes[count++] = run_words("trials.name", UI_FONT_STYLE_THIN_WHITE, &k_run_name);
    }
    nodes[count++] = run_words("trials.mode", UI_FONT_STYLE_THIN_GOLD, named ? &k_run_mode : &k_run_mode_alone);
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
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = k_run_buttons[i].words, .bare = 1,
                                    .bar = MWUI_BAR_CURSOR, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,
                                    .align = MWUI_ALIGN_CENTRE, .letters = 1.0f,
                                    .strap = id == TRIALS_ID_OPTIONS, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .step = &steps[i],
                                    .pane = 1, .hold = MWUI_HOLD_RIGHT, .cells = at};
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Adds a gold line around a box, on its outer cells.
 * @param out The nodes.
 * @param count How many there are.
 * @param at The box.
 * @param hold The side of the window it stays at, or MWUI_HOLD_SPAN for a box that widens with the window.
 * @return The new count.
 */
static int add_gold_line(MwuiNode *out, int count, MwuiCells at, MwuiHold hold) {
    const int last = add_bar_frame(out, count, at, &(struct BarFrame){.width = BOX_LINE}, hold);
    for (int i = count; i < last; i++) {
        out[i].gold = 1;
    }
    return last;
}

/**
 * Builds the box of two fighters: one dark plate in a gold line and the window on the arena in another, which nothing lies over. No
 * part of it takes the pointer, so a click on it is one on the map under it.
 * @param words Receives the page of the words.
 * @return The page of the box.
 */
static MwuiNode build_box(MwuiNode *words) {
    static MwuiNode nodes[BOX_NODES], lines[BOX_LINES];
    const MwuiCells at = TrialBox_Shown(), view = TrialBox_Arena(at);
    const MwuiCells picture = {view.x - BOX_LINE, view.y - BOX_LINE, view.w + 2.0f * BOX_LINE, view.h + 2.0f * BOX_LINE};
    const float end = picture.x + picture.w, foot = picture.y + picture.h;
    int count = 0;
    nodes[count++] = bar_part((MwuiCells){at.x, at.y, picture.x - at.x, at.h}, MWUI_HOLD_LEFT, BOX_PLATE);
    nodes[count++] = bar_part((MwuiCells){picture.x, at.y, picture.w, picture.y - at.y}, MWUI_HOLD_LEFT, BOX_PLATE);
    nodes[count++] = bar_part((MwuiCells){picture.x, foot, picture.w, at.y + at.h - foot}, MWUI_HOLD_LEFT, BOX_PLATE);
    nodes[count++] = bar_part((MwuiCells){end, at.y, at.x + at.w - end, at.h}, MWUI_HOLD_SPAN, BOX_PLATE);
    count = add_gold_line(nodes, count, at, MWUI_HOLD_SPAN);
    count = add_gold_line(nodes, count, picture, MWUI_HOLD_LEFT);
    /* The window on the arena, and the empty glass that stands in it until the arena has a picture, as in a bay. */
    const MwuiNode layers[BOX_VIEW] = {
        {.kind = MWUI_VIEWPORT, .id = TRIALS_ID_VIEW_BAR, .window = MWUI_WINDOW_ARENA, .floats = 1},
        {.kind = MWUI_FILL, .waits = 1},
        {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .waits = 1},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA, .waits = 1},
        {.kind = MWUI_LABEL, .text_key = "=. . . .", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
         .align = MWUI_ALIGN_CENTRE, .waits = 1},
    };
    for (int i = 0; i < BOX_VIEW; i++) {
        nodes[count] = layers[i];
        nodes[count].pane = 1;
        nodes[count].hold = MWUI_HOLD_LEFT;
        nodes[count++].cells = view;
    }
    for (int i = 0; i < BOX_LINES; i++) {
        lines[i] = k_box_words[i];
        lines[i].cells.y += at.y;
    }
    *words = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(lines)};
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
    ConsoleFrame_Console(pages);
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
        TrialBox_Open(catalog.map != nullptr);
        pages[page++] = build_box(&pages[TREE_WORDS]);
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
 * Finds the row the list opens on.
 * @param list The list.
 * @return The entry chosen last, or the first one that can be chosen when that one is disabled, or Go Back when all are.
 */
static int first_list_row(const TrialsList *list) {
    if (!G_TrialsListDisabled(list->place)) {
        return TRIALS_ID_LIST_FIRST + list->place;
    }
    for (int i = 0; i < list->count; i++) {
        if (!G_TrialsListDisabled(i)) {
            return TRIALS_ID_LIST_FIRST + i;
        }
    }
    return TRIALS_ID_BACK;
}

/**
 * Builds the list of the Trials. A disabled entry keeps its place as a greyed row that takes no cursor. A list longer than the
 * page shows the rows around the cursor, so the entry before and after it is always a row.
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
        *focus_id = first_list_row(&list);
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
        rows[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = TRIALS_ID_LIST_FIRST + first + i, .text_key = keys[i],
                                  .disabled = G_TrialsListDisabled(first + i)};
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

/* ---- the intro of a new climb of The Netherscape, owner 20057 ------------------------------------------------------- */

/** One line of the intro, in the middle of the glass at the light of the Rumble Pak page. Its button is the prompt, which a
 * click anywhere presses. */
#define INTRO_LINE(node_kind, row, words, y)                                                                            \
    {.kind = (node_kind), .id = (row), .text_key = (words), .bare = 1, .caption = 1, .align = MWUI_ALIGN_CENTRE,        \
     .anywhere = (node_kind) == MWUI_BUTTON, .cells = {98, (y), 171, 12}}

/* The page the cartridge uses for its Rumble Pak notice: the console, its empty bays, the sentence and the prompt. */
static const MwuiNode intro_left[] = {PAGE_BAY_GLASS(18, 15, 66, 80), PAGE_CONSOLE_LEFT};
static const MwuiNode intro_console[] = {PAGE_SETUP_CONSOLE(intro_left)};
static const MwuiNode intro_bay[] = {PAGE_GAUNTLET_BAY};
static const MwuiNode intro_words[] = {
    PAGE_WORDS("=THE NETHERSCAPE", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
    INTRO_LINE(MWUI_LABEL, 0, "=FIGHT YOUR WAY TO ESCAPE", 65),
    INTRO_LINE(MWUI_LABEL, 0, "=AN ENDLESS GAUNTLET OF", 78),
    INTRO_LINE(MWUI_LABEL, 0, "=FRACTURED WORLDS.", 91),
    INTRO_LINE(MWUI_BUTTON, TRIALS_ID_OK, "=PRESS ANY BUTTON", 143),
    INTRO_LINE(MWUI_LABEL, 0, "=TO CONTINUE", 156),
};
static const MwuiNode intro_pages[] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(intro_console)},
                                       {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(intro_bay)},
                                       {.kind = MWUI_PAGE, .grow = PAGE_MIDDLE_GROWS, MWUI_CHILDREN(intro_words)}};
static const MwuiNode intro_root = PAGE_SETUP_ROOT(MWUI_CHILDREN(intro_pages));

/**
 * Gives the intro of a new climb and focuses its prompt.
 * @param state Unused.
 * @param focus_id Receives the prompt.
 * @return The constant root.
 */
static const MwuiNode *trials_build_intro(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_OK;
    return &intro_root;
}

/* ---- words --------------------------------------------------------------------------------------------------------- */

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
    if (strcmp(key, "trials.mode") == 0) {
        return G_TrialsMode();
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
    {.owner = TRIALS_OWNER_SUBMENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Trials",
     .type = &UI_SCREEN_MENU,
     .build = trials_build_list, .text = trials_text},
    {.owner = TRIALS_OWNER_NOTICE, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_NOTICE,
     .name = "Trials input notice",
     .type = &UI_SCREEN_DIALOG, .build = trials_build_notice, .text = trials_text},
    {.owner = TRIALS_OWNER_QUIT, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_NOTICE, .name = "Trial map quit",
     .type = &UI_SCREEN_DIALOG, .build = trials_build_quit, .text = trials_text},
    /* The steel notice sounds the landing as the page appears and the sweep as it is left. */
    {.owner = TRIALS_OWNER_INTRO, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Netherscape intro",
     .type = &UI_SCREEN_NOTICE_STEEL, .build = trials_build_intro, .text = trials_text},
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
