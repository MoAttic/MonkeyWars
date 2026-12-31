/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree, its quit question, the list and the notice of the Trials, and the intro of a new climb of The
 * Netherscape, as UI_Scene trees registered into the screen registry. The mission tree is a cartridge page: every box is in
 * cells of the menu grid, read from pages 10 and 15 of the menu resource archive.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/console_page.h"
#include "ui/screens/console_strap.h"
#include "ui/screens/map_graph.h"
#include "ui/screens/notice_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trial_drawer_page.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** Room for the words of one row. */
constexpr int TRIALS_TEXT_SIZE = 64;

/* ---- the mission tree, owners 10 and 15 -------------------------------------------------------------------------- */

/** The heading over the map. Words lie over every picture of a page, so it ends short of the drawer in every window and shrinks to
 * its room. */
static const MwuiNode k_tree_words[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.heading", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_LEFT,
     .fits = 1, .hold = MWUI_HOLD_CENTRE_RIGHT, .cells = {106, 8, TRIAL_DRAWER_LEFT - TRIAL_DRAWER_CLEAR - 106, 9}},
};

/** A frame of steel: its width in cells and its colours above and to the left and below and to the right. */
struct BarFrame {
    float width;
    uint32_t light, shade;
};
/** The sides of a frame. */
enum { BAR_SIDES = 4 };

/** The buttons on the steel bar under the map of a run, from the left. */
static const struct RunButton {
    int id;
    const char *words;
} k_run_buttons[] = {{TRIALS_ID_LOADOUT, "=LOADOUT"}, {TRIALS_ID_ITEMS, "=ITEMS"}, {TRIALS_ID_OPTIONS, "trials.strap"}};
enum { RUN_BUTTONS = sizeof k_run_buttons / sizeof k_run_buttons[0] };
/** The left end of the bar, held to the left where the drawer never is, its first row and its height, how far its buttons stand in
 * from its corners, how wide a button is at most, its height and the cells between two of them. */
static constexpr float RUN_LEFT = 104.0f, RUN_TOP = 202.5f, RUN_HIGH = 13.0f;
static constexpr float RUN_INSET = 1.5f, RUN_BUTTON_MOST = 38.0f, RUN_BUTTON_H = 10.0f, RUN_BUTTON_APART = 1.0f;
/** The steel of the bar and of a button: the frame of each and the face inside it. */
static const struct BarFrame k_run_frame = {0.6f, 0x69656A, 0x2A292B}, k_run_edge = {0.8f, 0xA29DA4, 0x3C3A3E};
static constexpr uint32_t RUN_PLATE = 0x3C3A3E, RUN_FACE = 0x565358;
/** The plate and the frame of the bar, and the face, the frame and the words of each button. */
enum { RUN_NODES = 1 + BAR_SIDES + RUN_BUTTONS * (1 + BAR_SIDES + 1) };

/** The pages of the tree screen from back to front. The map glides under the left console, so it comes before it. */
enum {
    TREE_GLASS,
    TREE_FIRST,
    TREE_BLACK = TREE_FIRST + TRIAL_TREE_PAGES, /* what is behind the windows of the left console */
    TREE_STEEL,
    TREE_BAYS,
    TREE_SHIELD, /* takes the pointer from the stages under the left console */
    TREE_WORDS,
    TREE_STRAP,
    TREE_MORE, /* the steel bar of a run, and the drawer over all the rest */
    TREE_PAGES = TREE_MORE + 1 + TRIAL_DRAWER_PAGES
};

/**
 * Builds a flat part of the bar. It comes with the glass, once the doors have shut.
 * @param cells Its box.
 * @param rgb Its colour.
 * @return The node.
 */
static MwuiNode bar_part(MwuiCells cells, uint32_t rgb) {
    return (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .pane = 1, .hold = MWUI_HOLD_LEFT, .cells = cells};
}

/**
 * Adds the four sides of a frame.
 * @param out The nodes.
 * @param count How many there are.
 * @param at The outer box of the frame.
 * @param frame Its width and colours.
 * @return The new count.
 */
static int add_bar_frame(MwuiNode *out, int count, MwuiCells at, const struct BarFrame *frame) {
    const float width = frame->width;
    out[count++] = bar_part((MwuiCells){at.x, at.y + at.h - width, at.w, width}, frame->shade);
    out[count++] = bar_part((MwuiCells){at.x + at.w - width, at.y, width, at.h}, frame->shade);
    out[count++] = bar_part((MwuiCells){at.x, at.y, at.w - width, width}, frame->light);
    out[count++] = bar_part((MwuiCells){at.x, at.y, width, at.h - width}, frame->light);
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

/** Finds how wide a button of the bar is: as wide as lets all of them stand beside the drawer. */
static float run_button_width(void) {
    static constexpr float GAPS = 2.0f * RUN_INSET + RUN_BUTTON_APART * (float)(RUN_BUTTONS - 1);
    const float drawer = TrialDrawer_Columns() - (float)MWUI_PAGE_COLUMNS + TRIAL_DRAWER_LEFT;
    return fminf((drawer - RUN_BUTTON_APART - RUN_LEFT - GAPS) / (float)RUN_BUTTONS, RUN_BUTTON_MOST);
}

/**
 * Builds the steel bar under the map of a run. Its buttons press at the first click and leave
 * the cursor on its room. Left and right step between them and up goes back to the room.
 * @param room The row of the room under the cursor.
 * @return The page.
 */
static MwuiNode build_run_bar(int room) {
    static MwuiNode nodes[RUN_NODES];
    static MwuiStep steps[RUN_BUTTONS];
    const float width = run_button_width(), step = width + RUN_BUTTON_APART;
    const MwuiCells bar = {RUN_LEFT, RUN_TOP, 2.0f * RUN_INSET + step * (float)RUN_BUTTONS - RUN_BUTTON_APART, RUN_HIGH};
    int count = 0;
    nodes[count++] = bar_part(bar, RUN_PLATE);
    count = add_bar_frame(nodes, count, bar, &k_run_frame);
    for (int i = 0; i < RUN_BUTTONS; i++) {
        const int id = k_run_buttons[i].id;
        const MwuiCells at = {bar.x + RUN_INSET + step * (float)i, bar.y + RUN_INSET, width, RUN_BUTTON_H};
        steps[i] = (MwuiStep){.up = room};
        if (i > 0) {
            steps[i].left = k_run_buttons[i - 1].id;
            steps[i - 1].right = id;
        }
        nodes[count++] = bar_part(at, RUN_FACE);
        count = add_bar_frame(nodes, count, at, &k_run_edge);
        nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = k_run_buttons[i].words, .bare = 1,
                                    .bar = MWUI_BAR_CURSOR, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,
                                    .align = MWUI_ALIGN_CENTRE, .letters = 1.0f,
                                    .strap = id == TRIALS_ID_OPTIONS, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .step = &steps[i],
                                    .pane = 1, .hold = MWUI_HOLD_LEFT, .cells = at};
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/** Builds the black behind the two windows of the left console, which hides the part of the map that glides under them. */
static MwuiNode build_black(void) {
    static const MwuiNode black[] = {{.kind = MWUI_FILL, .cells = SIDE_WINDOW_UPPER_CELLS}, {.kind = MWUI_FILL, .cells = SIDE_WINDOW_LOWER_CELLS}};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(black)};
}

/** Builds what takes the pointer over the left console while a part of the map may be under it. It does nothing itself. */
static MwuiNode build_shield(void) {
    static const MwuiNode shield[] = {{.kind = MWUI_BUTTON, .id = TRIALS_ID_CONSOLE, .bare = 1, .disabled = 1, .cells = {2, 2, 100, 217}}};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = shield, .child_count = TrialDrawer_Glide() > 0.0f};
}

/**
 * Tells the drawer where the chosen stage of a map ends. One behind an end of the pane has no box and leaves it as it was.
 * @param rows The rows of the map.
 * @param id The row of the stage.
 */
static void clear_stage(const MwuiNode *rows, int id) {
    for (int i = 0; i < rows->child_count; i++) {
        const MwuiCells at = rows->children[i].cells;
        if (rows->children[i].id == id && at.w > 0.0f) {
            TrialDrawer_Clear(at.x + at.w + TrialDrawer_Glide());
        }
    }
}

/**
 * Builds the strap of the left console. That of the mission tree opens the options. A run has its options on the steel bar, so its strap says
 * who plays, with the number in the round socket.
 * @param run Whether the page is the map of a run.
 * @param pair Whether two fighters play it.
 * @return The page.
 */
static MwuiNode build_strap(bool run, bool pair) {
    static ConsoleStrapPage page;
    const ConsoleStrap options = {.text = RomText(ROM_TEXT_OPTIONS), .button = PAGE_STRAP_CAP_KEY, .id = TRIALS_ID_OPTIONS};
    const ConsoleStrap one = {.text = "PLAYER", .button = "=1"}, two = {.text = "PLAYERS", .button = "=2"};
    const ConsoleStrap *players = pair ? &two : &one;
    return ConsoleStrap_Build(run ? players : &options, CONSOLE_SIDE_LEFT, &page);
}

/**
 * Gives the mission tree or the map of a run and puts the cursor on the stage the game suggests. On the steel bar of a run it
 * stays where it is, also while the map glides under it.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, or nullptr when the game holds no mission tree.
 */
static const MwuiNode *trials_build_catalog(void *state, int *focus_id) {
    enum { TREE_DARK_NODES = 2 }; /* no more than the second fighter and his rack take */
    static MwuiNode bays[2 + 2 * CONSOLE_RACK_NODES], pages[TREE_PAGES], root;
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
    /* The map glides under the fighters too, so it is cut out of their windows. The one the drawer leaves free is dark glass. */
    bays[count] = ConsoleFrame_Bay(TRIALS_ID_VIEW_UPPER, (MwuiCells)CONSOLE_BAY_FIGHTER);
    bays[count++].floats = 1;
    count = ConsoleFrame_Rack(bays, count, false, catalog.loadout[0].badge, catalog.loadout[0].badges);
    const bool pair = catalog.fighters == TRIALS_FIGHTERS;
    if (pair) {
        bays[count] = ConsoleFrame_Bay(TRIALS_ID_VIEW_LOWER, (MwuiCells)CONSOLE_BAY_SECOND);
        bays[count++].floats = 1;
        count = ConsoleFrame_Rack(bays, count, true, catalog.loadout[1].badge, catalog.loadout[1].badges);
    } else {
        static const MwuiNode dark[] = {SIDE_WINDOW_LOWER_GLASS};
        static_assert(sizeof dark / sizeof dark[0] <= TREE_DARK_NODES);
        count = ConsoleFrame_BayParts(bays, count, dark, sizeof dark / sizeof dark[0]);
    }
    MwuiNode console[CONSOLE_FRAME_PAGES];
    static_assert(CONSOLE_FRAME_PAGES == 2, "the glass and the steel");
    ConsoleFrame_Console(console);
    pages[TREE_GLASS] = console[0];
    pages[TREE_BLACK] = build_black();
    pages[TREE_STEEL] = console[1];
    pages[TREE_BAYS] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bays, .child_count = count};
    pages[TREE_SHIELD] = build_shield();
    static_assert((int)TRIAL_MAP_PAGES == (int)TRIAL_TREE_PAGES, "the map of a run takes the pages of the tree");
    int page = TREE_MORE;
    pages[TREE_WORDS] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_tree_words)};
    pages[TREE_STRAP] = build_strap(catalog.map != nullptr, pair);
    if (catalog.map != nullptr) {
        const int room = TrialMap_Build(catalog.map, &pages[TREE_FIRST]);
        clear_stage(&pages[TREE_FIRST + MAP_PAGE_ROWS], room);
        *focus_id = on_run_bar(*focus_id) ? *focus_id : room;
        pages[page++] = build_run_bar(room);
    } else {
        TrialTree_Build(&catalog, &pages[TREE_FIRST]);
        *focus_id = TRIALS_ID_LEVEL_FIRST + catalog.focus;
        clear_stage(&pages[TREE_FIRST + MAP_PAGE_ROWS], *focus_id);
    }
    if (TrialDrawer_Shows()) {
        const TrialDrawerWords words = {.name = G_TrialsName(), .mode = G_TrialsMode(), .goal = G_TrialsGoal()};
        if (words.goal == nullptr) {
            (void)fprintf(stderr, "trials: the trial under the cursor has no preset\n");
            return nullptr;
        }
        TrialDrawerPage_Build(&words, &pages[page]);
        page += TRIAL_DRAWER_PAGES;
    }
    root = (MwuiNode)PAGE_SETUP_ROOT(.children = pages, .child_count = page);
    root.square = PageConsoleWiden(true); /* the drawer has its room beside narrow bays */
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

/* The page the cartridge uses for its Rumble Pak notice: the console, its empty bays, the sentence and the prompt. */
static const MwuiNode intro_left[] = {SIDE_WINDOW_UPPER_GLASS, PAGE_CONSOLE_LEFT};
static const MwuiNode intro_console[] = {PAGE_SETUP_CONSOLE(intro_left)};
static const MwuiNode intro_bay[] = {SIDE_WINDOW_SHUTTER(0)};
static const MwuiNode intro_words[] = {
    PAGE_WORDS("=THE NETHERSCAPE", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 106, 8, 160, 9),
    NOTICE_LINE(0, "=A DIFFICULT CHALLENGE:"), NOTICE_LINE(1, "=AN ENDLESS CLIMB"),
    NOTICE_LINE(2, "=THROUGH WORLDS LOST"), NOTICE_LINE(3, "=TO OBLIVION."), NOTICE_PROMPT(TRIALS_ID_OK),
};

/**
 * Gives the intro of a new climb and focuses its prompt. Its strap is off.
 * @param state Unused.
 * @param focus_id Receives the prompt.
 * @return The root.
 */
static const MwuiNode *trials_build_intro(void *state, int *focus_id) {
    static ConsoleStrapPage strap;
    static MwuiNode pages[4], root;
    (void)state;
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(intro_console)};
    pages[1] = ConsoleStrap_Build(nullptr, CONSOLE_SIDE_LEFT, &strap);
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(intro_bay)};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(intro_words)};
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    *focus_id = TRIALS_ID_OK;
    return &root;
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
