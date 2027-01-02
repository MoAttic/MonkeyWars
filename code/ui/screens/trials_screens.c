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
#include "ui/screens/map_preview.h"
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

/** The heading over the mission tree. Words lie over every picture of a page, so it ends short of the drawer in every window and shrinks to its
 * room. */
static const MwuiNode k_tree_words[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.heading", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE, .align = MWUI_ALIGN_LEFT,
     .fits = 1, .hold = MWUI_HOLD_CENTRE_RIGHT, .cells = {106, 8, TRIAL_DRAWER_LEFT - TRIAL_DRAWER_CLEAR - 106, 9}},
};

/** The pages of the tree screen from back to front. The map glides under the left console, so it comes before it. */
enum {
    TREE_GLASS,
    TREE_FOG, /* of a run alone, over the glass and under its map */
    TREE_FIRST,
    TREE_BLACK = TREE_FIRST + TRIAL_TREE_PAGES, /* what is behind the windows of the left console */
    TREE_STEEL,
    TREE_BAYS,
    TREE_PREVIEW, /* the stage under the cursor, in the lower of them, and empty beside two fighters */
    TREE_SHIELD, /* takes the pointer from the stages under the left console */
    TREE_WORDS,
    TREE_STRAP,
    TREE_DRAWER, /* over all the rest */
    TREE_PAGES = TREE_DRAWER + TRIAL_DRAWER_PAGES
};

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
 * Builds the strap of the left console. That of the mission tree opens the options. A run has its options in the drawer, so its strap pulls
 * the drawer out and hides it, and says what the next press does. Both words have one size.
 * @param run Whether the page is the map of a run.
 * @return The page.
 */
static MwuiNode build_strap(bool run) {
    static ConsoleStrapPage page;
    const ConsoleStrap options = {.text = RomText(ROM_TEXT_OPTIONS), .button = PAGE_STRAP_CAP_KEY, .id = TRIALS_ID_OPTIONS};
    const ConsoleStrap pull = {.text = TrialDrawer_IsOut() ? "HIDE" : "LOADOUT", .tall_as = "=LOADOUT", .button = PAGE_STRAP_CAP_KEY,
                               .id = TRIALS_ID_PULL, .beside = true};
    return ConsoleStrap_Build(run ? &pull : &options, CONSOLE_SIDE_LEFT, &page);
}

/**
 * Builds the fighters in the windows of the left console. The map glides under them too, so it is cut out of their windows.
 * @param catalog The map.
 * @return The page.
 */
static MwuiNode build_bays(const TrialsCatalog *catalog) {
    static MwuiNode bays[CONSOLE_CREW_NODES];
    const ConsoleCrew crew = {.id = {TRIALS_ID_VIEW_UPPER, TRIALS_ID_VIEW_SECOND}, .fighters = catalog->fighters, .wide = catalog->map != nullptr,
                              .floats = true, .loadout = &catalog->loadout};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bays, .child_count = ConsoleFrame_Crew(bays, &crew)};
}

/**
 * Builds the stages of a map and tells the drawer where the chosen one ends.
 * @param catalog The map.
 * @param pages Receives the pages of the stages.
 * @return The row of the chosen stage.
 */
static int build_stages(const TrialsCatalog *catalog, MwuiNode pages[TRIAL_TREE_PAGES]) {
    static_assert((int)TRIAL_MAP_PAGES == (int)TRIAL_TREE_PAGES, "the map of a run takes the pages of the tree");
    int stage = TRIALS_ID_LEVEL_FIRST + catalog->focus;
    if (catalog->map != nullptr) {
        stage = TrialMap_Build(catalog->map, pages);
    } else {
        TrialTree_Build(catalog, pages);
    }
    clear_stage(&pages[MAP_PAGE_ROWS], stage);
    return stage;
}

/**
 * Finds where the cursor stands: in the drawer while that is out and the same stage is chosen, and else on the stage. A drawer that asks about a
 * match takes the cursor as it comes out. The list of a run leaves it on the room until a step leads there. The pointer chooses a room from
 * the list too, so a cursor left in the list of the room before goes to the new one.
 * @param stage The row of the chosen stage.
 * @param focus The row the cursor was on.
 * @return The row.
 */
static int cursor_row(int stage, int focus) {
    static int shown_stage; /* the stage the page showed last */
    const bool stays = stage == shown_stage && TrialDrawer_IsOut() && TrialDrawerPage_Has(focus);
    shown_stage = stage;
    if (stays) {
        return focus;
    }
    return TrialDrawer_Asks() ? TRIALS_ID_ENTER : stage;
}

/**
 * Gives the mission tree or the map of a run and puts the cursor on the stage the game suggests, or in the drawer (cursor_row).
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, or nullptr when the game holds no mission tree.
 */
static const MwuiNode *trials_build_catalog(void *state, int *focus_id) {
    static MwuiNode pages[TREE_PAGES], root;
    TrialsCatalog catalog = {0};
    (void)state;
    if (G_TrialsCatalog(&catalog) != MOTECH_OK) {
        return nullptr;
    }
    const bool off_tree = catalog.focus < 0 || catalog.focus >= TRIALS_LEVEL_COUNT;
    if (off_tree && catalog.map == nullptr) {
        (void)fprintf(stderr, "trials: focus on trial %d\n", catalog.focus);
        return nullptr;
    }
    MwuiNode console[CONSOLE_FRAME_PAGES];
    static_assert(CONSOLE_FRAME_PAGES == 2, "the glass and the steel");
    static_assert(TRIAL_DRAWER_REST == (int)MWUI_PAGE_COLUMNS - CONSOLE_STEEL_LEFT - CONSOLE_REST_TRIM - CONSOLE_REST_RAIL,
                  "the map keeps clear of the edge where it is");
    ConsoleFrame_Console(CONSOLE_CLOSE_DRAWER, console);
    pages[TREE_GLASS] = console[0];
    pages[TREE_BLACK] = build_black();
    pages[TREE_STEEL] = console[1];
    pages[TREE_BAYS] = build_bays(&catalog);
    const MapPreview preview = {.name = G_TrialsName(), .mode = G_TrialsMode(), .goal = G_TrialsGoal(), .picture = MAP_PREVIEW_FLIGHT};
    if (preview.goal == nullptr) {
        (void)fprintf(stderr, "trials: the trial under the cursor has no preset\n");
        return nullptr;
    }
    const bool pair = catalog.fighters == TRIALS_FIGHTERS;
    pages[TREE_PREVIEW] = pair ? (MwuiNode){.kind = MWUI_PAGE} : MapPreview_Build(&preview);
    pages[TREE_SHIELD] = build_shield();
    int page = TREE_DRAWER;
    pages[TREE_WORDS] = catalog.map != nullptr ? TrialMap_Heading(&catalog.map->tally, catalog.fighters)
                                               : (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_tree_words)};
    pages[TREE_STRAP] = build_strap(catalog.map != nullptr);
    const int stage = build_stages(&catalog, &pages[TREE_FIRST]);
    pages[TREE_FOG] = catalog.map != nullptr ? TrialMap_Fog() : (MwuiNode){.kind = MWUI_PAGE};
    *focus_id = cursor_row(stage, *focus_id);
    if (TrialDrawer_Shows()) {
        pages[TREE_STEEL].child_count -= CONSOLE_REST_NODES; /* the drawer is that edge pulled out, and nothing lies under it */
        TrialDrawerPage_Build(stage, &preview, &pages[page]);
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
    NOTICE_LINE(0, "=A DIFFICULT CHALLENGE"), NOTICE_LINE(1, "=AN ENDLESS CLIMB"),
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
    if (strcmp(key, TRIAL_DRAWER_OPTIONS_KEY) == 0) {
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
