/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages of screens 19 and 29, built over the per player Controller Pak model.
 *
 * Every page covers the window: the lined rock, a steel bar across the middle, a steel square on the bar with lined rock inside
 * it, the boxed icon of the page above the square and the menu inside it. Every picture is a record of the menu archive of the
 * cartridge and every word is in one of its two menu fonts, all at the one scale the archive is drawn at. Rows and names take
 * the menu font, and headings, questions and hints the small one, as they do there. The cursor shows in the light of the words
 * alone. The steel stands at once and the contents follow. Nothing stands in the corners. A page places its parts in the pixels
 * of a 1920 by 1080 window, which the menu grid scales to any window.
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
#include "ui/ui_text.h"

enum { MAX_NODES = 128, MAX_ROWS = 24, WORD_BYTES = 48, MESSAGE_LINES = 3, MESSAGE_LINE_CHARS = 26 };

/** The pixels of the reference window in one row of the menu grid, and its middle across. */
#define GRID_PX (1080.0f / (float)MWUI_PAGE_ROWS)
#define MIDDLE_PX 960.0f
/** The pixels of the reference window in one pixel of the archive, for its words and its icons alike. */
#define TEXEL_PX (4.5f * 320.0f / 284.0f)
/** The half height of the box of a line, which has room for the tallest glyph box of the two fonts. */
#define LINE_HALF 28.0f
/** The sides of the room for words in the square. */
#define WORDS_LEFT 590.0f
#define WORDS_RIGHT 1330.0f
/** The middles of the heading, of the first line under it and of the foot of a page. */
#define HEAD_Y 256.0f
#define LIST_Y 440.0f
#define FOOT_Y 905.0f
/** The pixels from one row to the next and from one line of a sentence to the next, as the cartridge spaces them. */
#define ROW_PITCH 71.0f
#define WRAP_PITCH 48.0f
/** The same for the two lines of a menu row, whose font is taller. */
#define ROW_WRAP 56.0f

/** The two fonts of the menu archive: the one of its menus and the small one of its headings and hints. */
typedef enum Face { FACE_MENU = 0, FACE_SMALL } Face;

/** How much the cartridge blends in, out of 255: the scanlines over the rock of these pages, the boxed icon above the square and
 * an icon beside an idle row, which is as strong as the words of one. */
enum { ALPHA_LINES = 97, ALPHA_EMBLEM = 148, ALPHA_ICON = 102 };
/** How strong the notes that are not chosen stay while the cursor is on Delete. */
enum { ALPHA_NOT_CHOSEN = 128 };
/** The size of the pictures of the archive in its own pixels: a boxed icon, an arrow, which lies on its side for up and down,
 * and the A button. */
enum { BOXED_WIDE = 30, BOXED_HIGH = 24, ARROW_LONG = 10, ARROW_DEEP = 4, BUTTON_SIDE = 13 };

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
 * Appends a picture of the archive at its one scale.
 * @param key The record.
 * @param x The middle across in pixels.
 * @param y The middle down.
 * @param wide The width in pixels of the archive.
 * @param high The height.
 * @return The picture.
 */
static MwuiNode *add_icon(const char *key, float x, float y, int wide, int high)
{
    const float half_w = 0.5f * TEXEL_PX * (float)wide, half_h = 0.5f * TEXEL_PX * (float)high;
    return add((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH,
                          .cells = px(x - half_w, y - half_h, x + half_w, y + half_h)});
}

/**
 * Appends one of the two upright arrows, which are one picture.
 * @param up True for the arrow that points up.
 * @param x The middle across in pixels.
 * @param y The middle down.
 */
static void add_upright(bool up, float x, float y)
{
    add_icon(UI_ART_ARROWS_UPRIGHT, x, y, ARROW_LONG, ARROW_DEEP)->part =
        (MwuiCells){0, up ? 0.0f : (float)(ARROW_LONG - ARROW_DEEP), ARROW_LONG, ARROW_DEEP};
}

/**
 * Appends a row with no words of its own, over what else is drawn there.
 * @param kind MWUI_BUTTON or MWUI_CHOICE.
 * @param id The row id.
 * @param cells The box.
 */
static void add_bare(MwuiKind kind, int id, MwuiCells cells)
{
    (void)add((MwuiNode){.kind = kind, .id = id, .bare = 1, .cells = cells});
}

/**
 * Appends a line of words or a row with words.
 * @param kind MWUI_LABEL or MWUI_BUTTON.
 * @param x0 The left edge of the box in pixels.
 * @param x1 The right edge.
 * @param middle The middle of the line.
 * @param face The font.
 * @param words The words.
 * @return The node, its words in the middle of the box.
 */
static MwuiNode *add_line(MwuiKind kind, float x0, float x1, float middle, Face face, const char *words)
{
    MwuiNode *node = add((MwuiNode){.kind = kind, .bare = 1, .align = MWUI_ALIGN_CENTRE,
                                    .cells = px(x0, middle - LINE_HALF, x1, middle + LINE_HALF)});
    if (face == FACE_SMALL) {
        node->thin = 1;
        node->bank = UI_FONT_STYLE_THIN_GOLD;
    }
    char *held = s_page->words[s_page->count - 1];
    (void)snprintf(held, WORD_BYTES, "%c%s", MWUI_LITERAL_PREFIX, words);
    node->text_key = held;
    return node;
}

/** A line of words across the square. */
static MwuiNode *add_text(float middle, Face face, const char *words)
{
    return add_line(MWUI_LABEL, WORDS_LEFT, WORDS_RIGHT, middle, face, words);
}

/** The four dots the cartridge puts under a heading and over the last row. */
static void add_dots(float middle)
{
    (void)add_text(middle, FACE_SMALL, ". . . .");
}

/** The heading of a page over its dots. */
static void add_heading(const char *words)
{
    (void)add_text(HEAD_Y, FACE_SMALL, words);
    add_dots(HEAD_Y + WRAP_PITCH);
}

/**
 * Appends a row with words in the middle of its box, greyed while it can do nothing.
 * @param id The row id.
 * @param x0 The left edge in pixels.
 * @param x1 The right edge.
 * @param middle The middle of the line.
 * @param face The font.
 * @param words The words.
 * @return The row.
 */
static MwuiNode *add_option(int id, float x0, float x1, float middle, Face face, const char *words)
{
    MwuiNode *row = add_line(MWUI_BUTTON, x0, x1, middle, face, words);
    row->id = id;
    row->disabled = !Pak_Can(id);
    return row;
}

/** Appends the one row at the foot of a page under its dots. */
static void add_foot(int id, const char *words)
{
    add_dots(FOOT_Y - WRAP_PITCH);
    (void)add_option(id, 860.0f, 1060.0f, FOOT_Y, FACE_SMALL, words);
}

/** A row of no size: up or down from a row leads to it, and the model turns the move into a letter or a scroll. */
static void add_edge(int id)
{
    add_bare(MWUI_BUTTON, id, px(MIDDLE_PX, 0.0f, MIDDLE_PX, 0.0f));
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
 * bottom, the scanlines, the steel with the glow at the two sides of the square and the boxed icon above it. The bar runs on to
 * the edges of a window wider than the pictures.
 * @param icon The record of the boxed icon.
 */
static void page_begin(const char *icon)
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
    add_icon(icon, MIDDLE_PX, 92.0f, BOXED_WIDE, BOXED_HIGH)->alpha = ALPHA_EMBLEM;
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
 * Appends the line that tells whose pak the menu shows, with the player that controller has loaded, between the two arrows that
 * turn it to another controller.
 */
static void add_player_turn(void)
{
    const int slot = Pak_State()->slot;
    const char *loaded = Pak_LoadedName(slot);
    char words[WORD_BYTES];
    int length = snprintf(words, sizeof words, "PLAYER %d", slot + 1);
    if (loaded)
        length = snprintf(words, sizeof words, "PLAYER %d - %s", slot + 1, loaded);
    if (length < 0 || length >= WORD_BYTES) {
        (void)fprintf(stderr, "pak page: the line of player %d does not fit\n", slot + 1);
        abort();
    }
    add_bare(MWUI_CHOICE, PAK_ID_PLAYER, px(680.0f, HEAD_Y - LINE_HALF, 1240.0f, HEAD_Y + LINE_HALF));
    add_line(MWUI_LABEL, 680.0f, 1240.0f, HEAD_Y, FACE_SMALL, words)->id = PAK_ID_PLAYER;
    const struct {
        const char *icon;
        float x;
        int turns; /* the controllers it goes on by */
    } arrows[] = {{UI_ART_ARROW_LEFT, 650.0f, PAK_SLOTS - 1}, {UI_ART_ARROW_RIGHT, 1270.0f, 1}};
    for (size_t i = 0; i < sizeof arrows / sizeof arrows[0]; ++i) {
        const float x = arrows[i].x;
        const int id = PAK_ID_SEAT + (slot + arrows[i].turns) % PAK_SLOTS;
        MwuiNode *arrow = add_icon(arrows[i].icon, x, HEAD_Y, ARROW_DEEP, ARROW_LONG);
        arrow->id = PAK_ID_PLAYER;
        arrow->alpha = ALPHA_ICON;
        add_bare(MWUI_BUTTON, id, px(x - LINE_HALF, HEAD_Y - LINE_HALF, x + LINE_HALF, HEAD_Y + LINE_HALF));
        steps_of(row_of(id))->down = PAK_ID_PLAYER;
    }
}

/**
 * Appends a menu row too long for one line of the square, broken over two as the cartridge breaks it.
 * @param id The row id.
 * @param middle The middle of the first line.
 * @param first The first line.
 * @param second The second.
 */
static void add_broken_row(int id, float middle, const char *first, const char *second)
{
    add_bare(MWUI_BUTTON, id, px(WORDS_LEFT, middle - LINE_HALF, WORDS_RIGHT, middle + ROW_WRAP + LINE_HALF));
    add_text(middle, FACE_MENU, first)->id = id;
    add_text(middle + ROW_WRAP, FACE_MENU, second)->id = id;
}

/** Builds the menu: whose pak it is and the things a pak is for, over Back and, for a trial, Continue. */
static void page_menu(void)
{
    static const struct {
        int id;
        const char *words, *more;
    } rows[] = {{PAK_ID_LOAD, "LOAD PLAYERS", nullptr},     {PAK_ID_CREATE, "CREATE PLAYERS", nullptr},
                {PAK_ID_COPY, "COPY PLAYERS", nullptr},     {PAK_ID_DELETE, "DELETE PLAYERS", nullptr},
                {PAK_ID_MANAGE, "MANAGE", "CONTROLLER PAK"}, {PAK_ID_NEW_PAK, "CREATE PAK", nullptr},
                {PAK_ID_IMPORT, "IMPORT PAK", nullptr}};
    enum { ROWS = sizeof rows / sizeof rows[0] };
    int order[ROWS + 2] = {PAK_ID_PLAYER};
    page_begin(UI_ART_PAK_CARD);
    add_player_turn();
    float middle = 345.0f;
    for (int i = 0; i < ROWS; ++i) {
        order[i + 1] = rows[i].id;
        if (rows[i].more) {
            add_broken_row(rows[i].id, middle, rows[i].words, rows[i].more);
            middle += ROW_WRAP;
        } else {
            (void)add_option(rows[i].id, WORDS_LEFT, WORDS_RIGHT, middle, FACE_MENU, rows[i].words);
        }
        middle += ROW_PITCH;
    }
    order[ROWS + 1] = PAK_ID_BACK;
    /* Back stands in the middle, and beside Continue in a trial. */
    const float back = Pak_State()->trials ? 620.0f : 800.0f;
    (void)add_option(PAK_ID_BACK, back, back + 320.0f, FOOT_Y, FACE_MENU, "BACK");
    if (Pak_State()->trials)
        (void)add_option(PAK_ID_CONTINUE, 980.0f, 1300.0f, FOOT_Y, FACE_MENU, "CONTINUE");
    walk(order, ROWS + 2);
    pair(PAK_ID_BACK, PAK_ID_CONTINUE);
}

/** The heading and the icon of each use of the player list. */
static const struct {
    const char *icon, *heading;
} k_verbs[] = {[PAK_VERB_LOAD] = {UI_ART_PAK_LOAD, "LOAD PLAYERS"},
               [PAK_VERB_CREATE] = {UI_ART_PAK_CREATE, "CREATE PLAYERS"},
               [PAK_VERB_COPY] = {UI_ART_PAK_COPY, "COPY PLAYERS"},
               [PAK_VERB_DELETE] = {UI_ART_PAK_DELETE, "DELETE PLAYERS"}};

/** Builds the list of the four players of the pak over Done. */
static void page_list(void)
{
    const PakState *s = Pak_State();
    int order[PAK_PROFILES + 1];
    page_begin(k_verbs[s->verb].icon);
    add_heading(k_verbs[s->verb].heading);
    for (int i = 0; i < PAK_PROFILES; ++i) {
        order[i] = PAK_ID_ROW + i;
        (void)add_option(order[i], WORDS_LEFT, WORDS_RIGHT, LIST_Y + ROW_PITCH * (float)i, FACE_MENU,
                         s->profile_names[i][0] ? s->profile_names[i] : "<EMPTY>");
    }
    order[PAK_PROFILES] = PAK_ID_DONE;
    add_foot(PAK_ID_DONE, "DONE");
    walk(order, PAK_PROFILES + 1);
}

/**
 * Appends one letter of the name on its line. The one being typed has the light of the cursor.
 * @param index The letter.
 * @param middle Its middle across in pixels.
 */
static void add_letter(int index, float middle)
{
    const PakState *s = Pak_State();
    const char letter = (int)strlen(s->name) > index ? s->name[index] : ' ';
    const char words[2][2] = {{'_', '\0'}, {letter, '\0'}};
    static const float drop[2] = {10.0f, 0.0f}; /* the line stands clear of the foot of its letter */
    for (int part = 0; part < (letter == ' ' ? 1 : 2); ++part) {
        MwuiNode *node = add_line(MWUI_LABEL, middle - 40.0f, middle + 40.0f, LIST_Y + drop[part], FACE_MENU, words[part]);
        if (index == s->cursor)
            node->id = PAK_ID_NAME_SLOT;
        else
            node->disabled = node->undimmed = 1;
    }
}

/** Builds the name entry: the seven letters on their lines and what the controller does to them. */
static void page_name(void)
{
    static const float pitch = 60.0f, icons = 806.0f, hints = 580.0f, hint_pitch = 67.0f;
    static const char *const words[] = {"- LETTERS", "- NEXT SLOT", "- DONE"};
    const float first = MIDDLE_PX - 0.5f * pitch * (float)(PAK_NAME_CHARS - 1);
    const float at = first + pitch * (float)Pak_State()->cursor;
    page_begin(UI_ART_PAK_CREATE);
    add_heading("NEW PLAYER");
    for (int i = 0; i < PAK_NAME_CHARS; ++i)
        add_letter(i, first + pitch * (float)i);
    add_bare(MWUI_CHOICE, PAK_ID_NAME_SLOT, px(at - 0.5f * pitch, LIST_Y - LINE_HALF, at + 0.5f * pitch, LIST_Y + LINE_HALF));
    add_edge(PAK_ID_NAME_UP);
    add_edge(PAK_ID_NAME_DOWN);
    for (int i = 0; i < 3; ++i)
        add_line(MWUI_LABEL, icons + 34.0f, WORDS_RIGHT, hints + hint_pitch * (float)i, FACE_SMALL, words[i])->align =
            MWUI_ALIGN_LEFT;
    add_upright(true, icons, hints - 13.0f);
    add_upright(false, icons, hints + 13.0f);
    add_bare(MWUI_BUTTON, PAK_ID_NAME_ARROW_UP, px(icons - 36.0f, hints - 30.0f, icons + 36.0f, hints));
    add_bare(MWUI_BUTTON, PAK_ID_NAME_ARROW_DOWN, px(icons - 36.0f, hints, icons + 36.0f, hints + 30.0f));
    (void)add_icon(UI_ART_ARROW_LEFT, icons - 13.0f, hints + hint_pitch, ARROW_DEEP, ARROW_LONG);
    (void)add_icon(UI_ART_ARROW_RIGHT, icons + 13.0f, hints + hint_pitch, ARROW_DEEP, ARROW_LONG);
    const float done = hints + 2.0f * hint_pitch;
    (void)add_icon(UI_ART_BUTTON_A, icons, done, BUTTON_SIDE, BUTTON_SIDE);
    add_bare(MWUI_BUTTON, PAK_ID_OK, px(icons - 36.0f, done - LINE_HALF, 1020.0f, done + LINE_HALF));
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
    int order[PAK_SLOTS + 1];
    page_begin(UI_ART_PAK_COPY);
    (void)add_text(HEAD_Y, FACE_SMALL, "COPY PLAYER TO");
    (void)add_text(HEAD_Y + WRAP_PITCH, FACE_SMALL, "WHICH CONTROLLER?");
    add_dots(HEAD_Y + 2.0f * WRAP_PITCH);
    for (int i = 0; i < PAK_SLOTS; ++i) {
        order[i] = PAK_ID_TARGET + i;
        (void)add_option(order[i], WORDS_LEFT, WORDS_RIGHT, LIST_Y + ROW_PITCH * (float)i, FACE_MENU, words[i]);
    }
    order[PAK_SLOTS] = PAK_ID_BACK;
    add_foot(PAK_ID_BACK, "BACK");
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
 * ones, over Delete and Done. The chosen note alone keeps its light while the cursor is on Delete. */
static void page_manage(void)
{
    static const char *const labels[3] = {"SELECTED", "NEEDED", "FREE"};
    static const float left = 690.0f, right = 1230.0f, pitch = 60.0f;
    const PakState *s = Pak_State();
    int last_used = 0;
    for (int i = 0; i < PAK_NOTES; ++i)
        last_used = s->note_names[i][0] ? i : last_used;
    page_begin(UI_ART_PAK_MANAGE);
    add_heading("MANAGE CONTROLLER PAK");
    int rows[PAK_NOTE_ROWS];
    for (int r = 0; r < PAK_NOTE_ROWS; ++r) {
        char words[WORD_BYTES];
        note_words(s->note_top + r, words);
        rows[r] = PAK_ID_NOTE + r;
        MwuiNode *row = add_option(rows[r], left, WORDS_RIGHT, 400.0f + pitch * (float)r, FACE_SMALL, words);
        row->align = MWUI_ALIGN_LEFT;
        if (s->focus == PAK_ID_NOTE_DELETE && s->note != s->note_top + r)
            row->alpha = ALPHA_NOT_CHOSEN;
    }
    const int figures[3] = {s->note_pages[s->note], PAK_PLAYER_NOTE_PAGES, s->free_pages};
    for (int i = 0; i < 3; ++i) {
        const float middle = 640.0f + pitch * (float)i;
        char figure[16];
        (void)snprintf(figure, sizeof figure, "%d", figures[i]);
        add_line(MWUI_LABEL, left, 1000.0f, middle, FACE_SMALL, labels[i])->align = MWUI_ALIGN_LEFT;
        add_line(MWUI_LABEL, 1060.0f, right, middle, FACE_SMALL, figure)->align = MWUI_ALIGN_RIGHT;
    }
    add_option(PAK_ID_NOTE_DELETE, left, 900.0f, FOOT_Y, FACE_SMALL, "DELETE")->align = MWUI_ALIGN_LEFT;
    add_option(PAK_ID_DONE, 1040.0f, right, FOOT_Y, FACE_SMALL, "DONE")->align = MWUI_ALIGN_RIGHT;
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

/** Builds the shelf: the paks that can take the place of the one in the controller over a file from anywhere and Done. The number
 * of a controller stands beside the pak it has. */
static void page_shelf(void)
{
    static const char *const numbers[PAK_SLOTS] = {"1P", "2P", "3P", "4P"};
    const PakState *s = Pak_State();
    int order[PAK_SHELF_ROWS + 2];
    int count = 0;
    page_begin(UI_ART_PAK_CARD);
    add_heading("IMPORT PAK");
    for (int r = 0; r < PAK_SHELF_ROWS && s->shelf_top + r < s->shelf_count; ++r) {
        const float middle = 380.0f + 62.0f * (float)r;
        const int holder = Pak_ShelfHolder(s->shelf_top + r);
        char name[PAK_SHELF_TEXT];
        Pak_ShelfName(s->shelf_top + r, name);
        order[count++] = PAK_ID_SHELF + r;
        add_option(PAK_ID_SHELF + r, 620.0f, 1220.0f, middle, FACE_SMALL, name)->align = MWUI_ALIGN_LEFT;
        if (holder >= 0)
            add_line(MWUI_LABEL, 1230.0f, 1300.0f, middle, FACE_SMALL, numbers[holder])->align = MWUI_ALIGN_RIGHT;
    }
    order[count++] = PAK_ID_FILE;
    (void)add_option(PAK_ID_FILE, WORDS_LEFT, WORDS_RIGHT, 750.0f, FACE_SMALL, "OPEN A FILE");
    order[count++] = PAK_ID_DONE;
    add_foot(PAK_ID_DONE, "DONE");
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
    static const struct {
        int id;
        const char *words;
    } options[][3] = {[PAK_NOTICE_DAMAGED] = {{PAK_ID_REPAIR, "ATTEMPT REPAIR"},
                                              {PAK_ID_RETRY, "RETRY"},
                                              {PAK_ID_UNSAVED, "CONTINUE WITHOUT SAVING"}},
                      [PAK_NOTICE_FULL] = {{PAK_ID_OPEN_MANAGE, "MANAGE CONTROLLER PAK"},
                                           {PAK_ID_UNSAVED, "CONTINUE WITHOUT SAVING"}}};
    const PakState *s = Pak_State();
    char title[WORD_BYTES] = "DAMAGED CONTROLLER PAK";
    if (s->notice == PAK_NOTICE_FULL)
        (void)snprintf(title, sizeof title, "CONTROLLER PAK %d FULL", s->slot + 1);
    page_begin(UI_ART_PAK_CARD);
    (void)add_text(400.0f, FACE_SMALL, title);
    (void)add_text(400.0f + WRAP_PITCH, FACE_SMALL, "GAME CANNOT BE SAVED");
    int order[3];
    int count = 0;
    for (; count < 3 && options[s->notice][count].words; ++count) {
        order[count] = options[s->notice][count].id;
        (void)add_option(order[count], WORDS_LEFT, WORDS_RIGHT, 590.0f + ROW_PITCH * (float)count, FACE_SMALL,
                         options[s->notice][count].words);
    }
    walk(order, count);
}

/**
 * Appends a question of small lines, with the name it is about in the menu font.
 * @param lines The lines from the top, up to four, nullptr for none.
 * @param name The name, which stands as the second line, or nullptr.
 */
static void add_question(const char *const lines[4], const char *name)
{
    float middle = LIST_Y;
    for (int i = 0; i < 4 && lines[i]; ++i) {
        (void)add_text(middle, FACE_SMALL, lines[i]);
        middle += WRAP_PITCH;
        if (i > 0 || !name)
            continue;
        (void)add_text(middle + 12.0f, FACE_MENU, name);
        middle += WRAP_PITCH + 24.0f;
    }
}

/** Builds a question, which opens on the answer that changes nothing. */
static void page_ask(void)
{
    static const struct {
        const char *icon;
        const char *lines[4];
        const char *yes, *no;
    } asks[] = {
        [PAK_ASK_CREATE] = {UI_ART_PAK_CREATE, {"CREATE NEW PLAYER"}, "YES", "NO"},
        [PAK_ASK_ANOTHER] = {UI_ART_PAK_CREATE, {"CREATE ANOTHER PLAYER?"}, "YES", "DONE"},
        [PAK_ASK_NONE_FOUND] = {UI_ART_PAK_CREATE, {"NO RAGE WARS PLAYERS", "DETECTED.", " ", "CREATE PLAYER?"}, "YES", "NO"},
        [PAK_ASK_COPY] = {UI_ART_PAK_COPY, {"COPY", "TO YOUR CONTROLLER PAK?"}, "YES", "NO"},
        [PAK_ASK_DELETE] = {UI_ART_PAK_DELETE, {"DELETE", "FROM YOUR CONTROLLER PAK?"}, "YES", "NO"},
        [PAK_ASK_NOTE] = {UI_ART_PAK_MANAGE, {"DELETE", "GAME SAVE FROM YOUR", "CONTROLLER PAK?"}, "YES", "NO"},
        [PAK_ASK_REPAIR] = {UI_ART_PAK_CARD, {"REPAIR MAY CAUSE PREVIOUS", "SAVED DATA TO BE LOST"}, "ATTEMPT REPAIR", "CANCEL"},
        [PAK_ASK_NEW_PAK] = {UI_ART_PAK_CARD, {"CREATE A NEW", "CONTROLLER PAK?", " ", "THE PAK IN USE STAYS SAVED"}, "YES", "NO"},
    };
    const PakState *s = Pak_State();
    char note[WORD_BYTES];
    const char *name = nullptr;
    if (s->ask == PAK_ASK_CREATE)
        name = s->name;
    if (s->ask == PAK_ASK_COPY || s->ask == PAK_ASK_DELETE)
        name = s->profile_names[s->profile];
    if (s->ask == PAK_ASK_NOTE) {
        note_words(s->note, note);
        name = note;
    }
    page_begin(asks[s->ask].icon);
    add_question(asks[s->ask].lines, name);
    (void)add_option(PAK_ID_YES, WORDS_LEFT, 965.0f, 750.0f, FACE_SMALL, asks[s->ask].yes);
    (void)add_option(PAK_ID_NO, 975.0f, WORDS_RIGHT, 750.0f, FACE_SMALL, asks[s->ask].no);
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
    page_begin(UI_ART_PAK_CARD);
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
        (void)add_text(LIST_Y + WRAP_PITCH * (float)i, FACE_SMALL, words);
    }
    (void)add_option(PAK_ID_OK, 860.0f, 1060.0f, 750.0f, FACE_SMALL, "OK");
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
