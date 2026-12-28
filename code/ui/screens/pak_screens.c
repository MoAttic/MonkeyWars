/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages of screens 19 and 29, built over the per player Controller Pak model.
 *
 * Every page covers the window: the lined rock, a steel bar across the middle, a steel square on the bar with lined rock inside
 * it, the boxed icon of the page above the square and the menu inside it. Every picture is a record of the menu archive of the
 * cartridge. The steel stands at once and the contents follow, as they do there. Nothing stands in the corners. A page places
 * its parts in the pixels of a 1920 by 1080 window, which the menu grid scales to any window.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak_shelf.h"
#include "motech/status.h"
#include "ui/screens/console_page.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

enum { MAX_NODES = 128, MAX_ROWS = 24, WORD_BYTES = 48, MESSAGE_LINES = 3, MESSAGE_LINE_CHARS = 26 };

/** The pixels of the reference window in one row of the menu grid, and its middle across. */
#define GRID_PX (1080.0f / (float)MWUI_PAGE_ROWS)
#define MIDDLE_PX 960.0f
/** The pixels of the reference window in one pixel of the menu font at its own scale, and the height of a capital in
 * font pixels, as the cartridge draws the menu. */
#define TEXEL_PX (4.5f * 320.0f / 284.0f)
#define CAP_TEXELS 8.0f
/** The half height of the box of a line in capitals: room for the line at the size asked, so only a narrow box shrinks it. */
#define BOX_HALF 0.9f

/** The colour of the hole of a tick box. */
enum { RGB_DARK = 0x040200 };
/** How strong the light behind the cursor is. */
enum { ALPHA_LIGHT = 56, ALPHA_CHOSEN = 28 };
/** How much the cartridge blends in, out of 255: the scanlines over the rock of these pages, the boxed icon above the square and
 * an icon beside an idle row, which is as strong as the words of one. */
enum { ALPHA_LINES = 97, ALPHA_EMBLEM = 148, ALPHA_ICON = 102 };

/** The window pixels of one pixel of the frame pictures, and the top of the frame. The two halves meet in the middle. */
#define FRAME_PX 7.44f
#define FRAME_TOP 176.0f
/** The pixels of the two halves: their size, the steel square from the middle to its outer side and the rows of the bar. */
enum { FRAME_WIDE = 150, FRAME_HIGH = 114, FRAME_HALF = 59, BAR_ROW = 46, BAR_ROWS = 22, GLOW_WIDE = 22 };
/** The rows of cells the glow takes, in two halves of the picture that begin on a light line as the scanlines do: its first row,
 * the rows of a half and the picture row the lower half begins at. The steel covers both ends. */
enum { GLOW_TOP = 38, GLOW_ROWS = 84, GLOW_LOWER = 26 };

/** The cells of a box of the frame, in its own pixels from the middle of the window and its top. */
#define FRAME_CELLS(x, y, w, h)                                                                                         \
    {0.5f * (float)MWUI_PAGE_COLUMNS + (x) * FRAME_PX / GRID_PX, (FRAME_TOP + (y) * FRAME_PX) / GRID_PX,                \
     (w) * FRAME_PX / GRID_PX, (h) * FRAME_PX / GRID_PX}

/** The nodes of one page. A page that closes and the one that follows it are drawn at once, so each keeps its own. */
typedef struct PageNodes {
    MwuiNode node[MAX_NODES];
    char words[MAX_NODES][WORD_BYTES];
    int count;
    MwuiStep step[MAX_ROWS];
    int steps;
    float light_left, light_right; /* the sides of the light behind a row in pixels, none for the box of the row */
    MwuiNode root;
} PageNodes;

static PageNodes s_pages[PAK_PAGE_COUNT];
static PageNodes *s_page;

static const MwuiWiden k_window = {.from = MWUI_PAGE_COLUMNS};

/**
 * Gives the cells of a box of the reference window.
 * @param x0 The left edge in pixels.
 * @param y0 The top edge.
 * @param x1 The right edge.
 * @param y1 The bottom edge.
 * @return The box on the menu grid.
 */
static MwuiCells px(float x0, float y0, float x1, float y1)
{
    return (MwuiCells){0.5f * (float)MWUI_PAGE_COLUMNS + (x0 - MIDDLE_PX) / GRID_PX, y0 / GRID_PX, (x1 - x0) / GRID_PX,
                       (y1 - y0) / GRID_PX};
}

/**
 * Appends one node to the page.
 * @param node The node.
 * @return The node in the page.
 */
static MwuiNode *add(MwuiNode node)
{
    if (s_page->count >= MAX_NODES) {
        (void)fprintf(stderr, "pak page: more than %d nodes\n", MAX_NODES);
        abort();
    }
    s_page->node[s_page->count] = node;
    return &s_page->node[s_page->count++];
}

/**
 * Appends a picture of the archive over a box.
 * @param key The record.
 * @param cells The box.
 * @param id The row the picture is a part of, or 0.
 * @param alpha How strong it is drawn while its row is not chosen, 0 for opaque.
 * @return The picture.
 */
static MwuiNode *add_picture(const char *key, MwuiCells cells, int id, int alpha)
{
    return add((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .id = id, .alpha = alpha,
                          .cells = cells});
}

/**
 * Appends a flat rectangle.
 * @param cells The box.
 * @param rgb The colour.
 * @param alpha The strength out of 255, 0 for opaque.
 * @return The fill.
 */
static MwuiNode *add_fill(MwuiCells cells, uint32_t rgb, int alpha)
{
    return add((MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = alpha, .cells = cells});
}

/** Appends a gold rectangle, in the gold of the lines and boxes of the archive. */
static MwuiNode *add_gold(MwuiCells cells, int alpha)
{
    return add((MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = alpha, .cells = cells});
}

/**
 * Appends one of the two upright arrows.
 * @param up True for the arrow that points up.
 * @param cells The box.
 */
static void add_arrow(bool up, MwuiCells cells)
{
    add_picture(UI_ART_ARROWS_UPRIGHT, cells, 0, 0)->part = (MwuiCells){0, up ? 0.0f : 6.0f, 10, 4};
}

/**
 * Appends a line of words or a row with words.
 * @param kind MWUI_LABEL or MWUI_BUTTON.
 * @param x0 The left edge of the box in pixels.
 * @param x1 The right edge.
 * @param middle The middle of the capitals.
 * @param cap The height of the capitals.
 * @param align Where the words stand in the box.
 * @param words The words.
 * @return The node.
 */
static MwuiNode *add_line(MwuiKind kind, float x0, float x1, float middle, float cap, MwuiAlign align, const char *words)
{
    const float half = BOX_HALF * cap;
    MwuiNode *node = add((MwuiNode){.kind = kind, .bare = 1, .shadow = 1, .letters = cap / (CAP_TEXELS * TEXEL_PX),
                                    .align = align, .cells = px(x0, middle - half, x1, middle + half)});
    char *held = s_page->words[s_page->count - 1];
    (void)snprintf(held, WORD_BYTES, "%c%s", MWUI_LITERAL_PREFIX, words);
    node->text_key = held;
    return node;
}

/** A line of words in the middle of the square. */
static MwuiNode *add_title(float middle, float cap, const char *words)
{
    return add_line(MWUI_LABEL, 590.0f, 1330.0f, middle, cap, MWUI_ALIGN_CENTRE, words);
}

/**
 * Appends a row with words in the middle of its box, greyed while it can do nothing.
 * @param id The row id.
 * @param x0 The left edge in pixels.
 * @param x1 The right edge.
 * @param middle The middle of the capitals.
 * @param cap The height of the capitals.
 * @param words The words.
 */
static void add_option(int id, float x0, float x1, float middle, float cap, const char *words)
{
    MwuiNode *row = add_line(MWUI_BUTTON, x0, x1, middle, cap, MWUI_ALIGN_CENTRE, words);
    row->id = id;
    row->disabled = !Pak_Can(id);
}

/** A row of no size: up or down from a row leads to it, and the model turns the move into a letter or a scroll. */
static void add_edge(int id)
{
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .bare = 1, .cells = px(MIDDLE_PX, 0.0f, MIDDLE_PX, 0.0f)});
}

/**
 * Appends a horizontal rule of the square.
 * @param x0 The left end in pixels.
 * @param x1 The right end.
 * @param y The top edge.
 * @param thick The thickness.
 */
static void add_rule(float x0, float x1, float y, float thick)
{
    (void)add_gold(px(x0, y, x1, y + thick), 0);
}

/**
 * Appends the player strip at the foot of the square: each controller with the player it has loaded, the one whose pak is
 * shown in the light. On the menu a press on another cell shows its pak.
 */
static void add_strip(void)
{
    static const char *const numbers[PAK_SLOTS] = {"1P", "2P", "3P", "4P"};
    static const char *const empty[PAK_SLOTS] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
    const PakState *s = Pak_State();
    add_rule(621.0f, 1299.0f, 868.0f, 3.0f);
    for (int i = 0; i < PAK_SLOTS; ++i) {
        const float x0 = 621.0f + 169.5f * (float)i, x1 = x0 + 169.5f;
        const char *loaded = Pak_LoadedName(i);
        const bool lit = i == s->slot || loaded;
        if (i > 0)
            (void)add_gold(px(x0, 884.0f, x0 + 2.0f, 944.0f), 120);
        if (i == s->slot)
            (void)add_gold(px(x0 + 30.0f, 878.0f, x1 - 30.0f, 912.0f), ALPHA_LIGHT);
        add_line(MWUI_LABEL, x0, x1, 895.0f, 17.0f, MWUI_ALIGN_CENTRE, numbers[i])->disabled = !lit;
        add_line(MWUI_LABEL, x0 + 6.0f, x1 - 6.0f, 930.0f, 19.0f, MWUI_ALIGN_CENTRE, loaded ? loaded : empty[i])->disabled =
            !lit;
        if (s->page == PAK_PAGE_MENU && i != s->slot)
            (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_SEAT + i, .bare = 1, .disabled = !Pak_Can(PAK_ID_SEAT + i),
                                 .cells = px(x0, 878.0f, x1, 950.0f)});
    }
}

/**
 * Appends a part of the page that stands from the first picture of the page to its last, while the contents come and go.
 * @param node The part.
 */
static void add_steady(MwuiNode node)
{
    node.stays = 1;
    (void)add(node);
}

/**
 * Appends a steady part of a picture of the frame.
 * @param key The record.
 * @param part The part of the picture in its own pixels.
 * @param cells The box.
 * @param hold Where the sides of the box stay in a wide window.
 */
static void add_steel(const char *key, MwuiCells part, MwuiCells cells, MwuiHold hold)
{
    add_steady((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .part = part, .cells = cells, .hold = hold});
}

/**
 * Appends the scanlines over a box. A box that begins on an even row runs on from the one above it.
 * @param cells The box.
 * @param hold Where its sides stay in a wide window.
 */
static void add_lines(MwuiCells cells, MwuiHold hold)
{
    add_steady((MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = ALPHA_LINES,
                          .cells = cells, .hold = hold});
}

/**
 * Appends the glow at one side of the square. The picture carries scanlines of its own, so one row of it takes one row of cells.
 * @param key The record.
 * @param x The left edge in cells.
 * @param w The width in cells.
 */
static void add_glow(const char *key, float x, float w)
{
    for (int lower = 0; lower < 2; ++lower)
        add_steady((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_LINES,
                              .part = {0, (float)(lower * GLOW_LOWER), GLOW_WIDE, GLOW_ROWS},
                              .cells = {x, (float)(GLOW_TOP + lower * GLOW_ROWS), w, GLOW_ROWS}});
}

/** Appends the scanlines over the whole window, with the glow in their place at the two sides of the square. */
static void add_lines_and_glow(void)
{
    const float columns = (float)MWUI_PAGE_COLUMNS, under = (float)(GLOW_TOP + 2 * GLOW_ROWS), rows = 2.0f * (float)GLOW_ROWS;
    const MwuiCells left = FRAME_CELLS(3 - FRAME_HALF, 0, GLOW_WIDE, 0);
    const float left_end = left.x + left.w, right = columns - left_end, right_end = columns - left.x;
    add_lines((MwuiCells){0, 0, columns, GLOW_TOP}, MWUI_HOLD_SPAN);
    add_lines((MwuiCells){0, GLOW_TOP, left.x, rows}, MWUI_HOLD_LEFT_CENTRE);
    add_lines((MwuiCells){left_end, GLOW_TOP, right - left_end, rows}, MWUI_HOLD_CENTRE);
    add_lines((MwuiCells){right_end, GLOW_TOP, left.x, rows}, MWUI_HOLD_CENTRE_RIGHT);
    add_lines((MwuiCells){0, under, columns, (float)MWUI_PAGE_ROWS - under}, MWUI_HOLD_SPAN);
    add_glow(UI_ART_PAK_GLOW_LEFT, left.x, left.w);
    add_glow(UI_ART_PAK_GLOW_RIGHT, right, left.w);
}

/**
 * Appends what every page wears: the rock, which the cartridge shades evenly from its middle row to black at the top and the
 * bottom, the scanlines, the steel with the glow at the two sides of the square, the boxed icon above it, the title over its
 * rule and the player strip. The bar runs on to the edges of a window wider than the pictures.
 * @param icon The record of the boxed icon.
 * @param title The words.
 */
static void page_begin(const char *icon, const char *title)
{
    const float columns = (float)MWUI_PAGE_COLUMNS, half = 0.5f * (float)MWUI_PAGE_ROWS;
    add_steady((MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = 1, .hold = MWUI_HOLD_SPAN, .cells = {0, 0, columns, half}});
    add_steady((MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = -1, .hold = MWUI_HOLD_SPAN, .cells = {0, half, columns, half}});
    add_lines_and_glow();
    const MwuiCells square = FRAME_CELLS(-FRAME_HALF, BAR_ROW, 2 * FRAME_HALF, BAR_ROWS);
    const MwuiCells bar = {1, BAR_ROW, 2, BAR_ROWS};
    add_steel(UI_ART_PAK_FRAME_LEFT, bar, (MwuiCells){0, square.y, square.x, square.h}, MWUI_HOLD_LEFT_CENTRE);
    add_steel(UI_ART_PAK_FRAME_LEFT, bar, (MwuiCells){square.x + square.w, square.y, square.x, square.h}, MWUI_HOLD_CENTRE_RIGHT);
    /* Each half goes without the dark column that ends its bar. */
    add_steel(UI_ART_PAK_FRAME_LEFT, (MwuiCells){1, 0, FRAME_WIDE - 1, FRAME_HIGH},
              (MwuiCells)FRAME_CELLS(1 - FRAME_WIDE, 0, FRAME_WIDE - 1, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_steel(UI_ART_PAK_FRAME_RIGHT, (MwuiCells){0, 0, FRAME_WIDE - 1, FRAME_HIGH},
              (MwuiCells)FRAME_CELLS(0, 0, FRAME_WIDE - 1, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_picture(icon, px(882.5f, 30.0f, 1037.5f, 154.0f), 0, ALPHA_EMBLEM);
    (void)add_title(260.0f, 34.0f, title);
    add_rule(621.0f, 1299.0f, 300.0f, 5.0f);
    add_strip();
}

/**
 * Tells whether a node is a row the cursor can stand on.
 * @param node A node of the page.
 * @return True for a button or a turned row that is not greyed.
 */
static bool is_row(const MwuiNode *node)
{
    const bool pressed = node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE;
    return pressed && !node->disabled;
}

/**
 * Finds the row of an id.
 * @param id The row.
 * @return The node, or nullptr for a row the page has not or has greyed.
 */
static MwuiNode *row_of(int id)
{
    for (int i = 0; i < s_page->count; ++i)
        if (s_page->node[i].id == id && is_row(&s_page->node[i]))
            return &s_page->node[i];
    return nullptr;
}

/**
 * Gives the named neighbours of a row, none until the page names them.
 * @param row The row.
 * @return Its steps.
 */
static MwuiStep *steps_of(MwuiNode *row)
{
    if (!row->step) {
        if (s_page->steps >= MAX_ROWS) {
            (void)fprintf(stderr, "pak page: more than %d rows\n", MAX_ROWS);
            abort();
        }
        s_page->step[s_page->steps] = (MwuiStep){0};
        row->step = &s_page->step[s_page->steps++];
    }
    return &s_page->step[row->step - s_page->step];
}

/**
 * Lets up and down walk some rows in order, past any that is greyed or not on the page.
 * @param ids The rows from the top.
 * @param count How many.
 */
static void walk(const int *ids, int count)
{
    MwuiNode *above = nullptr;
    for (int i = 0; i < count; ++i) {
        MwuiNode *row = row_of(ids[i]);
        if (!row)
            continue;
        MwuiStep *step = steps_of(row);
        if (above) {
            step->up = above->id;
            steps_of(above)->down = row->id;
        }
        above = row;
    }
}

/**
 * Lets left and right go between two rows of one line. A row beside one that is walked takes its way up.
 * @param left The left row.
 * @param right The right row.
 */
static void pair(int left, int right)
{
    MwuiNode *a = row_of(left), *b = row_of(right);
    if (!a || !b)
        return;
    steps_of(a)->right = right;
    steps_of(b)->left = left;
    if (!steps_of(b)->up)
        steps_of(b)->up = steps_of(a)->up;
    if (!steps_of(a)->up)
        steps_of(a)->up = steps_of(b)->up;
}

/**
 * Appends the tick box the cartridge draws beside a player: a thick gold square, filled for the loaded player.
 * @param left The left edge in pixels.
 * @param middle The middle of its row.
 * @param ticked True for the loaded player.
 * @param dim True for a greyed row.
 */
static void add_tick_box(float left, float middle, bool ticked, bool dim)
{
    const int alpha = dim ? 130 : 0;
    (void)add_gold(px(left, middle - 18.0f, left + 40.0f, middle + 16.0f), alpha);
    if (!ticked)
        (void)add_fill(px(left + 8.0f, middle - 10.0f, left + 32.0f, middle + 8.0f), RGB_DARK, 0);
}

/** Lets down from the foot of the menu lead to the cells of the player strip, left and right walk them and up lead back. */
static void walk_strip(void)
{
    MwuiNode *before = nullptr;
    for (int i = 0; i < PAK_SLOTS; ++i) {
        MwuiNode *cell = row_of(PAK_ID_SEAT + i);
        if (!cell)
            continue;
        steps_of(cell)->up = PAK_ID_BACK;
        if (before)
            pair(before->id, cell->id);
        else
            steps_of(row_of(PAK_ID_BACK))->down = cell->id;
        before = cell;
    }
    if (before && row_of(PAK_ID_CONTINUE))
        steps_of(row_of(PAK_ID_CONTINUE))->down = before->id;
}

/** Builds the menu: the things a pak is for, each beside its icon, over Back and, for a trial, Continue. */
static void page_menu(void)
{
    static const struct {
        int id;
        const char *icon, *words;
    } rows[] = {{PAK_ID_LOAD, UI_ART_PAK_LOAD, "LOAD PLAYERS"},
                {PAK_ID_CREATE, UI_ART_PAK_CREATE, "CREATE PLAYERS"},
                {PAK_ID_COPY, UI_ART_PAK_COPY, "COPY PLAYERS"},
                {PAK_ID_DELETE, UI_ART_PAK_DELETE, "DELETE PLAYERS"},
                {PAK_ID_MANAGE, UI_ART_PAK_MANAGE, "MANAGE CONTROLLER PAK"},
                {PAK_ID_NEW_PAK, UI_ART_PAK_CARD, "CREATE PAK"},
                {PAK_ID_IMPORT, UI_ART_PAK_CARD, "IMPORT PAK"}};
    page_begin(UI_ART_PAK_CARD, "CONTROLLER PAK");
    for (int i = 0; i < (int)(sizeof rows / sizeof rows[0]); ++i) {
        const float middle = 340.0f + 63.0f * (float)i;
        add_picture(rows[i].icon, px(627.0f, middle - 26.0f, 692.0f, middle + 26.0f), rows[i].id, ALPHA_ICON);
        MwuiNode *row = add_line(MWUI_BUTTON, 722.0f, 1299.0f, middle, 29.0f, MWUI_ALIGN_LEFT, rows[i].words);
        row->id = rows[i].id;
    }
    MwuiNode *back = add_line(MWUI_BUTTON, 722.0f, 900.0f, 794.0f, 29.0f, MWUI_ALIGN_LEFT, "BACK");
    back->id = PAK_ID_BACK;
    if (Pak_State()->trials)
        add_option(PAK_ID_CONTINUE, 1060.0f, 1299.0f, 794.0f, 29.0f, "CONTINUE");
    static const int order[] = {PAK_ID_LOAD,   PAK_ID_CREATE,  PAK_ID_COPY,   PAK_ID_DELETE,
                                PAK_ID_MANAGE, PAK_ID_NEW_PAK, PAK_ID_IMPORT, PAK_ID_BACK};
    walk(order, (int)(sizeof order / sizeof order[0]));
    pair(PAK_ID_BACK, PAK_ID_CONTINUE);
    walk_strip();
    s_page->light_left = 610.0f;
    s_page->light_right = 1310.0f;
}

/**
 * Appends the four players of the pak, each beside its tick box.
 * @param pressable True for rows to choose from, false for a list that only shows.
 */
static void add_players(bool pressable)
{
    const PakState *s = Pak_State();
    for (int i = 0; i < PAK_PROFILES; ++i) {
        const float middle = 350.0f + 54.0f * (float)i;
        const char *name = s->profile_names[i][0] ? s->profile_names[i] : "<EMPTY>";
        const bool dim = pressable ? !Pak_Can(PAK_ID_ROW + i) : !s->profile_names[i][0];
        add_tick_box(800.0f, middle, Pak_Ticked(i) && s->profile_names[i][0], dim);
        MwuiNode *row = add_line(pressable ? MWUI_BUTTON : MWUI_LABEL, 868.0f, 1290.0f, middle, 28.0f, MWUI_ALIGN_LEFT, name);
        row->disabled = dim;
        row->id = pressable ? PAK_ID_ROW + i : 0;
    }
}

/** The title and the icon of each use of the player list. */
static const struct {
    const char *icon, *title;
} k_verbs[] = {[PAK_VERB_LOAD] = {UI_ART_PAK_LOAD, "LOAD PLAYERS"},
               [PAK_VERB_CREATE] = {UI_ART_PAK_CREATE, "CREATE PLAYERS"},
               [PAK_VERB_COPY] = {UI_ART_PAK_COPY, "COPY PLAYERS"},
               [PAK_VERB_DELETE] = {UI_ART_PAK_DELETE, "DELETE PLAYERS"}};

/** Builds the player list over Done. */
static void page_list(void)
{
    const PakVerb verb = Pak_State()->verb;
    page_begin(k_verbs[verb].icon, k_verbs[verb].title);
    add_players(true);
    add_option(PAK_ID_DONE, 860.0f, 1060.0f, 794.0f, 36.0f, "DONE");
    static const int order[] = {PAK_ID_ROW, PAK_ID_ROW + 1, PAK_ID_ROW + 2, PAK_ID_ROW + 3, PAK_ID_DONE};
    walk(order, (int)(sizeof order / sizeof order[0]));
}

/**
 * Builds the name entry: the seven letters over their lines with the arrows at the one being typed, what the controller
 * does to them and the order of the letters.
 */
static void page_name(void)
{
    const PakState *s = Pak_State();
    page_begin(UI_ART_PAK_CREATE, "NEW PLAYER");
    const float at = 672.0f + 96.0f * (float)s->cursor;
    for (int i = 0; i < PAK_NAME_CHARS; ++i) {
        const float middle = 672.0f + 96.0f * (float)i;
        const bool typed = i == s->cursor;
        const char letter[2] = {(int)strlen(s->name) > i ? s->name[i] : '\0', '\0'};
        if (letter[0] != '\0' && letter[0] != ' ')
            add_line(MWUI_LABEL, middle - 46.0f, middle + 46.0f, 414.0f, 62.0f, MWUI_ALIGN_CENTRE, letter)->id =
                typed ? PAK_ID_NAME_SLOT : 0;
        (void)add_gold(px(middle - 40.0f, 457.0f, middle + 41.0f, typed ? 465.0f : 462.0f), 0);
    }
    (void)add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_NAME_SLOT, .bare = 1, .cells = px(at - 46.0f, 376.0f, at + 46.0f, 470.0f)});
    add_arrow(true, px(at - 27.0f, 345.0f, at + 27.0f, 367.0f));
    add_arrow(false, px(at - 27.0f, 481.0f, at + 27.0f, 503.0f));
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_NAME_ARROW_UP, .bare = 1,
                         .cells = px(at - 32.0f, 336.0f, at + 32.0f, 374.0f)});
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_NAME_ARROW_DOWN, .bare = 1,
                         .cells = px(at - 32.0f, 474.0f, at + 32.0f, 514.0f)});
    add_edge(PAK_ID_NAME_UP);
    add_edge(PAK_ID_NAME_DOWN);
    add_rule(621.0f, 1299.0f, 528.0f, 5.0f);
    add_arrow(true, px(761.0f, 562.0f, 806.0f, 580.0f));
    add_arrow(false, px(761.0f, 586.0f, 806.0f, 604.0f));
    (void)add_line(MWUI_LABEL, 834.0f, 1290.0f, 582.0f, 32.0f, MWUI_ALIGN_LEFT, "- LETTERS");
    add_picture(UI_ART_ARROW_LEFT, px(763.0f, 629.0f, 780.0f, 671.0f), 0, 0);
    add_picture(UI_ART_ARROW_RIGHT, px(787.0f, 629.0f, 804.0f, 671.0f), 0, 0);
    (void)add_line(MWUI_LABEL, 834.0f, 1290.0f, 650.0f, 32.0f, MWUI_ALIGN_LEFT, "- NEXT SLOT");
    add_picture(UI_ART_BUTTON_A, px(760.0f, 694.0f, 808.0f, 742.0f), 0, 0);
    (void)add_line(MWUI_LABEL, 834.0f, 1020.0f, 718.0f, 32.0f, MWUI_ALIGN_LEFT, "- DONE");
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_OK, .bare = 1, .cells = px(760.0f, 690.0f, 1020.0f, 746.0f)});
    add_rule(621.0f, 1299.0f, 768.0f, 3.0f);
    (void)add_title(800.0f, 19.0f, "59 CHARACTERS, THEN A AGAIN");
    (void)add_title(838.0f, 21.0f, "A-Z > SPACE > ! TO / > 0-9 > : TO @ > A");
    MwuiStep *letter = steps_of(row_of(PAK_ID_NAME_SLOT));
    letter->up = PAK_ID_NAME_UP;
    letter->down = PAK_ID_NAME_DOWN;
    static const int beside[] = {PAK_ID_NAME_ARROW_UP, PAK_ID_NAME_ARROW_DOWN, PAK_ID_OK};
    for (size_t i = 0; i < sizeof beside / sizeof beside[0]; ++i)
        steps_of(row_of(beside[i]))->up = PAK_ID_NAME_SLOT;
}

/** Builds the choice of the controller a player is copied to. */
static void page_target(void)
{
    static const char *const words[PAK_SLOTS] = {"CONTROLLER 1", "CONTROLLER 2", "CONTROLLER 3", "CONTROLLER 4"};
    page_begin(UI_ART_PAK_COPY, "COPY PLAYERS");
    (void)add_title(366.0f, 30.0f, "COPY PLAYER TO WHICH");
    (void)add_title(418.0f, 30.0f, "CONTROLLER?");
    int order[PAK_SLOTS + 1];
    for (int i = 0; i < PAK_SLOTS; ++i) {
        order[i] = PAK_ID_TARGET + i;
        add_option(order[i], 760.0f, 1160.0f, 500.0f + 66.0f * (float)i, 32.0f, words[i]);
    }
    order[PAK_SLOTS] = PAK_ID_BACK;
    add_option(PAK_ID_BACK, 860.0f, 1060.0f, 794.0f, 32.0f, "BACK");
    walk(order, PAK_SLOTS + 1);
}

/**
 * Writes a note as the cartridge lists it: its number, a dot and its name.
 * @param note The note.
 * @param out Receives WORD_BYTES characters.
 */
static void note_words(int note, char out[WORD_BYTES])
{
    const char *name = Pak_State()->note_names[note];
    (void)snprintf(out, WORD_BYTES, "%d.%s", note + 1, name[0] ? name : "<EMPTY>");
}

/** Builds the notes of the pak: three of the sixteen, the pages of the chosen one, the pages a player note needs and the free
 * ones, over Delete and Done. */
static void page_manage(void)
{
    static const char *const labels[3] = {"SELECTED", "NEEDED", "FREE"};
    const PakState *s = Pak_State();
    int last_used = 0;
    for (int i = 0; i < PAK_NOTES; ++i)
        last_used = s->note_names[i][0] ? i : last_used;
    page_begin(UI_ART_PAK_MANAGE, "MANAGE CONTROLLER PAK");
    int rows[PAK_NOTE_ROWS];
    for (int r = 0; r < PAK_NOTE_ROWS; ++r) {
        const float middle = 362.0f + 62.0f * (float)r;
        char words[WORD_BYTES];
        note_words(s->note_top + r, words);
        if (s->focus == PAK_ID_NOTE_DELETE && s->note == s->note_top + r)
            (void)add_gold(px(670.0f, middle - 28.0f, 1250.0f, middle + 28.0f), ALPHA_CHOSEN);
        MwuiNode *row = add_line(MWUI_BUTTON, 690.0f, 1240.0f, middle, 32.0f, MWUI_ALIGN_LEFT, words);
        row->id = rows[r] = PAK_ID_NOTE + r;
    }
    const int figures[3] = {s->note_pages[s->note], PAK_PLAYER_NOTE_PAGES, s->free_pages};
    add_rule(681.0f, 1240.0f, 536.0f, 4.0f);
    for (int i = 0; i < 3; ++i) {
        const float middle = 588.0f + 58.0f * (float)i;
        char figure[16];
        (void)snprintf(figure, sizeof figure, "%d", figures[i]);
        (void)add_line(MWUI_LABEL, 690.0f, 1000.0f, middle, 32.0f, MWUI_ALIGN_LEFT, labels[i]);
        (void)add_line(MWUI_LABEL, 1060.0f, 1230.0f, middle, 32.0f, MWUI_ALIGN_RIGHT, figure);
    }
    add_rule(681.0f, 1240.0f, 744.0f, 4.0f);
    add_option(PAK_ID_NOTE_DELETE, 680.0f, 880.0f, 806.0f, 36.0f, "DELETE");
    add_option(PAK_ID_DONE, 1040.0f, 1240.0f, 806.0f, 36.0f, "DONE");
    add_edge(PAK_ID_NOTE_UP);
    add_edge(PAK_ID_NOTE_DOWN);
    walk(rows, PAK_NOTE_ROWS);
    MwuiStep *first = steps_of(row_of(rows[0])), *last = steps_of(row_of(rows[PAK_NOTE_ROWS - 1]));
    if (s->note_top > 0)
        first->up = PAK_ID_NOTE_UP;
    last->down = last_used >= s->note_top + PAK_NOTE_ROWS ? PAK_ID_NOTE_DOWN : PAK_ID_DONE;
    steps_of(row_of(PAK_ID_DONE))->up = rows[PAK_NOTE_ROWS - 1];
    if (row_of(PAK_ID_NOTE_DELETE))
        steps_of(row_of(PAK_ID_NOTE_DELETE))->up = rows[PAK_NOTE_ROWS - 1];
    pair(PAK_ID_NOTE_DELETE, PAK_ID_DONE);
}

/** Builds the shelf: the paks that can take the place of the one in the controller, which is ticked, over a file from anywhere
 * and Done. The number of a controller stands beside the pak it has. */
static void page_shelf(void)
{
    static const char *const numbers[PAK_SLOTS] = {"1P", "2P", "3P", "4P"};
    const PakState *s = Pak_State();
    int order[PAK_SHELF_ROWS + 2];
    int count = 0;
    page_begin(UI_ART_PAK_CARD, "IMPORT PAK");
    for (int r = 0; r < PAK_SHELF_ROWS && s->shelf_top + r < s->shelf_count; ++r) {
        const float middle = 350.0f + 62.0f * (float)r;
        const int holder = Pak_ShelfHolder(s->shelf_top + r);
        char name[PAK_SHELF_TEXT];
        Pak_ShelfName(s->shelf_top + r, name);
        add_tick_box(640.0f, middle, holder == s->slot, false);
        MwuiNode *row = add_line(MWUI_BUTTON, 708.0f, 1210.0f, middle, 30.0f, MWUI_ALIGN_LEFT, name);
        row->id = order[count++] = PAK_ID_SHELF + r;
        if (holder >= 0)
            (void)add_line(MWUI_LABEL, 1220.0f, 1290.0f, middle, 24.0f, MWUI_ALIGN_RIGHT, numbers[holder]);
    }
    add_rule(621.0f, 1299.0f, 648.0f, 3.0f);
    add_option(order[count++] = PAK_ID_FILE, 700.0f, 1220.0f, 706.0f, 32.0f, "OPEN A FILE");
    add_option(order[count++] = PAK_ID_DONE, 860.0f, 1060.0f, 794.0f, 36.0f, "DONE");
    add_edge(PAK_ID_SHELF_UP);
    add_edge(PAK_ID_SHELF_DOWN);
    walk(order, count);
    MwuiNode *first = row_of(PAK_ID_SHELF), *last = row_of(PAK_ID_SHELF + PAK_SHELF_ROWS - 1);
    if (first && s->shelf_top > 0)
        steps_of(first)->up = PAK_ID_SHELF_UP;
    if (last && s->shelf_top + PAK_SHELF_ROWS < s->shelf_count)
        steps_of(last)->down = PAK_ID_SHELF_DOWN;
}

/** Builds the notice of a pak that is damaged or full, with what can be done about it. */
static void page_notice(void)
{
    const PakState *s = Pak_State();
    char title[WORD_BYTES] = "CONTROLLER PAK";
    if (s->notice == PAK_NOTICE_DAMAGED)
        (void)snprintf(title, sizeof title, "DAMAGED CONTROLLER PAK");
    if (s->notice == PAK_NOTICE_FULL)
        (void)snprintf(title, sizeof title, "CONTROLLER PAK %d FULL", s->slot + 1);
    page_begin(UI_ART_PAK_CARD, title);
    add_rule(681.0f, 1240.0f, 478.0f, 3.0f);
    int order[3];
    int count = 0;
    switch (s->notice) {
    case PAK_NOTICE_DAMAGED:
        (void)add_title(392.0f, 32.0f, "GAME CANNOT BE SAVED");
        add_option(order[count++] = PAK_ID_REPAIR, 640.0f, 1280.0f, 576.0f, 38.0f, "ATTEMPT REPAIR");
        add_option(order[count++] = PAK_ID_RETRY, 760.0f, 1160.0f, 672.0f, 32.0f, "RETRY");
        add_option(order[count++] = PAK_ID_UNSAVED, 600.0f, 1320.0f, 768.0f, 32.0f, "CONTINUE WITHOUT SAVING");
        break;
    case PAK_NOTICE_FULL:
        (void)add_title(366.0f, 30.0f, "CONTROLLER PAK IS FULL AND");
        (void)add_title(424.0f, 30.0f, "GAME CANNOT BE SAVED");
        add_option(order[count++] = PAK_ID_OPEN_MANAGE, 600.0f, 1320.0f, 576.0f, 38.0f, "MANAGE CONTROLLER PAK");
        add_option(order[count++] = PAK_ID_UNSAVED, 600.0f, 1320.0f, 672.0f, 32.0f, "CONTINUE WITHOUT SAVING");
        break;
    }
    walk(order, count);
}

/** Builds a question, which opens on the answer that changes nothing. A new player is asked about under the player list. */
static void page_ask(void)
{
    const PakState *s = Pak_State();
    const char *held = s->profile_names[s->profile];
    char name[WORD_BYTES];
    const char *yes = "YES", *no = "NO";
    switch (s->ask) {
    case PAK_ASK_CREATE:
        page_begin(UI_ART_PAK_CREATE, "CREATE PLAYERS");
        add_players(false);
        add_rule(621.0f, 1299.0f, 556.0f, 5.0f);
        (void)add_title(612.0f, 32.0f, "CREATE NEW PLAYER");
        (void)snprintf(name, sizeof name, "%s?", s->name);
        (void)add_title(690.0f, 54.0f, name);
        break;
    case PAK_ASK_ANOTHER:
        page_begin(UI_ART_PAK_CREATE, "CREATE PLAYERS");
        (void)add_title(612.0f, 32.0f, "CREATE ANOTHER PLAYER?");
        no = "DONE";
        break;
    case PAK_ASK_NONE_FOUND:
        page_begin(UI_ART_PAK_CREATE, "CONTROLLER PAK");
        (void)add_title(460.0f, 32.0f, "NO RAGE WARS PLAYERS");
        (void)add_title(520.0f, 32.0f, "DETECTED.");
        (void)add_title(640.0f, 32.0f, "CREATE PLAYER?");
        break;
    case PAK_ASK_COPY:
        page_begin(UI_ART_PAK_COPY, "COPY PLAYERS");
        (void)add_title(500.0f, 32.0f, "COPY");
        (void)add_title(590.0f, 54.0f, held);
        (void)add_title(680.0f, 32.0f, "TO YOUR CONTROLLER PAK?");
        break;
    case PAK_ASK_DELETE:
        page_begin(UI_ART_PAK_DELETE, "DELETE PLAYERS");
        (void)add_title(500.0f, 32.0f, "DELETE");
        (void)add_title(590.0f, 54.0f, held);
        (void)add_title(680.0f, 32.0f, "FROM YOUR CONTROLLER PAK?");
        break;
    case PAK_ASK_NOTE:
        page_begin(UI_ART_PAK_MANAGE, "MANAGE CONTROLLER PAK");
        (void)add_title(470.0f, 32.0f, "DELETE");
        note_words(s->note, name);
        (void)add_title(550.0f, 40.0f, name);
        (void)add_title(636.0f, 30.0f, "GAME SAVE FROM YOUR");
        (void)add_title(692.0f, 30.0f, "CONTROLLER PAK?");
        break;
    case PAK_ASK_REPAIR:
        page_begin(UI_ART_PAK_CARD, "DAMAGED CONTROLLER PAK");
        (void)add_title(500.0f, 32.0f, "REPAIR MAY CAUSE PREVIOUS");
        (void)add_title(562.0f, 32.0f, "SAVED DATA TO BE LOST");
        yes = "ATTEMPT REPAIR";
        no = "CANCEL";
        break;
    case PAK_ASK_NEW_PAK:
        page_begin(UI_ART_PAK_CARD, "CREATE PAK");
        (void)add_title(480.0f, 32.0f, "CREATE A NEW");
        (void)add_title(542.0f, 32.0f, "CONTROLLER PAK?");
        (void)add_title(650.0f, 26.0f, "THE PAK IN USE STAYS SAVED");
        break;
    }
    add_option(PAK_ID_YES, 610.0f, 970.0f, 800.0f, 38.0f, yes);
    add_option(PAK_ID_NO, 1030.0f, 1230.0f, 800.0f, 38.0f, no);
    pair(PAK_ID_YES, PAK_ID_NO);
}

/**
 * Finds a line of the message as it breaks in the square.
 * @param index The line.
 * @param length Receives its length.
 * @return The start of the line in the message, or nullptr past the last one.
 */
static const char *message_line(int index, int *length)
{
    const char *line = Pak_State()->message;
    for (int i = 0;; ++i) {
        int take = 0;
        while (*line == ' ')
            ++line;
        if (!*line)
            return nullptr;
        for (int end = 0;; ++end) {
            if (line[end] != ' ' && line[end] != '\0')
                continue;
            if (take == 0 || end <= MESSAGE_LINE_CHARS)
                take = end;
            if (line[end] == '\0' || end > MESSAGE_LINE_CHARS)
                break;
        }
        if (i == index) {
            *length = take;
            return line;
        }
        line += take;
    }
}

/** Builds the result notice: the message in the middle and OK. */
static void page_result(void)
{
    int length = 0;
    page_begin(UI_ART_PAK_CARD, "CONTROLLER PAK");
    for (int i = 0;; ++i) {
        const char *line = message_line(i, &length);
        if (!line)
            break;
        if (i >= MESSAGE_LINES) {
            (void)fprintf(stderr, "pak page: the message \"%s\" has more than %d lines\n", Pak_State()->message, MESSAGE_LINES);
            abort();
        }
        char words[WORD_BYTES];
        (void)snprintf(words, sizeof words, "%.*s", length, line);
        (void)add_title(460.0f + 62.0f * (float)i, 32.0f, words);
    }
    add_option(PAK_ID_OK, 860.0f, 1060.0f, 794.0f, 36.0f, "OK");
}

/**
 * Lights the row the cursor stands on. The rows with no words of their own have no light.
 * @param id The row.
 */
static void light_row(int id)
{
    if (id == PAK_ID_NAME_SLOT || id == PAK_ID_NAME_ARROW_UP || id == PAK_ID_NAME_ARROW_DOWN)
        return;
    const MwuiNode *row = row_of(id);
    if (!row)
        return;
    MwuiCells box = row->cells;
    const bool cell = id >= PAK_ID_SEAT && id < PAK_ID_SEAT + PAK_SLOTS;
    if (s_page->light_right > 0.0f && id != PAK_ID_BACK && id != PAK_ID_CONTINUE && !cell) {
        const MwuiCells sides = px(s_page->light_left, 0.0f, s_page->light_right, 0.0f);
        box.x = sides.x;
        box.w = sides.w;
    }
    (void)add_gold(box, ALPHA_LIGHT);
}

/**
 * Tells whether a row only takes a move, so the cursor never rests on it.
 * @param id The row.
 * @return True for the rows above and below the name letter, the notes and the shelf.
 */
static bool is_edge(int id)
{
    return id == PAK_ID_NAME_UP || id == PAK_ID_NAME_DOWN || id == PAK_ID_NOTE_UP || id == PAK_ID_NOTE_DOWN ||
           id == PAK_ID_SHELF_UP || id == PAK_ID_SHELF_DOWN;
}

/**
 * Seals the page.
 * @param opens The row the cursor opens on, or 0 for the first one.
 * @param focus_id Receives the row the focus starts on: the one it stood on, or the one the page opens on.
 * @return The root.
 */
static const MwuiNode *page_end(int opens, int *focus_id)
{
    const int stood = Pak_State()->focus;
    int chosen = 0;
    if (!is_edge(stood) && row_of(stood))
        chosen = stood;
    else if (row_of(opens))
        chosen = opens;
    for (int i = 0; !chosen && i < s_page->count; ++i)
        chosen = is_row(&s_page->node[i]) && !is_edge(s_page->node[i].id) ? s_page->node[i].id : 0;
    Pak_Focus(chosen);
    light_row(chosen);
    s_page->root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_window, .children = s_page->node, .child_count = s_page->count,
                              .chrome = Pak_PageOwner(Pak_State()->page) == PAK_OWNER_PAGES ? PAGE_CHROME_PAK : 0};
    if (focus_id)
        *focus_id = chosen;
    return &s_page->root;
}

/**
 * Tells whether the pages can show the state: every index is inside its table and every string ends.
 * @param s The state.
 * @return true for a state the pages can show.
 */
static bool state_valid(const PakState *s)
{
    const bool slot_ok = s->slot >= 0 && s->slot < PAK_SLOTS;
    const bool profile_ok = s->profile >= 0 && s->profile < PAK_PROFILES;
    const bool cursor_ok = s->cursor >= 0 && s->cursor < PAK_NAME_CHARS;
    const bool note_ok = s->note >= 0 && s->note < PAK_NOTES && s->note_top >= 0 && s->note_top <= PAK_NOTES - PAK_NOTE_ROWS;
    const bool top_ok = s->shelf_top >= 0 && s->shelf_top <= s->shelf_count;
    if (!top_ok || s->shelf_count > IN_PAK_SHELF_FILES)
        return false;
    const bool kinds_ok = (unsigned)s->verb <= PAK_VERB_DELETE && (unsigned)s->ask <= PAK_ASK_NEW_PAK &&
                          (unsigned)s->notice <= PAK_NOTICE_FULL;
    if (!slot_ok || !profile_ok || !cursor_ok || !note_ok || !kinds_ok)
        return false;
    if (!memchr(s->name, '\0', sizeof s->name) || !memchr(s->message, '\0', sizeof s->message))
        return false;
    for (int i = 0; i < PAK_PROFILES; ++i)
        if (!memchr(s->profile_names[i], '\0', sizeof s->profile_names[i]))
            return false;
    for (int i = 0; i < PAK_NOTES; ++i)
        if (!memchr(s->note_names[i], '\0', sizeof s->note_names[i]))
            return false;
    return true;
}

/**
 * Builds the tree of the page now up.
 * @param state Unused, the pages keep one state.
 * @param focus_id Receives the first focused row.
 * @return The root node, valid until the next build of the same page.
 */
const MwuiNode *Pak_PageBuild(void *state, int *focus_id)
{
    const PakState *s = Pak_State();
    const PakPage page = s->page;
    (void)state;
    if ((unsigned)page >= PAK_PAGE_COUNT || !state_valid(s))
        return nullptr;
    s_page = &s_pages[page];
    s_page->count = s_page->steps = 0;
    s_page->light_left = s_page->light_right = 0.0f;
    switch (page) {
    case PAK_PAGE_MENU:
        page_menu();
        return page_end(PAK_ID_LOAD, focus_id);
    case PAK_PAGE_LIST:
        page_list();
        return page_end(0, focus_id);
    case PAK_PAGE_NAME:
        page_name();
        return page_end(PAK_ID_NAME_SLOT, focus_id);
    case PAK_PAGE_TARGET:
        page_target();
        return page_end(0, focus_id);
    case PAK_PAGE_MANAGE:
        page_manage();
        return page_end(PAK_ID_DONE, focus_id);
    case PAK_PAGE_SHELF:
        page_shelf();
        return page_end(0, focus_id);
    case PAK_PAGE_NOTICE:
        page_notice();
        return page_end(0, focus_id);
    case PAK_PAGE_ASK:
        page_ask();
        return page_end(PAK_ID_NO, focus_id);
    case PAK_PAGE_RESULT:
        page_result();
        return page_end(PAK_ID_OK, focus_id);
    default:
        return nullptr;
    }
}

/**
 * Answers the text callback of the registry. Every word of a page is literal in its tree, so no key has words here.
 * @param state Unused.
 * @param key Unused.
 * @return nullptr.
 */
static const char *page_text(void *state, const char *key)
{
    (void)state;
    (void)key;
    return nullptr;
}

/**
 * Registers one screen of the pages and stops the game when the registry refuses it.
 * @param def The descriptor.
 */
static void register_screen(const UI_ScreenDef *def)
{
    char why[96] = "";
    int status = UI_ScreenCheck(def, why, sizeof why);
    if (status >= 0)
        status = UI_ScreenRegister(def);
    if (status < 0) {
        (void)fprintf(stderr, "Controller Pak screen %d refused (%s): %s\n", def->owner, motech_status_name(status), why);
        abort();
    }
}

/**
 * Registers the Controller Pak management screens.
 */
void UI_ScreensPak(void)
{
    static const UI_ScreenDef pages = {.owner = PAK_OWNER_PAGES,
                                       .backdrop = UI_BACKDROP_ROCK,
                                       .layer = UI_LAYER_MENU,
                                       .name = "Controller Pak and profiles",
                                       .type = &UI_SCREEN_MENU,
                                       .build = Pak_PageBuild,
                                       .text = page_text};
    static const UI_ScreenDef dialog = {.owner = PAK_OWNER_DIALOG,
                                        .backdrop = UI_BACKDROP_ROCK,
                                        .layer = UI_LAYER_NOTICE,
                                        .name = "Controller Pak dialog",
                                        .type = &UI_SCREEN_DIALOG,
                                        .build = Pak_PageBuild,
                                        .text = page_text};
    register_screen(&pages);
    register_screen(&dialog);
    PakBoot_Register();
}
