/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mode, map, match options and multiplayer screens as UI_Scene trees.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match_ids.h"
#include "motech/gamemode.h"
#include "ui/menu_transition.h"
#include "ui/screens/action_pair.h"
#include "ui/screens/console_page.h"
#include "ui/screens/graphic_row.h"
#include "ui/screens/map_graph.h"
#include "ui/screens/map_preview.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/mode_words.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/side_window.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_assets.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

/** One human and three bots until a Quickmatch or a Create Match counts others. */
static MatchState match_state = {.count = {.humans = 1, .bots = 3}};

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void) {
    return &match_state;
}

static const MwuiNode multiplayer_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_QUICKMATCH, .text_key = "match.multiplayer.quickmatch"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_VERSUS, .text_key = "match.multiplayer.versus"},
    {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode multiplayer_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(multiplayer_rows)};

/* ---- what the setup pages share ----------------------------------------------------------------------------------- */

/** The alpha of a picture that stands for the mode, and of an arrow without the cursor. One with the cursor pulses from 120 to 250. */
enum { HEAD_ALPHA = 250, ARROW_ALPHA_IDLE = 100 };
/** The middle of the glass between the console and the bar. */
static constexpr float GLASS_MIDDLE = 183.0f;
/** The width of the picture of the menu camera in cells: it is 4:3 and as tall as the page. */
enum { PICTURE_W = MWUI_PAGE_ROWS * 4 / 3 };
/** The middle of a model of a mode in that picture, in cells down, and how tall the model stands there. */
static constexpr float MODEL_Y = 38.5f, MODEL_H = 35.0f;
/** The middle of the windows of the left console, that of the model in the upper one of the match options, and the side of the totem
 * that stands there for a mode with no model. */
static constexpr float WINDOW_X = 51.0f, WINDOW_HEAD_Y = 42.0f, WINDOW_TOTEM = 34.0f;

/** The chrome of the match options page: the glass, the left console and the narrow bar. */
static const MwuiNode match_left[] = {PAGE_SETUP_LEFT("match.strap.title")};
/* The strap of the mode page and of the map page is a button, so its words name the input that presses it. */
static const MwuiNode setup_left[] = {PAGE_SETUP_LEFT("match.strap"), PAGE_STRAP_KEYCAP};
static const MwuiNode match_console[] = {PAGE_SETUP_CONSOLE(match_left)};
static const MwuiNode setup_console[] = {PAGE_SETUP_CONSOLE(setup_left)};
static const MwuiNode console_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(match_console)};
static const MwuiNode setup_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(setup_console)};

/** The parts of the lower window: the arena, and the shutter where there is none to show. */
static const MwuiNode window_arena[] = {SIDE_WINDOW_ARENA(MATCH_VIEW_ARENA)};
static const MwuiNode window_shutter[] = {SIDE_WINDOW_SHUTTER(0)};

/** The name of the question mark, which stands under its picture. */
static const char RANDOM_NAME[] = "=RANDOM";

/** Builds the lower window of the mode page: what the first player has done in the mode. */
static MwuiNode record_page(void) {
    static SideWindowPage page;
    static const SideWindowCount counts[] = {
        {"=PLAYED", "match.record.0"}, {"=WINS", "match.record.1"}, {"=KILLS", "match.record.2"}, {"=DEATHS", "match.record.3"}};
    static_assert(sizeof counts / sizeof counts[0] <= SIDE_WINDOW_COUNTS);
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddGlass(&page);
    SideWindow_AddCounts(&page, counts, (int)(sizeof counts / sizeof counts[0]));
    return SideWindow_Page(&page);
}

/** Builds the upper window of the mode page, and of the map page on an arena: how to win the mode. */
static MwuiNode goal_page(void) {
    static SideWindowPage page;
    static const char *const keys[MODE_GOAL_LINES] = {"match.goal.0", "match.goal.1", "match.goal.2", "match.goal.3"};
    SideWindow_Begin(&page, SIDE_WINDOW_UPPER);
    SideWindow_AddLines(&page, &(const SideWindowLines){.key = keys, .count = MODE_GOAL_LINES});
    return SideWindow_Page(&page);
}

/** The size of an arrow in cells. */
typedef struct ArrowSize {
    float w, h;
} ArrowSize;

/**
 * Builds a picture stretched over a box.
 * @param key The picture.
 * @param cells Its box.
 * @param alpha The draw alpha.
 * @return The node.
 */
static MwuiNode page_picture(const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells};
}

/**
 * Builds the two arrows of a row that turns, inside the ends of its box. They light up with the row.
 * @param row The row.
 * @param box Its box.
 * @param size The size of an arrow.
 * @param hold Where each stays when the page is wide.
 * @param out Receives the left one and the right one.
 */
static void build_arrows(int row, MwuiCells box, ArrowSize size, const MwuiHold hold[2], MwuiNode out[2]) {
    const float y = box.y + 0.5f * (box.h - size.h);
    out[0] = page_picture(UI_ART_ARROW_LEFT, (MwuiCells){box.x, y, size.w, size.h}, ARROW_ALPHA_IDLE);
    out[1] = page_picture(UI_ART_ARROW_RIGHT, (MwuiCells){box.x + box.w - size.w, y, size.w, size.h}, ARROW_ALPHA_IDLE);
    out[0].turns_back = row;
    out[1].turns_on = row;
    for (int i = 0; i < 2; i++) {
        out[i].id = row;
        out[i].hold = hold[i];
        out[i].pane = 1;
    }
}

/** Where the emblem of the mode stands in the lower window: the row of its middle, and how much larger its model is than on the options. */
typedef struct EmblemPlace {
    float y, size;
} EmblemPlace;

/** The emblem of a Gauntlet stands alone in the middle, as on the cartridge, and that of RANDOM over its name. */
static const EmblemPlace k_emblems[MATCH_ENTRY_ARENA] = {[MATCH_ENTRY_RANDOM] = {158.0f, 1.2f}, [MATCH_ENTRY_GAUNTLET] = {167.5f, 1.4f}};

/** How far the emblem of the mode is in, 0 to 1. */
static float s_emblem;

float UI_MatchEmblemShare(void) {
    return s_emblem;
}

/** Tells whether the entry is RANDOM or GAUNTLET, which have no one arena and show the emblem of the mode. */
static bool emblem_entry(void) {
    return match_state.entry < MATCH_ENTRY_ARENA;
}

/**
 * Builds the lower window of RANDOM and of GAUNTLET on the map page: bare glass, on it the totem of a mode that has no model, and under it
 * the name of RANDOM. The game draws a model. An alpha of 0 draws a picture whole, so there is none before the fade starts.
 * @return The page of the window.
 */
static MwuiNode emblem_page(void) {
    static SideWindowPage page;
    const EmblemPlace *place = &k_emblems[match_state.entry];
    const int alpha = (int)(s_emblem * (float)HEAD_ALPHA);
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddGlass(&page);
    if (match_state.mode.model < 0 && alpha > 0) {
        const float side = WINDOW_TOTEM * place->size;
        SideWindow_Add(&page, page_picture(UI_ASSETS_TOTEM_KEY, (MwuiCells){WINDOW_X - 0.5f * side, place->y - 0.5f * side, side, side}, alpha));
    }
    if (match_state.entry == MATCH_ENTRY_RANDOM) {
        SideWindow_AddCaption(&page, RANDOM_NAME);
    }
    return SideWindow_Page(&page);
}

/** Builds the lower window of RANDOM on the options, where the upper one has the emblem: the question mark of the grid over its name. */
static MwuiNode question_page(void) {
    static SideWindowPage page;
    static constexpr float ARCH_W = 32.5f, ARCH_H = 19.0f, MARK_W = 14.0f, MARK_H = 16.2f;
    const float middle = k_emblems[MATCH_ENTRY_RANDOM].y, left = WINDOW_X - 0.5f * ARCH_W;
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddGlass(&page);
    SideWindow_Add(&page, page_picture(UI_ART_ARCH_TOP, (MwuiCells){left, middle - ARCH_H, ARCH_W, ARCH_H}, HEAD_ALPHA));
    SideWindow_Add(&page, page_picture(UI_ART_ARCH_FOOT, (MwuiCells){left, middle, ARCH_W, ARCH_H}, HEAD_ALPHA));
    SideWindow_Add(&page, page_picture(UI_ASSETS_RANDOM_KEY,
                                       (MwuiCells){WINDOW_X - 0.5f * MARK_W, middle - 0.5f * MARK_H, MARK_W, MARK_H}, HEAD_ALPHA));
    SideWindow_AddCaption(&page, RANDOM_NAME);
    return SideWindow_Page(&page);
}

/** Builds the lower window of a pack arena whose plan is drawn. */
static MwuiNode plan_page(void) {
    static SideWindowPage page;
    SideWindow_Begin(&page, SIDE_WINDOW_LOWER);
    SideWindow_AddGlass(&page);
    SideWindow_Add(&page, (MwuiNode){.kind = MWUI_IMAGE, .text_key = match_state.plan, .fit = MWUI_FIT_CONTAIN, .cells = SIDE_WINDOW_LOWER_CELLS});
    return SideWindow_Page(&page);
}

/**
 * Picks the lower window of the options on an arena: the arena itself, the plan of a pack arena, or the shutter until that is drawn.
 * @return The page of the window.
 */
static MwuiNode arena_page(void) {
    if (match_state.packed && match_state.plan[0] != '\0') {
        return plan_page();
    }
    if (match_state.packed) {
        return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(window_shutter)};
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(window_arena)};
}

/** Picks the lower window of the options. A Gauntlet, whose emblem stands in the upper one, shows the shutter. */
static MwuiNode options_window(void) {
    if (match_state.entry == MATCH_ENTRY_RANDOM) {
        return question_page();
    }
    if (match_state.entry == MATCH_ENTRY_GAUNTLET) {
        return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(window_shutter)};
    }
    return arena_page();
}

/** Says who meets whom in the mode in force. */
static const char *sides_words(const MatchMode *mode) {
    return mode->sides ? RomText(ROM_TEXT_TEAM) : "FREE FOR ALL"; /* a port label: the cartridge names no match without teams */
}

/**
 * Builds the lower window of an arena on the map page: its preview, with the flight, or the plan of a pack arena once it is drawn.
 * @param out Receives the page of the window.
 * @return False for a mode whose teams have no words.
 */
static bool preview_page(MwuiNode *out) {
    const char *mode = ModeWords(match_state.mode.title);
    const MapPreviewPicture undrawn = match_state.packed ? MAP_PREVIEW_SHUTTER : MAP_PREVIEW_FLIGHT;
    MapPreview preview = {.name = match_state.arena, .mode = mode ? mode : "", .goal = sides_words(&match_state.mode), .picture = undrawn};
    if (match_state.packed && match_state.plan[0] != '\0') {
        preview.picture = MAP_PREVIEW_PLAN;
        preview.plan = match_state.plan;
    }
    if (!preview.goal) {
        return false;
    }
    *out = MapPreview_Build(&preview);
    return true;
}

/**
 * Tells whether the state names a mode with arenas and an entry of it, and says what is wrong when it does not.
 * @return True for a state the pages can show.
 */
static bool choice_valid(void) {
    const MatchState *match = &match_state;
    const bool mode = match->mode.title != nullptr && match->mode.model >= -1 && match->mode.model < MATCH_MODELS;
    const bool entry = match->entry >= 0 && match->entry < MATCH_ENTRY_ARENA + match->arenas;
    if (mode && entry && match->arenas > 0) {
        return true;
    }
    (void)fprintf(stderr, "match: type %d entry %d of %d arenas\n", match->mode.type, match->entry, match->arenas);
    return false;
}

/** Marks a node of the glass between the consoles, which is hidden while the doors move. */
static MwuiNode on_glass(MwuiNode node, MwuiHold hold) {
    node.pane = 1;
    node.hold = hold;
    return node;
}

/* ---- the mode page, screen 20 ------------------------------------------------------------------------------------- */

/** The row of the name of the mode, the height of the model on the glass and its middle, a small gap over the name. */
static constexpr float NAME_Y = 93.0f, HEAD_H = 58.0f;
static constexpr float HEAD_Y = NAME_Y - GRAPHIC_ROW_GAP / STEEL_GRID_PX - 0.5f * HEAD_H;
/** The row of the mode, which is as wide as the glass with an arrow at each end, the box of the name and those of the teams under both. */
static const MwuiCells k_mode_box = {103, 25, 162, 87}, k_sides_box = {115, 125, 137, 16}, k_sides_name = {128, 126, 111, STEEL_WAY_HIGH};
static constexpr float MODE_ARROW_LEFT = 106.0f, MODE_ARROW_RIGHT = 253.0f;
static const ArrowSize k_mode_arrow = {9.0f, 21.0f}, k_sides_arrow = {5.0f, 12.0f};
/** How much larger than the words of a page the name of the mode and that of its teams are at most. Longer words are as large as fits. */
static constexpr float NAME_LARGE = 2.6f, SIDES_LARGE = STEEL_WAY_LETTERS;

/**
 * Builds the model and the name of the mode between two arrows, and under them what it is played in. A mode that is played one way
 * alone has the words with no arrows and no row.
 * @return The page that holds them.
 */
static MwuiNode mode_choice(void) {
    static MwuiNode nodes[10];
    static MwuiStep steps[2];
    static const MwuiHold k_middle[2] = {MWUI_HOLD_CENTRE, MWUI_HOLD_CENTRE};
    const MwuiCells head = {GLASS_MIDDLE - 0.5f * HEAD_H, HEAD_Y - 0.5f * HEAD_H, HEAD_H, HEAD_H};
    const bool turns = !match_state.mode.fixed;
    int count = 0;

    steps[0] = (MwuiStep){.down = turns ? MATCH_ROW_SIDES : MATCH_ROW_CONTINUE};
    steps[1] = (MwuiStep){.up = MATCH_ROW_MODE, .down = MATCH_ROW_CONTINUE};
    GraphicRow_Build(&(const GraphicRow){.id = MATCH_ROW_MODE, .step = &steps[0], .box = k_mode_box, .graphic = head,
                                         .left = MODE_ARROW_LEFT, .right = MODE_ARROW_RIGHT, .arrow_w = k_mode_arrow.w,
                                         .arrow_h = k_mode_arrow.h, .spans = true},
                     &nodes[count]);
    count += GRAPHIC_ROW_NODES;
    if (match_state.mode.model < 0) {
        nodes[count++] = on_glass(page_picture(UI_ASSETS_TOTEM_KEY, head, HEAD_ALPHA), MWUI_HOLD_CENTRE);
    }
    nodes[count++] = on_glass((MwuiNode){.kind = MWUI_LABEL, .id = MATCH_ROW_MODE, .text_key = "match.mode", .bare = 1, .thin = 1,
                                         .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .letters = NAME_LARGE,
                                         .cells = GraphicRow_Caption(head, 97.0f, 173.0f, 18.0f)}, MWUI_HOLD_CENTRE);
    if (turns) {
        nodes[count++] = on_glass((MwuiNode){.kind = MWUI_CHOICE, .id = MATCH_ROW_SIDES, .bare = 1, .bar = MWUI_BAR_CURSOR,
                                             .step = &steps[1], .cells = k_sides_box},
                                  MWUI_HOLD_CENTRE);
        build_arrows(MATCH_ROW_SIDES, k_sides_box, k_sides_arrow, k_middle, &nodes[count]);
        count += 2;
    }
    nodes[count++] = on_glass((MwuiNode){.kind = MWUI_LABEL, .id = turns ? MATCH_ROW_SIDES : 0, .text_key = "match.sides", .bare = 1,
                                         .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                                         .letters = SIDES_LARGE, .cells = k_sides_name}, MWUI_HOLD_CENTRE);
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/**
 * Builds CONTINUE over GO BACK, and the button on the strap, which opens the options.
 * @return The page that holds them.
 */
static MwuiNode mode_actions(void) {
    static MwuiStep on;
    static const MwuiStep back = {.up = MATCH_ROW_CONTINUE}, strap = {.right = MATCH_ROW_CONTINUE};
    static MwuiNode nodes[ACTION_PAIR_NODES + 2];
    on = (MwuiStep){.up = match_state.mode.fixed ? MATCH_ROW_MODE : MATCH_ROW_SIDES, .down = MATCH_ROW_BACK, .left = MATCH_ROW_STRAP};
    ActionPair_Build(&(const ActionWay){MATCH_ROW_CONTINUE, "match.continue", &on}, &(const ActionWay){MATCH_ROW_BACK, "match.back", &back},
                     GLASS_MIDDLE, nodes);
    nodes[ACTION_PAIR_NODES] =
        (MwuiNode){.kind = MWUI_BUTTON, .id = MATCH_ROW_STRAP, .bare = 1, .bar = MWUI_BAR_PAGE, .strap = 1, .say = MWUI_SAY_STRAP,
                   .hold = MWUI_HOLD_LEFT, .step = &strap, .cells = {17, 104, 60, 14}};
    nodes[ACTION_PAIR_NODES + 1] = ConsoleStrap_Warm(MATCH_ROW_STRAP, CONSOLE_SIDE_LEFT);
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
}

/**
 * Builds the mode page.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on the mode.
 * @return The tree root, or nullptr for a state no match has.
 */
static const MwuiNode *build_mode(void *state, int *focus_id) {
    (void)state;
    static MwuiNode pages[5];
    static MwuiNode root;
    if (Setup_Prepare() != MOTECH_OK || !choice_valid()) {
        return nullptr;
    }
    const bool gone = *focus_id == MATCH_ROW_SIDES && match_state.mode.fixed;
    if (*focus_id == 0 || gone) {
        *focus_id = MATCH_ROW_MODE;
    }
    pages[0] = setup_page;
    pages[1] = record_page();
    pages[2] = goal_page();
    pages[3] = mode_choice();
    pages[4] = mode_actions();
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/* ---- the map page, screen 20048 ----------------------------------------------------------------------------------- */

/** The grid of arenas: its columns, the rows that show at once, how much larger than on the mission tree its rings are and its lines. */
enum { GRID_COLUMNS = 4, GRID_ROWS = 4 };
static constexpr float GRID_SIZE = 1.6f, GRID_LINE = 3.0f;
/** The cells the grid stands in the middle of, held to the console and to the bar, the most cells from one column to the next, the row of
 * its first line when it fills the glass and the way to the next. Two lines of a name and the glow of the chosen ring fit between two rows. */
static constexpr float GRID_LEFT = 103.0f, GRID_RIGHT = 267.0f, GRID_PITCH = 48.0f, GRID_Y = 34.0f, GRID_STEP = 38.0f;
/** The cells the right pair of columns stands further from the left one, which hold the question mark and its glow clear of the names
 * beside it. */
static constexpr float GRID_AISLE = 23.0f;
/** The pane a grid of more rows scrolls behind, and the rows its ends clear in. */
static constexpr float GRID_TOP = 19.0f, GRID_FOOT = 184.0f, GRID_SOFT = 8.0f;
/** The rows of the grid that are built past each end of those that show, for the cursor and the glide. */
enum { GRID_PAST = 2, GRID_BUILT_ROWS = GRID_ROWS + 2 * GRID_PAST, GRID_BUILT = GRID_BUILT_ROWS * GRID_COLUMNS };
/** The uprights of the maze, one between each pair of columns. */
enum { GRID_PAIRS = GRID_COLUMNS / 2 };
/** The name of an arena under its ring: its lines, the row of the first one, the way to the next and how large it is at most. */
enum { NAME_ROWS = 2, NAME_BYTES = MATCH_ARENA_NAME_CAPACITY + 1 };
static constexpr float NAME_UNDER = 10.0f, NAME_H = 9.0f, GRID_NAME_LETTERS = 1.0f;
/** A long line of a name. No name is drawn larger than this one fits its room, so all but the few longer ones are one size. */
static const char NAME_LONG[] = "BOTTLENECK";
/** The light of a name at rest and of the one of the arena chosen, which pulses with its ring. */
static constexpr float NAME_REST = 190.0f, NAME_CHOSEN = 255.0f;
/** GAUNTLET at the lower right corner of the glass and how large it is at most. */
static constexpr MwuiCells k_gauntlet = {201, 185, 62, 12};
static constexpr float WORDS_LARGE = 1.4f;

/** The first row of the grid that shows, on its way to the one it is aimed at, and the entry it was aimed at last. The wheel aims it at
 * other rows and leaves the entry. */
static MapGlide s_grid;
static int s_aimed;

/** Finds the cells the window has more than the menu grid. */
static float page_spare(void) {
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    return w > 0.0f && h > 0.0f ? mwui_square_columns(w, h, &k_console_widen) - (float)MWUI_PAGE_COLUMNS : 0.0f;
}

/** Counts the rows of the grid. */
static int grid_rows(void) {
    return (match_state.arenas + GRID_COLUMNS - 1) / GRID_COLUMNS;
}

/** Finds the row of the question mark, the middle one. */
static int middle_row(void) {
    return grid_rows() / 2;
}

/**
 * Finds the row id of the arena at a place of the grid.
 * @param column The column, 0 to GRID_COLUMNS - 1.
 * @param row The row.
 * @return The id of the last arena for a place after it, or 0 for a row the grid does not have.
 */
static int arena_row(int column, int row) {
    const int place = row * GRID_COLUMNS + column, last = match_state.arenas - 1;
    if (row < 0 || row >= grid_rows()) {
        return 0;
    }
    return MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + (place < last ? place : last);
}

/** Gives a row, or that of GAUNTLET under the last row of the grid. */
static int or_gauntlet(int row) {
    return row != 0 ? row : MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET;
}

/** The columns beside the question mark. */
enum { ASIDE_LEFT = GRID_COLUMNS / 2 - 1, ASIDE_RIGHT };

/** Finds the last column of a row that has an arena. */
static int last_column(int row) {
    const int last = match_state.arenas - 1 - row * GRID_COLUMNS;
    return last < GRID_COLUMNS - 1 ? last : GRID_COLUMNS - 1;
}

/** Finds the column on the left of the question mark, which a short row has nearer to its start. */
static int aside_left(void) {
    const int last = last_column(middle_row());
    return last < ASIDE_LEFT ? last : ASIDE_LEFT;
}

/** Names where the directions lead from an arena. Its row goes round, and the middle one through the question mark. */
static MwuiStep arena_step(int place) {
    const int column = place % GRID_COLUMNS, row = place / GRID_COLUMNS, ends = last_column(row);
    const int right = column < ends ? column + 1 : 0;
    const int left = column > 0 ? column - 1 : ends;
    MwuiStep step = {.right = arena_row(right, row), .left = arena_row(left, row),
                     .up = arena_row(column, row - 1), .down = or_gauntlet(arena_row(column, row + 1))};
    if (row == middle_row() && column == aside_left()) {
        step.right = MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM;
    } else if (row == middle_row() && column == ASIDE_RIGHT) {
        step.left = MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM;
    }
    return step;
}

/** Names where the directions lead from the question mark. */
static MwuiStep random_step(void) {
    const int row = middle_row(), right = last_column(row) >= ASIDE_RIGHT ? ASIDE_RIGHT : 0;
    return (MwuiStep){.right = arena_row(right, row), .left = arena_row(aside_left(), row), .up = arena_row(ASIDE_LEFT, row - 1),
                      .down = or_gauntlet(arena_row(ASIDE_LEFT, row + 1))};
}

/** Finds the last row the grid may start at. */
static float grid_end(void) {
    const int most = grid_rows() - GRID_ROWS;
    return most > 0 ? (float)most : 0.0f;
}

/** Aims the grid at the entry. A page that opens stands there at once with the entry in its middle, or at its end for GAUNTLET, which stands
 * under the last row. After that the grid moves only as far as brings a new entry into view, so an arena that is clicked stays under the
 * pointer, and an entry that stays leaves the grid where the wheel turned it. */
static void aim_grid(bool opens) {
    const int place = match_state.entry - MATCH_ENTRY_ARENA;
    const int row = place >= 0 ? place / GRID_COLUMNS : middle_row(), centred = row - GRID_ROWS / 2, lowest = row - GRID_ROWS + 1;
    const float end = grid_end();
    const bool gauntlet = match_state.entry == MATCH_ENTRY_GAUNTLET;
    if (opens) {
        s_grid.aim = gauntlet ? end : fminf(fmaxf((float)centred, 0.0f), end);
        s_grid.at = s_grid.aim;
    } else if (match_state.entry != s_aimed && !gauntlet) {
        s_grid.aim = fminf(fmaxf(s_grid.aim, (float)lowest), (float)row);
    }
    s_aimed = match_state.entry;
}

/** The grid as it stands now: its left end, the row its first line stands on, the cells from one column to the next, its first row that is
 * built and how many there are. */
typedef struct GridView {
    float left, top, pitch;
    int first, rows;
} GridView;

/** Finds how the grid stands now. */
static GridView grid_view(void) {
    const float top = floorf(s_grid.at);
    const int above = (int)top - GRID_PAST, first = above > 0 ? above : 0, rows = grid_rows(), left = rows - first;
    const float room = GRID_RIGHT - GRID_LEFT - GRID_AISLE + page_spare();
    const float pitch = fminf(room / (float)GRID_COLUMNS, GRID_PITCH);
    const int bare = rows < GRID_ROWS ? GRID_ROWS - rows : 0; /* a grid of few rows stands in the middle of the glass */
    return (GridView){.left = GRID_LEFT + 0.5f * (room - pitch * (float)GRID_COLUMNS), .top = GRID_Y + 0.5f * GRID_STEP * (float)bare, .pitch = pitch,
                      .first = first, .rows = left < GRID_BUILT_ROWS ? left : GRID_BUILT_ROWS};
}

/** Finds a point of the grid. A column may be between two. */
static MapPoint grid_point(const GridView *view, float column, int row) {
    const float aisle = GRID_AISLE * fminf(fmaxf(column - (float)ASIDE_LEFT, 0.0f), 1.0f);
    return (MapPoint){view->left + view->pitch * (column + 0.5f) + aisle, view->top + GRID_STEP * ((float)row - s_grid.at)};
}

/** Counts the arenas of a row. */
static int row_arenas(int row) {
    const int left = match_state.arenas - row * GRID_COLUMNS;
    return left < GRID_COLUMNS ? left : GRID_COLUMNS;
}

/** Adds a way between the last two places of a map, or between two others. */
static void add_way(MapGraph *map, MapLink *links, int from, int to) {
    links[map->links++] = (MapLink){.from = (int16_t)from, .to = (int16_t)to};
}

/**
 * Stands the question mark in the middle of its row, on the bar between the arenas beside it and on the upright from the row before.
 * @param view How the grid stands.
 * @param map The map, which counts what is added.
 * @param places Receives the place.
 * @param links Receives the ways.
 * @param first The place of the first arena of the row.
 * @param joint The place in the middle of the row before, -1 for none. Receives that of the question mark.
 */
static void lay_random(const GridView *view, MapGraph *map, MapPlace *places, MapLink *links, int first, int *joint) {
    static MwuiStep step;
    const int row = middle_row(), mark = map->places++;
    step = random_step();
    places[mark] = (MapPlace){.at = grid_point(view, 0.5f * (float)(ASIDE_LEFT + ASIDE_RIGHT), row), .look = MAP_LOOK_ARCHES,
                              .portrait = UI_ASSETS_RANDOM_KEY, .alpha = MAP_ALPHA_REST, .row = MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM, .step = &step};
    add_way(map, links, first + aside_left(), mark);
    if (last_column(row) >= ASIDE_RIGHT) {
        add_way(map, links, mark, first + ASIDE_RIGHT);
    }
    if (*joint >= 0) {
        add_way(map, links, *joint, mark);
    }
    *joint = mark;
}

/** Joins the bar of the row before or after the question mark to it by an upright. The arguments are those of lay_random. */
static void lay_beside_random(const GridView *view, int row, MapGraph *map, MapPlace *places, MapLink *links, int *joint) {
    const int middle = map->places++;
    places[middle] = (MapPlace){.at = grid_point(view, 0.5f * (float)(ASIDE_LEFT + ASIDE_RIGHT), row), .alpha = MAP_ALPHA_REST};
    if (*joint >= 0) {
        add_way(map, links, *joint, middle);
    }
    *joint = middle;
}

/**
 * Lays a row of the grid: a bar through each pair of its arenas, one between the pairs on every other row and beside the question mark,
 * and an upright from the middle of each pair to the row before. An arena alone in its pair hangs on the upright.
 * @param view How the grid stands.
 * @param row The row.
 * @param map The map, which counts what is added.
 * @param places Receives the places.
 * @param links Receives the ways.
 * @param joints The places of the uprights on the row before, and on this one after the call. The last one is that of the question mark,
 * -1 for none.
 */
static void lay_row(const GridView *view, int row, MapGraph *map, MapPlace *places, MapLink *links, int joints[GRID_PAIRS + 1]) {
    static MwuiStep steps[GRID_BUILT];
    const int arenas = row_arenas(row), first = map->places, apart = abs(row - middle_row());
    for (int column = 0; column < arenas; column++) {
        MwuiStep *step = &steps[(row - view->first) * GRID_COLUMNS + column];
        *step = arena_step(row * GRID_COLUMNS + column);
        places[map->places++] = (MapPlace){.at = grid_point(view, (float)column, row), .look = MAP_LOOK_RING, .alpha = MAP_ALPHA_REST,
                                           .row = arena_row(column, row), .step = step};
        const bool marked = apart == 0 && column == ASIDE_RIGHT; /* the question mark stands there */
        const bool joined = row % 2 == 0 || apart == 1, paired = column % 2 == 1; /* its pairs, and the two of one */
        const bool follows = joined ? column > 0 : paired;
        if (follows && !marked) {
            add_way(map, links, first + column - 1, first + column);
        }
    }
    for (int pair = 0; 2 * pair < arenas; pair++) {
        const int joint = map->places++;
        places[joint] = (MapPlace){.at = grid_point(view, 2.0f * (float)pair + 0.5f, row), .alpha = MAP_ALPHA_REST};
        if (2 * pair + 1 >= arenas && grid_rows() > 1) {
            add_way(map, links, first + 2 * pair, joint);
        }
        if (row > view->first) {
            add_way(map, links, joints[pair], joint);
        }
        joints[pair] = joint;
    }
    if (apart == 0) {
        lay_random(view, map, places, links, first, &joints[GRID_PAIRS]);
    } else if (apart == 1 && last_column(row) >= ASIDE_RIGHT) {
        lay_beside_random(view, row, map, places, links, &joints[GRID_PAIRS]);
    }
}

/**
 * Builds the grid of arenas: those of the cartridge in the order of the mission tree and those of the packs after them. More rows than
 * the glass holds scroll with the cursor.
 * @param pages Receives the pages of the map.
 * @return True for a grid that fits its nodes.
 */
static bool build_grid(MwuiNode pages[MAP_PAGES]) {
    enum { PLACES = GRID_BUILT + GRID_BUILT_ROWS * GRID_PAIRS + 3, LINKS = GRID_BUILT + 2 * GRID_BUILT_ROWS * GRID_PAIRS + 4 };
    static MwuiNode nodes[PLACES * MAP_PLACE_NODES + LINKS * MAP_LINK_NODES];
    MapPlace places[PLACES];
    MapLink links[LINKS];
    int joints[GRID_PAIRS + 1] = {[GRID_PAIRS] = -1};
    const GridView view = grid_view();
    MapGraph map = {.place = places, .link = links, .size = GRID_SIZE, .line = GRID_LINE, .lights = true, .hovers = true};
    if (grid_rows() > GRID_ROWS) {
        map.pane = (MwuiSoft){GRID_TOP, GRID_FOOT, GRID_SOFT};
    }
    for (int row = view.first; row < view.first + view.rows; row++) {
        lay_row(&view, row, &map, places, links, joints);
    }
    if (!MapGraph_Build(&map, nodes, sizeof nodes / sizeof nodes[0], pages)) {
        return false;
    }
    for (int i = 0; i < MAP_PAGES; i++) {
        pages[i].hold = MWUI_HOLD_LEFT; /* the places are spread over the glass already */
        MwuiNode *part = nodes + (pages[i].children - nodes);
        for (int n = 0; n < pages[i].child_count; n++) {
            part[n].pane = 1; /* and stay with it while the doors move */
        }
    }
    return true;
}

/** The longest name of an arena that stays in one line, in letters. */
enum { NAME_WHOLE = 10 };

/**
 * Parts a long name of an arena into lines, at the space that leaves the longer line the shortest.
 * @param name The name.
 * @param lines Receives the lines as literal keys.
 * @return How many there are.
 */
static int part_name(const char *name, char lines[NAME_ROWS][NAME_BYTES]) {
    const size_t length = strlen(name);
    size_t cut = 0, longest = length;
    for (size_t i = 1; length > NAME_WHOLE && i + 1 < length; i++) {
        const size_t right = length - i - 1, longer = i > right ? i : right;
        if (name[i] == ' ' && longer < longest) {
            cut = i;
            longest = longer;
        }
    }
    Com_Text(lines[0], NAME_BYTES, "%c%.*s", MWUI_LITERAL_PREFIX, (int)(cut > 0 ? cut : length), name);
    if (cut > 0) {
        Com_Text(lines[1], NAME_BYTES, "%c%s", MWUI_LITERAL_PREFIX, name + cut + 1);
    }
    return cut > 0 ? 2 : 1;
}

/** Builds the upper window of RANDOM and of GAUNTLET on the map page: which mode the arenas are for, a long name in two lines, and
 * whether teams play. */
static MwuiNode mode_page(void) {
    static SideWindowPage page;
    static char name[NAME_ROWS][NAME_BYTES];
    const char *keys[NAME_ROWS + 1] = {name[0], name[1]};
    const char *words = ModeWords(match_state.mode.title);
    int count = words ? part_name(words, name) : 0;
    keys[count++] = "match.sides";
    SideWindow_Begin(&page, SIDE_WINDOW_UPPER);
    SideWindow_AddLines(&page, &(const SideWindowLines){.key = keys, .count = count});
    return SideWindow_Page(&page);
}

/** Finds the light of a line of a name, which goes out before it reaches an end of the pane. */
static int name_light(float y, bool chosen) {
    const float in = fminf(y - GRID_TOP, GRID_FOOT - y - NAME_H) / GRID_SOFT;
    const float share = grid_rows() > GRID_ROWS ? fminf(fmaxf(in, 0.0f), 1.0f) : 1.0f;
    const float light = chosen ? NAME_CHOSEN : NAME_REST;
    return (int)(light * share);
}

/** Builds the names under the rings. The one of the arena chosen is a part of its row, so it lights up with the cursor. */
static MwuiNode grid_names(void) {
    static char words[GRID_BUILT][NAME_ROWS][NAME_BYTES];
    static MwuiNode nodes[GRID_BUILT * NAME_ROWS];
    const GridView view = grid_view();
    int count = 0;
    for (int i = 0; i < GRID_BUILT && view.first * GRID_COLUMNS + i < match_state.arenas; i++) {
        const int place = view.first * GRID_COLUMNS + i, column = place % GRID_COLUMNS, row = place / GRID_COLUMNS;
        const MapPoint at = grid_point(&view, (float)column, row);
        const int lines = part_name(G_MatchArenaName(place), words[i]);
        const bool chosen = match_state.entry == MATCH_ENTRY_ARENA + place;
        const int part_of = chosen ? arena_row(column, row) : 0;
        for (int line = 0; line < lines; line++) {
            const float y = at.y + NAME_UNDER + NAME_H * (float)line;
            const int light = name_light(y, chosen);
            if (light > 0) {
                nodes[count++] = on_glass((MwuiNode){.kind = MWUI_LABEL, .id = part_of, .text_key = words[i][line],
                                                     .bare = 1, .thin = 1, .fits = 1,
                                                     .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE,
                                                     .letters = GRID_NAME_LETTERS, .tall_as = NAME_LONG, .alpha = light,
                                                     .cells = {at.x - 0.5f * view.pitch + 1.0f, y, view.pitch - 2.0f, NAME_H}}, MWUI_HOLD_LEFT);
            }
        }
    }
    return (MwuiNode){.kind = MWUI_PAGE, .children = nodes, .child_count = count};
}

/** Finds the row of the grid that shows and is nearest to one that may be scrolled away. */
static int nearest_shown(int row) {
    const float top = roundf(s_grid.aim);
    const int first = (int)top, last = first + GRID_ROWS - 1;
    if (row < first) {
        return first;
    }
    return row < last ? row : last;
}

/**
 * Builds the stand in of the entry once the wheel has scrolled its row away: a button with no area that keeps the cursor. Every direction
 * leads from it to the arena nearest to it that shows.
 * @return The page, with nothing in it while the entry is built with the grid.
 */
static MwuiNode grid_away(void) {
    static MwuiStep step;
    static MwuiNode node;
    const GridView view = grid_view();
    const bool random = match_state.entry == MATCH_ENTRY_RANDOM;
    const int place = match_state.entry - MATCH_ENTRY_ARENA;
    const int row = random ? middle_row() : place / GRID_COLUMNS;
    const int column = random ? ASIDE_LEFT : place % GRID_COLUMNS;
    const bool built = row >= view.first && row < view.first + view.rows;
    if (built || match_state.entry == MATCH_ENTRY_GAUNTLET) {
        return (MwuiNode){.kind = MWUI_PAGE};
    }
    const int back = arena_row(column, nearest_shown(row));
    step = (MwuiStep){.up = back, .down = back, .left = back, .right = back};
    node = (MwuiNode){.kind = MWUI_BUTTON, .id = MATCH_ROW_ENTRY + match_state.entry, .bare = 1, .press = MWUI_PRESS_PICKS, .step = &step,
                      .cells = {view.left, row < view.first ? GRID_TOP : GRID_FOOT, 0.0f, 0.0f}};
    return (MwuiNode){.kind = MWUI_PAGE, .children = &node, .child_count = 1};
}

/** Builds GAUNTLET at the lower right corner of the glass. */
static MwuiNode grid_words(void) {
    enum { ROW = MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET };
    static MwuiStep step;
    static MwuiNode nodes[2];
    step = (MwuiStep){.left = MATCH_ROW_STRAP, .up = arena_row(GRID_COLUMNS - 1, nearest_shown(grid_rows() - 1))};
    nodes[0] = on_glass((MwuiNode){.kind = MWUI_BUTTON, .id = ROW, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = &step, .cells = k_gauntlet},
                        MWUI_HOLD_RIGHT);
    nodes[1] = on_glass((MwuiNode){.kind = MWUI_LABEL, .id = ROW, .text_key = "=GAUNTLET", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                                   .align = MWUI_ALIGN_RIGHT, .letters = WORDS_LARGE, .cells = k_gauntlet}, MWUI_HOLD_RIGHT);
    return (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
}

/**
 * Builds the map page. The entry chosen is the one the cursor went to last.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on the entry chosen.
 * @return The tree root, or nullptr for a state no match has.
 */
static const MwuiNode *build_maps(void *state, int *focus_id) {
    enum { PAGE_GRID = 3, PAGE_NAMES = PAGE_GRID + MAP_PAGES, PAGE_AWAY = PAGE_NAMES + 1, PAGE_WORD = PAGE_AWAY + 1,
           PAGE_ENDS = PAGE_WORD + 1, PAGE_COUNT = PAGE_ENDS + 1 };
    static MwuiStep strap;
    static MwuiNode ends[] = {
        PAGE_WORDS("match.arena", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 105, 186, 92, 12), /* left of GAUNTLET, on the glass */
        {.kind = MWUI_BUTTON, .id = MATCH_ROW_STRAP, .bare = 1, .bar = MWUI_BAR_PAGE, .strap = 1, .say = MWUI_SAY_STRAP,
         .hold = MWUI_HOLD_LEFT, .step = &strap, .cells = {17, 104, 60, 14}},
        {0}};
    static MwuiNode pages[PAGE_COUNT];
    static MwuiNode root;
    (void)state;
    if (Setup_Prepare() != MOTECH_OK || !choice_valid()) {
        return nullptr;
    }
    strap = (MwuiStep){.right = MATCH_ROW_ENTRY + match_state.entry};
    ends[sizeof ends / sizeof ends[0] - 1] = ConsoleStrap_Warm(MATCH_ROW_STRAP, CONSOLE_SIDE_LEFT);
    const bool opens = *focus_id == 0;
    if (opens || match_state.entry != s_aimed || !emblem_entry()) {
        s_emblem = 0.0f;
    }
    aim_grid(opens);
    if (opens) {
        *focus_id = MATCH_ROW_ENTRY + match_state.entry;
    }
    if (!build_grid(&pages[PAGE_GRID])) {
        (void)fprintf(stderr, "match: the grid of %d arenas does not fit its nodes\n", match_state.arenas);
        return nullptr;
    }
    pages[0] = setup_page;
    /* An arena has its preview under how to win. RANDOM and GAUNTLET have no one arena: their emblem stands under the mode, and their
     * name at the foot of the glass beside GAUNTLET, which the preview of an arena makes needless. */
    const bool emblem = emblem_entry();
    if (emblem) {
        pages[1] = emblem_page();
    } else if (!preview_page(&pages[1])) {
        (void)fprintf(stderr, "match: the teams of type %d have no words\n", match_state.mode.type);
        return nullptr;
    }
    pages[2] = emblem ? mode_page() : goal_page();
    pages[PAGE_NAMES] = grid_names();
    pages[PAGE_AWAY] = grid_away();
    pages[PAGE_WORD] = grid_words();
    const int unnamed = !emblem;
    pages[PAGE_ENDS] = (MwuiNode){.kind = MWUI_PAGE, .children = ends + unnamed, .child_count = (int)(sizeof ends / sizeof ends[0]) - unnamed};
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    root.chrome = PAGE_CHROME_MAPS;
    root.scrolls = MWUI_SCROLLS_UPRIGHT;
    return &root;
}

/** Fades the emblem of the mode in, as long as an arena takes to come through the glass. Tells whether it moved. */
static bool fade_emblem(double seconds) {
    if (!emblem_entry() || !(s_emblem < 1.0f)) {
        return false;
    }
    s_emblem = fminf(1.0f, s_emblem + (float)(seconds / MENU_ARENA_SECONDS));
    return true;
}

void UI_MatchMapScroll(int rows) {
    const float aim = fminf(fmaxf(roundf(s_grid.aim) + (float)rows, 0.0f), grid_end());
    if (aim != s_grid.aim) {
        s_grid.aim = aim;
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_SHIFT);
    }
}

int UI_MatchMapStep(double seconds) {
    if (UI_ScreenTop(UI_LAYER_MENU) != MATCH_SCREEN_MAPS || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK;
    }
    const bool glides = MapGlide_Step(&s_grid, seconds);
    const bool fades = fade_emblem(seconds);
    return glides || fades ? UI_ScreenRefresh(MATCH_SCREEN_MAPS) : MOTECH_OK;
}

/* ---- match options, screen 21 ----------------------------------------------------------------------------------- */

/** Bytes of the name of a mode played in teams, with its terminator. */
enum { MODE_NAME_BYTES = 40 };

/**
 * Names a mode of code/modes that is played in teams, as Blood Lust and Team Blood Lust are named.
 * @param title Its word key.
 * @param name Receives the name.
 * @return The name, or nullptr for a key without words or a name with no room.
 */
static const char *team_name(const char *title, char name[MODE_NAME_BYTES]) {
    const char *words = ModeWords(title);
    if (!words) {
        return nullptr;
    }
    const int length = snprintf(name, MODE_NAME_BYTES, "TEAM %s", words);
    return length > 0 && length < MODE_NAME_BYTES ? name : nullptr;
}

/** A row of the options page is the box that takes the cursor. Its words carry the id of the row and light up with it. */
#define OPTION_ROW(row, y)                                                                                              \
    {.kind = MWUI_CHOICE, .id = (row), .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {93, (y), 180, 12}}
#define OPTION_WORDS(row, key, place, x, y, w)                                                                          \
    {.kind = MWUI_LABEL, .id = (row), .text_key = (key), .bare = 1, .align = (place), .cells = {(x), (y), (w), 12}}
#define OPTION_LIMIT(limit, x, y, label, value, unit)                                                                   \
    OPTION_WORDS(MATCH_ROW_LIMIT + (limit), label, MWUI_ALIGN_LEFT, x, y, 66),                                          \
        OPTION_WORDS(MATCH_ROW_LIMIT + (limit), value, MWUI_ALIGN_RIGHT, 194, y, 22),                                   \
        OPTION_WORDS(MATCH_ROW_LIMIT + (limit), unit, MWUI_ALIGN_LEFT, 221, y, 40)

/** A limit slot that holds a rule of a mode. Its value is wider than a limit, as a time shows minutes and seconds. */
#define OPTION_RULE(slot, y, label, value)                                                                              \
    {OPTION_WORDS(MATCH_ROW_LIMIT + (slot), label, MWUI_ALIGN_RIGHT, 103, y, 82),                                       \
     OPTION_WORDS(MATCH_ROW_LIMIT + (slot), value, MWUI_ALIGN_CENTRE, 190, y, 40)}
/** An arrow beside a value that turns, as bright as the idle words of its row. It lights up with the row. The left one names
 * the row it turns back. */
#define OPTION_ARROW(row, back, art, x, y)                                                                              \
    {.kind = MWUI_IMAGE, .id = (row), .turns_back = (back), .text_key = (art), .fit = MWUI_FIT_STRETCH, .alpha = 100,   \
     .cells = {(x), (y) + 2, 3.5f, 7}}

/* The words of each row, placed in the row at the top of the page. The build moves them to theirs. */
static const MwuiNode options_limits[MATCH_LIMIT_COUNT][3] = {
    {OPTION_LIMIT(MATCH_LIMIT_FRAG, 121, 0, "match.options.frag", "match.options.value.0", "match.options.frags")},
    {OPTION_LIMIT(MATCH_LIMIT_TIME, 123, 0, "match.options.time", "match.options.value.1", "match.options.min")},
    {OPTION_LIMIT(MATCH_LIMIT_TAG, 128, 0, "match.options.tag", "match.options.value.2", "match.options.tags")},
    {OPTION_LIMIT(MATCH_LIMIT_FLAG, 121, 0, "match.options.flag", "match.options.value.3", "match.options.flags")},
};
static const MwuiNode options_rules[MATCH_LIMIT_COUNT][2] = {
    OPTION_RULE(0, 0, "match.options.rule.0", "match.options.set.0"),
    OPTION_RULE(1, 0, "match.options.rule.1", "match.options.set.1"),
    OPTION_RULE(2, 0, "match.options.rule.2", "match.options.set.2"),
    OPTION_RULE(3, 0, "match.options.rule.3", "match.options.set.3"),
};
static const MwuiNode options_friend[] = {
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend", MWUI_ALIGN_LEFT, 121, 0, 68),
    OPTION_WORDS(MATCH_ROW_KILL_FRIEND, "match.options.friend.value", MWUI_ALIGN_RIGHT, 195, 0, 22),
};

/* The name of the map on the glass, between the settings and START GAME. Under GO BACK the glass has no room for it. */
static const MwuiNode options_map = PAGE_WORDS("match.arena", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 105, 158, 160, 10);

/** The rows of the settings: the middle of the group, the cells from one row to the next with few of them and with many, and how
 * many are few. */
static constexpr float OPTION_MIDDLE = 85.0f, OPTION_PITCH = 22.5f, OPTION_PITCH_MANY = 18.0f;
enum { OPTION_FEW = 3 };

/**
 * Builds the multiplayer screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_multiplayer(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_QUICKMATCH;
    return &multiplayer_root;
}

/** The nodes of a table. */
#define NODES_OF(table) ((int)(sizeof(table) / sizeof(table)[0]))
/** The most settings of a page, the most words of one and the nodes the page has in every mode. */
enum {
    OPTION_SETTINGS = MATCH_LIMIT_COUNT + 1,
    OPTION_SETTING_NODES = NODES_OF(options_limits[0]) + 1,
    OPTION_NODES = OPTION_SETTINGS * OPTION_SETTING_NODES + ACTION_PAIR_NODES + 1
};

/** The nodes of the options page as it is built. */
typedef struct OptionNodes {
    MwuiNode node[OPTION_NODES];
    int count;
} OptionNodes;

/**
 * Adds a setting: the box that takes the cursor and its words.
 * @param page The page.
 * @param row The box, its id and kind.
 * @param words Its words, placed for the top of the page.
 * @param count How many there are.
 * @param y The row of the setting.
 */
static void add_setting(OptionNodes *page, MwuiNode row, const MwuiNode *words, int count, float y) {
    row.cells.y = y;
    page->node[page->count++] = row;
    for (int i = 0; i < count; i++) {
        MwuiNode *node = &page->node[page->count++];
        *node = words[i];
        node->cells.y += y;
    }
}

/** Tells whether the page has a row for a limit: every rule of a mode past the four, and the limits the match type plays to. */
static bool limit_shown(const MatchOptions *options, int limit) {
    return !options->limit_off[limit];
}

/** Counts the settings the mode in force has. */
static int setting_count(const MatchOptions *options) {
    int count = !options->friend_off;
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        count += limit_shown(options, i);
    }
    return count;
}

/**
 * Builds the settings of the mode in force around the middle of the glass, the name of the map under them and START GAME and GO
 * BACK at the foot.
 * @param options What the page shows.
 * @return The page that holds them.
 */
static MwuiNode option_page(const MatchOptions *options) {
    static OptionNodes page;
    const int settings = setting_count(options);
    const float pitch = settings > OPTION_FEW ? OPTION_PITCH_MANY : OPTION_PITCH;
    float y = OPTION_MIDDLE - 0.5f * pitch * (float)(settings - 1) - 6.0f; /* a row is twelve cells high */

    page.count = 0;
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        if (!limit_shown(options, i)) {
            continue;
        }
        const bool ruled = options->rule[i] != nullptr;
        const MwuiNode *words = ruled ? options_rules[i] : options_limits[i];
        const int count = ruled ? NODES_OF(options_rules[i]) : NODES_OF(options_limits[i]);
        add_setting(&page, (MwuiNode)OPTION_ROW(MATCH_ROW_LIMIT + i, 0), words, count, y);
        y += pitch;
    }
    if (!options->friend_off) {
        add_setting(&page, (MwuiNode)OPTION_ROW(MATCH_ROW_KILL_FRIEND, 0), options_friend, NODES_OF(options_friend), y);
    }
    ActionPair_Build(&(const ActionWay){MATCH_ROW_START, "match.options.start", nullptr},
                     &(const ActionWay){MATCH_ROW_BACK, "match.back", nullptr}, GLASS_MIDDLE, &page.node[page.count]);
    page.count += ACTION_PAIR_NODES;
    page.node[page.count++] = options_map;
    return (MwuiNode){.kind = MWUI_PAGE, .children = page.node, .child_count = page.count};
}

/** The lines of the name of a mode in the upper window, the rows under the head they stand in and the most cells from one to the next. */
enum { NAME_LINES = 3, NAME_LINE_BYTES = 16 };
static constexpr float NAME_TOP = 57.0f, NAME_FOOT = 90.0f, NAME_PITCH = 12.0f;

/**
 * Builds the upper bay of the options: under the head of the mode, which the game draws, its name with a word to a line. A mode
 * with no head of its own has the faint one.
 * @param options What the page shows.
 * @return The page that holds it.
 */
static MwuiNode name_page(const MatchOptions *options) {
    static char lines[NAME_LINES][NAME_LINE_BYTES];
    static SideWindowPage page;
    static const char *const keys[NAME_LINES] = {lines[0], lines[1], lines[2]};
    static char name[MODE_NAME_BYTES];
    const char *words = options->teamed ? team_name(options->mode, name) : ModeWords(options->mode);
    int used = 0;
    while (words && *words != '\0' && used < NAME_LINES) {
        /* The last line takes the rest. THE goes with the word after it. */
        const bool article = strncmp(words, "THE ", 4) == 0 || strncmp(words, "OF ", 3) == 0;
        const size_t from = article ? strcspn(words, " ") + 1 : 0;
        const size_t length = used + 1 < NAME_LINES ? from + strcspn(words + from, " ") : strlen(words);
        Com_Text(lines[used++], NAME_LINE_BYTES, "=%.*s", (int)length, words);
        words += length;
        words += *words == ' ';
    }
    SideWindow_Begin(&page, SIDE_WINDOW_UPPER);
    if (options->model < 0) {
        const MwuiCells head = {WINDOW_X - 0.5f * WINDOW_TOTEM, WINDOW_HEAD_Y - 0.5f * WINDOW_TOTEM, WINDOW_TOTEM, WINDOW_TOTEM};
        SideWindow_Add(&page, page_picture(UI_ASSETS_TOTEM_KEY, head, HEAD_ALPHA));
    }
    SideWindow_AddLines(&page, &(const SideWindowLines){.key = keys, .count = used, .top = NAME_TOP, .bottom = NAME_FOOT, .pitch = NAME_PITCH});
    return SideWindow_Page(&page);
}

/**
 * Builds the match options screen tree.
 * @param state The MatchState of the screens.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on START GAME.
 * @return The tree root.
 */
static const MwuiNode *build_options(void *state, int *focus_id) {
    const MatchState *match = state;
    static MwuiNode pages[4];
    static MwuiNode root;
    if (*focus_id == 0) {
        *focus_id = MATCH_ROW_START;
    }
    pages[0] = console_page;
    pages[1] = options_window();
    pages[2] = name_page(&match->options);
    pages[3] = option_page(&match->options);
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/** One fixed word of a match setup screen. */
typedef struct MatchWord {
    const char *key;
    int rom_id;       /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text; /* the port label, only when rom_id is 0 */
} MatchWord;

static const MatchWord match_words[] = {
    {"match.back", ROM_TEXT_GO_BACK, nullptr},
    {"match.continue", ROM_TEXT_CONTINUE, nullptr},
    /* Port literals below: the cartridge has no Create Match or Quickmatch string. */
    /* Create Match row of the multiplayer menu. */
    {"match.multiplayer.versus", 0, "Create Match"},
    /* Quickmatch row of the multiplayer menu. */
    {"match.multiplayer.quickmatch", 0, "Quickmatch"},
    {"match.options.frag", ROM_TEXT_FRAG_LIMIT, nullptr},
    {"match.options.time", ROM_TEXT_TIME_LIMIT, nullptr},
    {"match.options.tag", ROM_TEXT_TAG_LIMIT, nullptr},
    {"match.options.flag", ROM_TEXT_FLAG_LIMIT, nullptr},
    {"match.options.frags", ROM_TEXT_FRAGS, nullptr},
    {"match.options.min", ROM_TEXT_MIN, nullptr},
    {"match.options.tags", ROM_TEXT_TAGS, nullptr},
    {"match.options.flags", ROM_TEXT_FLAGS, nullptr},
    {"match.options.friend", ROM_TEXT_KILL_FRIEND, nullptr},
    {"match.options.start", ROM_TEXT_START_GAME, nullptr},
};

/**
 * Reads the slot at the end of a key.
 * @param key The key.
 * @param head What stands before the slot.
 * @return The slot, or -1 for another key or a slot the page does not have.
 */
static int slot_of(const char *key, const char *head) {
    const size_t length = strlen(head);
    if (strncmp(key, head, length) != 0) {
        return -1;
    }
    const int slot = key[length] - '0';
    return slot >= 0 && slot < MATCH_LIMIT_COUNT && key[length + 1] == '\0' ? slot : -1;
}

/**
 * Answers the value of a rule of a mode: a time as minutes and seconds, where 0 is no limit, or the plain number.
 * @param options The rules.
 * @param slot The slot of the rule.
 * @return The words, or nullptr for a slot with no rule or a value that does not fit.
 */
static const char *rule_value(const MatchOptions *options, int slot) {
    static char values[MATCH_LIMIT_COUNT][24];
    const int value = options->limit[slot];
    const uint32_t kind = options->rule_kind[slot];

    if (!options->rule[slot]) {
        return nullptr;
    }
    const bool time = kind == MOTECH_GAME_RULE_SECONDS || kind == MOTECH_GAME_RULE_HOLD_SECONDS;
    if (time && value == 0) {
        return "OFF";
    }
    const int length = time ? snprintf(values[slot], sizeof values[slot], "%d:%02d", value / 60, value % 60)
                            : snprintf(values[slot], sizeof values[slot], "%d", value);
    return length > 0 && (size_t)length < sizeof values[slot] ? values[slot] : nullptr;
}

/**
 * Answers the words of a value of the match options screen.
 * @param options The rules.
 * @param key The text key after "match.options.".
 * @return The words, or nullptr for a key that names no value or a value out of range.
 */
static const char *option_value(const MatchOptions *options, const char *key) {
    /* Room for any int with its sign, so a number is never cut. */
    static char limits[MATCH_LIMIT_COUNT][12];

    const int limit = slot_of(key, "value."), rule = slot_of(key, "rule."), set = slot_of(key, "set.");
    if (limit >= 0) {
        Com_Text(limits[limit], sizeof limits[limit], "%d", options->limit[limit]);
        return limits[limit];
    }
    if (rule >= 0) {
        return ModeWords(options->rule[rule]);
    }
    if (set >= 0) {
        return rule_value(options, set);
    }
    if (strcmp(key, "friend.value") == 0) {
        return RomText(options->kill_friend ? ROM_TEXT_YES : ROM_TEXT_NO);
    }
    return nullptr;
}

/**
 * Answers the words of a strap: with the keycap of the input that presses it on the mode and the map page, or alone.
 * @param key The text key.
 * @return The words, or nullptr for another key or a keycap that does not read.
 */
static const char *strap_words(const char *key) {
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strcmp(key, "match.strap") == 0 || strcmp(key, "match.strap.title") == 0) {
        return RomText(ROM_TEXT_OPTIONS);
    }
    return nullptr;
}

/**
 * Answers the words of what the first player has done in the mode.
 * @param record The numbers.
 * @param key The text key.
 * @return The words, or nullptr for another key.
 */
static const char *record_words(const MatchRecord *record, const char *key) {
    static char number[sizeof "4294967295"];
    const uint32_t counts[] = {record->matches, record->wins, record->kills, record->deaths};
    const int slot = slot_of(key, "match.record.");
    if (slot < 0 || (size_t)slot >= sizeof counts / sizeof counts[0]) {
        return nullptr;
    }
    Com_Text(number, sizeof number, "%u", counts[slot]);
    return number;
}

/**
 * Answers the words of every match setup screen.
 * @param state The MatchState of the screens.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no screen of this slice names.
 */
static const char *match_text(void *state, const char *key) {
    const MatchState *match = state;

    if (!key) {
        return nullptr;
    }
    const char *strap = strap_words(key);
    if (strap) {
        return strap;
    }
    const char *done = record_words(&match->record, key);
    if (done) {
        return done;
    }
    const int goal = slot_of(key, "match.goal.");
    if (goal >= 0) {
        return ModeGoal(match->mode.goal, goal);
    }
    if (strncmp(key, "match.options.", 14) == 0) {
        const char *value = option_value(&match->options, key + 14);
        if (value) {
            return value;
        }
    }
    if (strcmp(key, "match.mode") == 0) {
        return ModeWords(match->mode.title);
    }
    if (strcmp(key, "match.sides") == 0) {
        return sides_words(&match->mode);
    }
    if (strcmp(key, "match.arena") == 0) {
        return memchr(match->arena, '\0', sizeof match->arena) ? match->arena : nullptr;
    }
    for (size_t i = 0; i < sizeof match_words / sizeof match_words[0]; i++) {
        if (strcmp(key, match_words[i].key) == 0) {
            return match_words[i].rom_id ? RomText(match_words[i].rom_id) : match_words[i].text;
        }
    }
    return nullptr;
}

/**
 * Finds the box of the picture of the menu camera that stands a model on a page: 4:3, with the middle of the model at a place.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param at The middle of the model in cells.
 * @param size How much larger the model stands than with a picture as tall as the page.
 * @param hold Where it stays when the page is wide.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
static int model_picture(float target_w, float target_h, MwuiCells at, float size, MwuiHold hold, MwuiRect *out) {
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    const MwuiCells picture = {at.x - 0.5f * size * (float)PICTURE_W, at.y - size * MODEL_Y, size * (float)PICTURE_W, size * (float)MWUI_PAGE_ROWS};
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_console_widen, picture, hold);
    return MOTECH_OK;
}

int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out) {
    return model_picture(target_w, target_h, (MwuiCells){.x = GLASS_MIDDLE, .y = HEAD_Y}, HEAD_H / MODEL_H, MWUI_HOLD_CENTRE, out);
}

int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out) {
    return model_picture(target_w, target_h, (MwuiCells){.x = WINDOW_X, .y = WINDOW_HEAD_Y}, 1.0f, MWUI_HOLD_LEFT, out);
}

int UI_MatchEmblemPicture(float target_w, float target_h, MwuiRect *out) {
    if (!emblem_entry()) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const EmblemPlace *place = &k_emblems[match_state.entry];
    return model_picture(target_w, target_h, (MwuiCells){.x = WINDOW_X, .y = place->y}, place->size, MWUI_HOLD_LEFT, out);
}

/**
 * Registers one match setup screen and stops the process on a refusal.
 * @param def Screen descriptor.
 */
static void match_register(const UI_ScreenDef *def) {
    int status = UI_ScreenRegister(def);

    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "match screen %d refused with status %d\n", def->owner, status);
        abort();
    }
}

/** Registers the mode, map, match options and multiplayer screens. */
void UI_ScreensMatch(void) {
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MODE, .type = &UI_SCREEN_CONSOLE,
                                         .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU,
                                         .name = "Mode select", .build = build_mode, .text = match_text,
                                         .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MAPS, .type = &UI_SCREEN_MAP,
                                         .backdrop = UI_BACKDROP_BLACK,
                                         .layer = UI_LAYER_MENU, .name = "Map select",
                                         .build = build_maps, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_OPTIONS, .type = &UI_SCREEN_CONSOLE,
                                         .backdrop = UI_BACKDROP_BLACK,
                                         .layer = UI_LAYER_MENU, .name = "Match options",
                                         .build = build_options, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MULTIPLAYER, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer",
                                         .build = build_multiplayer, .text = match_text, .state = &match_state});
}
