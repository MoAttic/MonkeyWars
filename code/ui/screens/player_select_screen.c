/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of Player Select, built over the state of player_select.h.
 *
 * The page covers the window: the lined rock, a steel bar across the middle and a steel square on the bar with lined rock inside
 * it. Every picture is a record of the menu archive of the cartridge and every word is in one of its two menu fonts, all at the
 * one scale the archive is drawn at. For one player the square is large and holds the rows. For more it is small and tells how
 * far everyone is, and the rows stand in the corners. The cursor shows in the light of the words alone, as each player has one.
 * The steel stands at once, and the contents fold in and out as the panes of the other menus do. The page places its parts in the pixels of a 1920 by 1080 window, which the
 * menu grid scales to any window.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/player_select.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

enum { MAX_NODES = 384, MAX_STEPS = 128, WORD_BYTES = 48 };

/** The pixels of the reference window in one row of the menu grid, and its middle across. */
#define GRID_PX (1080.0f / (float)MWUI_PAGE_ROWS)
#define MIDDLE_PX 960.0f
/** The pixels of the reference window in one pixel of the archive, for its words and its icons alike. */
#define TEXEL_PX (4.5f * 320.0f / 284.0f)
/** The half height of the box of a line, which has room for the tallest glyph box of the two fonts. */
#define LINE_HALF 28.0f

/** The two fonts of the menu archive: the one of its menus and the small one of its headings and hints. */
typedef enum Face { FACE_MENU = 0, FACE_SMALL } Face;

/** How bright a line is: a heading, the row under a cursor, any other row and a row that cannot be taken. */
typedef enum Light { LIGHT_HEAD = 0, LIGHT_CURSOR, LIGHT_IDLE, LIGHT_OFF } Light;

/** How much the cartridge blends in, out of 255: the scanlines over the rock, the boxed icon and the row under a cursor. */
enum { ALPHA_LINES = 97, ALPHA_EMBLEM = 148, ALPHA_CURSOR = 200 };
/** The size of the pictures of the archive in its own pixels: a boxed icon, and an arrow, which lies on its side for up and
 * down. */
enum { BOXED_WIDE = 30, BOXED_HIGH = 24, ARROW_LONG = 10, ARROW_DEEP = 4 };
/** The pixels of the two halves of the frame: their size, the steel square from the middle to its outer side and the rows of the
 * bar, and the size of the glow. */
enum { FRAME_WIDE = 150, FRAME_HIGH = 114, FRAME_HALF = 59, BAR_ROW = 46, BAR_ROWS = 22, GLOW_WIDE = 22 };

/** The steel square of a page. The glow takes a row of its picture for each row of cells, so a tall square repeats a part of it.
 * Both parts begin on a light line, as the scanlines do, and the steel covers the ends. */
typedef struct Frame {
    float scale, top; /* the window pixels of one pixel of the pictures, and the top of the square */
    int glow_top, glow_rows, glow_parts; /* in rows of cells */
    int glow_first, glow_next;           /* the picture row the first part begins at, and how much later each next one */
} Frame;

static const Frame k_square = {7.44f, 176.0f, 38, 84, 2, 0, 26};
static const Frame k_small_square = {4.65f, 275.0f, 62, 98, 1, 6, 0};

/** Where the parts of the list of a player stand, in pixels of the reference window. */
typedef struct Panel {
    float middle, half;     /* the middle across and half the room for words */
    float head, notice;     /* the heading and the line for a notice */
    float list, pitch, foot; /* the first row, the way to the next and BACK */
    float hints, hint_pitch; /* what the controller does to a name */
} Panel;

static const Panel k_centre = {960.0f, 370.0f, 256.0f, 368.0f, 440.0f, 71.0f, 905.0f, 580.0f, 67.0f};
/** The upper and the lower corners, whose middle and room follow the window. */
static const Panel k_corner_rows[] = {{0.0f, 0.0f, 81.0f, 129.0f, 183.0f, 67.0f, 410.0f, 252.0f, 50.0f},
                                      {0.0f, 0.0f, 672.0f, 720.0f, 774.0f, 67.0f, 1001.0f, 843.0f, 50.0f}};
/** The pixels a corner keeps clear at each side, and the most room its words take. */
#define CORNER_CLEAR 8.0f
#define CORNER_HALF 320.0f

/** Half the width of the window the page was built for, in pixels of the reference window. */
static float s_window_half;

/** The nodes of the page. */
typedef struct PageNodes {
    MwuiNode node[MAX_NODES];
    char words[MAX_NODES][WORD_BYTES];
    int count;
    MwuiStep step[MAX_STEPS];
    int steps;
    MwuiNode root;
} PageNodes;

static PageNodes s_page;

static const MwuiWiden k_window = {.most = 0.0f};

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
    if (s_page.count >= MAX_NODES) {
        (void)fprintf(stderr, "player select: more than %d nodes\n", (int)MAX_NODES);
        abort();
    }
    s_page.node[s_page.count] = node;
    return &s_page.node[s_page.count++];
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
 * Appends a line of words.
 * @param cells Its box.
 * @param face The font.
 * @param light How bright it is.
 * @param words The words.
 * @return The line, its words in the middle of the box.
 */
static MwuiNode *add_words(MwuiCells cells, Face face, Light light, const char *words)
{
    MwuiNode *node = add((MwuiNode){.kind = MWUI_LABEL, .bare = 1, .align = MWUI_ALIGN_CENTRE, .cells = cells,
                                    .disabled = light >= LIGHT_IDLE, .undimmed = light == LIGHT_IDLE,
                                    .alpha = light == LIGHT_CURSOR ? ALPHA_CURSOR : 0});
    if (face == FACE_SMALL) {
        node->thin = 1;
        node->bank = UI_FONT_STYLE_THIN_GOLD;
    }
    char *held = s_page.words[s_page.count - 1];
    Com_Text(held, WORD_BYTES, "%c%s", MWUI_LITERAL_PREFIX, words);
    node->text_key = held;
    return node;
}

/**
 * Appends a line of words across the room of a panel.
 * @param panel The panel.
 * @param y The middle of the line.
 * @param face The font.
 * @param light How bright it is.
 * @param words The words.
 */
static void add_line(const Panel *panel, float y, Face face, Light light, const char *words)
{
    (void)add_words(px(panel->middle - panel->half, y - LINE_HALF, panel->middle + panel->half, y + LINE_HALF), face, light, words);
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
 * Gives the cells of a box of the frame.
 * @param frame The frame.
 * @param x The left edge in pixels of its pictures from the middle of the window.
 * @param y The top edge from the top of the frame.
 * @param w The width.
 * @param h The height.
 * @return The box on the menu grid.
 */
static MwuiCells frame_cells(const Frame *frame, float x, float y, float w, float h)
{
    const float left = MIDDLE_PX + x * frame->scale, top = frame->top + y * frame->scale;
    return px(left, top, left + w * frame->scale, top + h * frame->scale);
}

/**
 * Appends the glow at one side of the square.
 * @param frame The frame.
 * @param key The record.
 * @param x The left edge in cells.
 * @param w The width in cells.
 */
static void add_glow(const Frame *frame, const char *key, float x, float w)
{
    for (int i = 0; i < frame->glow_parts; ++i)
        add_steady((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_LINES,
                              .part = {0, (float)(frame->glow_first + i * frame->glow_next), GLOW_WIDE, (float)frame->glow_rows},
                              .cells = {x, (float)(frame->glow_top + i * frame->glow_rows), w, (float)frame->glow_rows}});
}

/**
 * Appends the scanlines over the whole window, with the glow in their place at the two sides of the square.
 * @param frame The frame.
 */
static void add_lines_and_glow(const Frame *frame)
{
    const float columns = (float)MWUI_PAGE_COLUMNS, top = (float)frame->glow_top;
    const float rows = (float)(frame->glow_parts * frame->glow_rows), under = top + rows;
    const MwuiCells left = frame_cells(frame, 3 - FRAME_HALF, 0, GLOW_WIDE, 0);
    const float left_end = left.x + left.w, right = columns - left_end, right_end = columns - left.x;
    add_lines((MwuiCells){0, 0, columns, top}, MWUI_HOLD_SPAN);
    add_lines((MwuiCells){0, top, left.x, rows}, MWUI_HOLD_LEFT_CENTRE);
    add_lines((MwuiCells){left_end, top, right - left_end, rows}, MWUI_HOLD_CENTRE);
    add_lines((MwuiCells){right_end, top, left.x, rows}, MWUI_HOLD_CENTRE_RIGHT);
    add_lines((MwuiCells){0, under, columns, (float)MWUI_PAGE_ROWS - under}, MWUI_HOLD_SPAN);
    add_glow(frame, UI_ART_PAK_GLOW_LEFT, left.x, left.w);
    add_glow(frame, UI_ART_PAK_GLOW_RIGHT, right, left.w);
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
 * Appends what the page wears: the rock, which the cartridge shades evenly from its middle row to black at the top and the
 * bottom, the scanlines and the steel with the glow at the two sides of the square. The bar runs on to the edges of a window
 * wider than the pictures.
 * @param frame The frame.
 */
static void add_frame(const Frame *frame)
{
    const float columns = (float)MWUI_PAGE_COLUMNS, half = 0.5f * (float)MWUI_PAGE_ROWS;
    add_steady((MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = 1, .hold = MWUI_HOLD_SPAN, .cells = {0, 0, columns, half}});
    add_steady((MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = -1, .hold = MWUI_HOLD_SPAN, .cells = {0, half, columns, half}});
    add_lines_and_glow(frame);
    /* The bar goes from each edge of the window to the square, as wide as it has to be, without the dark columns that end it. */
    const MwuiCells square = frame_cells(frame, -FRAME_HALF, BAR_ROW, 2 * FRAME_HALF, BAR_ROWS);
    const float bar = (float)(FRAME_WIDE - FRAME_HALF - 3);
    add_steel(UI_ART_PAK_FRAME_LEFT, (MwuiCells){3, BAR_ROW, bar, BAR_ROWS}, (MwuiCells){0, square.y, square.x, square.h},
              MWUI_HOLD_LEFT_CENTRE);
    add_steel(UI_ART_PAK_FRAME_RIGHT, (MwuiCells){FRAME_HALF, BAR_ROW, bar, BAR_ROWS},
              (MwuiCells){square.x + square.w, square.y, square.x, square.h}, MWUI_HOLD_CENTRE_RIGHT);
    add_steel(UI_ART_PAK_FRAME_LEFT, (MwuiCells){FRAME_WIDE - FRAME_HALF, 0, FRAME_HALF, FRAME_HIGH},
              frame_cells(frame, -FRAME_HALF, 0, FRAME_HALF, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_steel(UI_ART_PAK_FRAME_RIGHT, (MwuiCells){0, 0, FRAME_HALF, FRAME_HIGH},
              frame_cells(frame, 0, 0, FRAME_HALF, FRAME_HIGH), MWUI_HOLD_CENTRE);
}

/**
 * Appends a row with no words of its own, over what else is drawn there. Its cursor is the one of its player, or of everyone on
 * a page for one player.
 * @param kind MWUI_BUTTON or MWUI_CHOICE.
 * @param player Zero based player.
 * @param row The row.
 * @param cells The box.
 * @return The steps of the row, none until the page names them.
 */
static MwuiStep *add_row(MwuiKind kind, int player, int row, MwuiCells cells)
{
    if (s_page.steps >= MAX_STEPS) {
        (void)fprintf(stderr, "player select: more than %d rows\n", (int)MAX_STEPS);
        abort();
    }
    MwuiStep *step = &s_page.step[s_page.steps++];
    *step = (MwuiStep){0};
    (void)add((MwuiNode){.kind = kind, .id = PlayerSelect_Id(player, row), .bare = 1, .cells = cells, .step = step,
                         .seat = PlayerSelect_State()->players == 1 ? 0 : player + 1,
                         .disabled = !PlayerSelect_Can(player, row) && PlayerSelect_Focus(player) != PlayerSelect_Id(player, row)});
    return step;
}

/**
 * Gives the words of a row.
 * @param panel The player.
 * @param row The row.
 * @return The words.
 */
static const char *row_words(const PlayerSelectPanel *panel, int row)
{
    if (row == PLAYER_ROW_CREATE)
        return "CREATE PLAYER";
    return row == PLAYER_ROW_GUEST ? "GUEST" : panel->pak.name[row];
}

/**
 * Gives the light of a row of a list.
 * @param player Zero based player.
 * @param row The row.
 * @return The light.
 */
static Light row_light(int player, int row)
{
    const PlayerSelectPanel *panel = &PlayerSelect_State()->panel[player];
    if (panel->phase != PLAYER_NAMING && panel->row == row)
        return LIGHT_CURSOR;
    const bool open = panel->phase == PLAYER_READY || PlayerSelect_Can(player, row);
    return open ? LIGHT_IDLE : LIGHT_OFF;
}

/**
 * Appends BACK at the foot of a panel.
 * @param player Zero based player.
 * @param panel The panel.
 * @return Its steps.
 */
static MwuiStep *add_back(int player, const Panel *panel)
{
    add_line(panel, panel->foot, FACE_SMALL, row_light(player, PLAYER_ROW_BACK), "BACK");
    return add_row(MWUI_BUTTON, player, PLAYER_ROW_BACK,
                   px(panel->middle - 110.0f, panel->foot - LINE_HALF, panel->middle + 110.0f, panel->foot + LINE_HALF));
}

/**
 * Appends the list of a player: the players of the pak and what makes a new one, as many as show at once, over BACK. A row that
 * is out of sight stands on the page with no size while the cursor can step to it, and the list then scrolls.
 * @param player Zero based player.
 * @param panel The panel.
 */
static void add_list(int player, const Panel *panel)
{
    const PlayerSelectPanel *who = &PlayerSelect_State()->panel[player];
    int rows[PLAYER_ROW_COUNT];
    const int count = PlayerSelect_Rows(player, rows), shown = PlayerSelect_Shown();
    MwuiStep *above = nullptr;
    int above_id = 0;
    for (int i = 0; i < count; ++i) {
        const int at = i - who->top;
        const bool seen = at >= 0 && at < shown;
        const float y = panel->list + panel->pitch * (float)at;
        if (seen)
            add_line(panel, y, FACE_MENU, row_light(player, rows[i]), row_words(who, rows[i]));
        if (who->phase != PLAYER_PICKING && who->row != rows[i])
            continue;
        const MwuiCells box = seen ? px(panel->middle - panel->half, y - LINE_HALF, panel->middle + panel->half, y + LINE_HALF)
                                   : px(panel->middle, panel->list, panel->middle, panel->list);
        MwuiStep *step = add_row(MWUI_BUTTON, player, rows[i], box);
        if (who->phase != PLAYER_PICKING || !PlayerSelect_Can(player, rows[i]))
            continue;
        if (above) {
            step->up = above_id;
            above->down = PlayerSelect_Id(player, rows[i]);
        }
        above = step;
        above_id = PlayerSelect_Id(player, rows[i]);
    }
    MwuiStep *foot = add_back(player, panel);
    if (above) {
        above->down = PlayerSelect_Id(player, PLAYER_ROW_BACK);
        foot->up = above_id;
    }
}

/**
 * Appends one letter of a name on its line. The one being typed has the light of the cursor.
 * @param who The player.
 * @param panel The panel.
 * @param index The letter.
 * @param x Its middle across in pixels.
 */
static void add_letter(const PlayerSelectPanel *who, const Panel *panel, int index, float x)
{
    const char letter = (int)strlen(who->name) > index ? who->name[index] : ' ';
    const char words[2][2] = {{'_', '\0'}, {letter, '\0'}};
    static const float drop[2] = {10.0f, 0.0f}; /* the line stands clear of the foot of its letter */
    const Light light = index == who->cursor ? LIGHT_CURSOR : LIGHT_IDLE;
    for (int part = 0; part < (letter == ' ' ? 1 : 2); ++part) {
        const float y = panel->list + drop[part];
        (void)add_words(px(x - 40.0f, y - LINE_HALF, x + 40.0f, y + LINE_HALF), FACE_MENU, light, words[part]);
    }
}

/**
 * Appends one of the two upright arrows, which are one picture.
 * @param up True for the arrow that points up.
 * @param x The middle across in pixels.
 * @param y The middle down.
 */
static void add_upright(bool up, float x, float y)
{
    MwuiNode *arrow = add_icon(UI_ART_ARROWS_UPRIGHT, x, y, ARROW_LONG, ARROW_DEEP);
    arrow->part = (MwuiCells){0, up ? 0.0f : (float)(ARROW_LONG - ARROW_DEEP), ARROW_LONG, ARROW_DEEP};
}

/** The text key of the keycap of the confirm input, which is read again at every draw. */
static const char k_confirm_cap[] = "player.confirm.cap";

/**
 * Appends what the controller does to a name: the arrows for the letters and the places, and the button that ends it.
 * @param player Zero based player.
 * @param panel The panel.
 */
static void add_hints(int player, const Panel *panel)
{
    static const char *const words[] = {"- LETTERS", "- NEXT SLOT", "- DONE"};
    const float icons = panel->middle - 154.0f, high = panel->hints, places = high + panel->hint_pitch;
    const float done = places + panel->hint_pitch;
    for (int i = 0; i < 3; ++i) {
        const float y = high + panel->hint_pitch * (float)i;
        MwuiNode *line = add_words(px(icons + 34.0f, y - LINE_HALF, panel->middle + panel->half, y + LINE_HALF), FACE_SMALL,
                                   LIGHT_HEAD, words[i]);
        line->align = MWUI_ALIGN_LEFT;
    }
    add_upright(true, icons, high - 13.0f);
    add_upright(false, icons, high + 13.0f);
    (void)add_icon(UI_ART_ARROW_LEFT, icons - 13.0f, places, ARROW_DEEP, ARROW_LONG);
    (void)add_icon(UI_ART_ARROW_RIGHT, icons + 13.0f, places, ARROW_DEEP, ARROW_LONG);
    const float left = icons - 36.0f, arrows = 24.0f;
    add_words(px(left, done - LINE_HALF, icons + 26.0f, done + LINE_HALF), FACE_SMALL, LIGHT_HEAD, "")->text_key = k_confirm_cap;
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_UP, px(left, high - 26.0f, icons + 36.0f, high));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_DOWN, px(left, high, icons + 36.0f, high + 24.0f));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_LEFT, px(left, places - arrows, icons, places + arrows));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_RIGHT, px(icons, places - arrows, icons + 36.0f, places + arrows));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_DONE, px(left, done - 24.0f, icons + 214.0f, done + LINE_HALF));
}

/**
 * Appends the name entry of a player: the seven letters on their lines and what the controller does to them.
 * @param player Zero based player.
 * @param panel The panel.
 */
static void add_name(int player, const Panel *panel)
{
    static const float pitch = 60.0f;
    const PlayerSelectPanel *who = &PlayerSelect_State()->panel[player];
    const float first = panel->middle - 0.5f * pitch * (float)(PAK_NAME_CHARS - 1);
    const float at = first + pitch * (float)who->cursor;
    const MwuiCells nowhere = px(panel->middle, panel->list, panel->middle, panel->list);
    for (int i = 0; i < PAK_NAME_CHARS; ++i)
        add_letter(who, panel, i, first + pitch * (float)i);
    const int row = who->turns % 2 ? PLAYER_ROW_LETTER_ODD : PLAYER_ROW_LETTER;
    MwuiStep *letter = add_row(MWUI_CHOICE, player, row,
                               px(at - 0.5f * pitch, panel->list - LINE_HALF, at + 0.5f * pitch, panel->list + LINE_HALF));
    letter->up = PlayerSelect_Id(player, PLAYER_ROW_LETTER_UP);
    letter->down = PlayerSelect_Id(player, PLAYER_ROW_LETTER_DOWN);
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_LETTER_UP, nowhere);
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_LETTER_DOWN, nowhere);
    add_hints(player, panel);
    (void)add_back(player, panel);
}

/**
 * Gives the notice of a player: why the last action failed, or why the pak holds nobody.
 * @param panel The player.
 * @return The words, or nullptr for none.
 */
static const char *notice_of(const PlayerSelectPanel *panel)
{
    if (panel->notice)
        return panel->notice;
    if (panel->phase == PLAYER_NAMING)
        return nullptr;
    if (panel->pak.condition == PAK_UNPLUGGED)
        return "UNPLUGGED";
    if (panel->pak.condition == PAK_DAMAGED)
        return "DAMAGED CONTROLLER PAK";
    return panel->pak.count == 0 && !panel->pak.room ? "CONTROLLER PAK FULL" : nullptr;
}

/**
 * Appends all of a player under a heading.
 * @param player Zero based player.
 * @param panel The panel.
 * @param heading The heading.
 */
static void add_player(int player, const Panel *panel, const char *heading)
{
    const PlayerSelectPanel *who = &PlayerSelect_State()->panel[player];
    const char *notice = notice_of(who);
    add_line(panel, panel->head, FACE_SMALL, LIGHT_HEAD, heading);
    if (notice)
        add_line(panel, panel->notice, FACE_SMALL, LIGHT_IDLE, notice);
    if (who->phase == PLAYER_NAMING)
        add_name(player, panel);
    else
        add_list(player, panel);
}

/** Builds the page of one player: the large square with the boxed icon above it and dots under the heading and over BACK. */
static void page_one(void)
{
    static const float dots_away = 48.0f;
    const bool naming = PlayerSelect_State()->panel[0].phase == PLAYER_NAMING;
    add_frame(&k_square);
    add_icon(naming ? UI_ART_PAK_CREATE : UI_ART_PAK_LOAD, MIDDLE_PX, 92.0f, BOXED_WIDE, BOXED_HIGH)->alpha = ALPHA_EMBLEM;
    add_line(&k_centre, k_centre.head + dots_away, FACE_SMALL, LIGHT_HEAD, ". . . .");
    add_line(&k_centre, k_centre.foot - dots_away, FACE_SMALL, LIGHT_HEAD, ". . . .");
    add_player(0, &k_centre, naming ? "NEW PLAYER" : "PLAYERS");
}

/** Appends how far everyone is to the small square: who is ready, who picks and dots for who waits for a corner. */
static void add_readiness(void)
{
    static const char *const words[] = {[PLAYER_WAITING] = "...", [PLAYER_PICKING] = "PICKING", [PLAYER_NAMING] = "PICKING",
                                        [PLAYER_READY] = "READY"};
    static const Light lights[] = {[PLAYER_WAITING] = LIGHT_IDLE, [PLAYER_PICKING] = LIGHT_CURSOR, [PLAYER_NAMING] = LIGHT_CURSOR,
                                   [PLAYER_READY] = LIGHT_HEAD};
    const PlayerSelectState *state = PlayerSelect_State();
    const float pitch = state->players > PLAYER_SELECT_CORNERS ? 57.0f : 84.0f, middle = 538.0f;
    const float left = 770.0f, status = 976.0f, right = 1170.0f;
    for (int player = 0; player < state->players; ++player) {
        char name[WORD_BYTES];
        const PlayerSelectPhase phase = state->panel[player].phase;
        const float y = middle + pitch * ((float)player - 0.5f * (float)(state->players - 1));
        Com_Text(name, sizeof name, "PLAYER %d", player + 1);
        add_words(px(left, y - LINE_HALF, status, y + LINE_HALF), FACE_SMALL, lights[phase], name)->align = MWUI_ALIGN_LEFT;
        add_words(px(status, y - LINE_HALF, right, y + LINE_HALF), FACE_SMALL, lights[phase], words[phase])->align = MWUI_ALIGN_LEFT;
    }
}

/**
 * Measures the open window.
 * @return Half its width in pixels of the reference window, never less than the page takes, and half of the reference window
 *         before there is a target.
 */
static float window_half(void)
{
    const float least = 0.5f * (float)MWUI_PAGE_COLUMNS * GRID_PX;
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    if (!(w > 0.0f) || !(h > 0.0f))
        return MIDDLE_PX;
    const float half = 540.0f * w / h;
    return half > least ? half : least;
}

/**
 * Places the parts of a corner in the middle of the room between the edge of the window and the square.
 * @param corner The corner, upper left first.
 * @return The panel.
 */
static Panel corner_panel(int corner)
{
    Panel panel = k_corner_rows[corner / 2];
    const float square = (float)FRAME_HALF * k_small_square.scale;
    const float away = 0.5f * (s_window_half + square), room = 0.5f * (s_window_half - square) - CORNER_CLEAR;
    panel.middle = corner % 2 == 0 ? MIDDLE_PX - away : MIDDLE_PX + away;
    panel.half = room < CORNER_HALF ? room : CORNER_HALF;
    return panel;
}

/** Builds the page of two to eight players: a corner for each who picks around the small square. */
static void page_corners(void)
{
    add_frame(&k_small_square);
    add_readiness();
    for (int corner = 0; corner < PLAYER_SELECT_CORNERS; ++corner) {
        const int player = PlayerSelect_Corner(corner);
        if (player < 0)
            continue;
        char heading[WORD_BYTES];
        const bool ready = PlayerSelect_State()->panel[player].phase == PLAYER_READY;
        Com_Text(heading, sizeof heading, "PLAYER %d%s", player + 1, ready ? "  READY" : "");
        const Panel panel = corner_panel(corner);
        add_player(player, &panel, heading);
    }
}

/**
 * Tells whether the page can show the state: every index is inside its table and every string ends.
 * @param state The state.
 * @return True for a state the page can show.
 */
static bool state_valid(const PlayerSelectState *state)
{
    if (state->players < 1 || state->players > PLAYER_SELECT_MOST)
        return false;
    for (int player = 0; player < state->players; ++player) {
        const PlayerSelectPanel *panel = &state->panel[player];
        const bool phase_ok = (unsigned)panel->phase <= PLAYER_READY;
        const bool cursor_ok = panel->cursor >= 0 && panel->cursor < PAK_NAME_CHARS;
        const bool row_ok = panel->row >= PLAYER_ROW_NONE && panel->row < PLAYER_ROW_COUNT;
        if (!phase_ok || !cursor_ok || !row_ok)
            return false;
        if (panel->top < 0 || panel->top > PAK_PLAYERS || !memchr(panel->name, '\0', sizeof panel->name))
            return false;
        for (int place = 0; place < PAK_PLAYERS; ++place)
            if (!memchr(panel->pak.name[place], '\0', sizeof panel->pak.name[place]))
                return false;
    }
    return true;
}

const MwuiNode *PlayerSelect_Build(void *state, int *focus_id)
{
    const PlayerSelectState *players = PlayerSelect_State();
    (void)state;
    if (!state_valid(players))
        return nullptr;
    s_page.count = s_page.steps = 0;
    s_window_half = window_half();
    if (players->players == 1)
        page_one();
    else
        page_corners();
    s_page.root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_window, .children = s_page.node, .child_count = s_page.count};
    int focus = 0;
    for (int player = 0; player < players->players && focus == 0; ++player)
        focus = PlayerSelect_Focus(player);
    if (focus_id)
        *focus_id = focus;
    return &s_page.root;
}

int PlayerSelect_Tick(void)
{
    const bool up = UI_ScreenTop(UI_LAYER_MENU) == PLAYER_SELECT_OWNER && UI_SceneSettled(UI_LAYER_MENU);
    return up && window_half() != s_window_half ? UI_ScreenRefresh(PLAYER_SELECT_OWNER) : MOTECH_OK;
}

/**
 * Answers the text callback of the registry. Every word of the page is literal in its tree. Only the keycap of the confirm input
 * is not, since it follows the device Player 1 touched last.
 * @param state Unused.
 * @param key The text key.
 * @return The keycap, empty while nothing is bound to confirm, or nullptr for any other key.
 */
static const char *page_text(void *state, const char *key)
{
    static char cap[PROMPT_LINE_BYTES];
    (void)state;
    if (!key || strcmp(key, k_confirm_cap) != 0)
        return nullptr;
    const int status = prompt_confirm_cap(cap, sizeof cap);
    return status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND ? cap : nullptr;
}

/**
 * Finds the cursor of a player for the registry.
 * @param state Unused.
 * @param seat Zero based player.
 * @return The node id, or 0 for a player who has none.
 */
static int page_focus(void *state, int seat)
{
    (void)state;
    return PlayerSelect_Focus(seat);
}

void UI_ScreensPak(void)
{
    static const UI_ScreenDef page = {.owner = PLAYER_SELECT_OWNER,
                                      .backdrop = UI_BACKDROP_ROCK,
                                      .layer = UI_LAYER_MENU,
                                      .name = "Player select",
                                      .type = &UI_SCREEN_MENU,
                                      .build = PlayerSelect_Build,
                                      .seat_focus = page_focus,
                                      .text = page_text};
    char why[96] = "";
    int status = UI_ScreenCheck(&page, why, sizeof why);
    if (status >= 0)
        status = UI_ScreenRegister(&page);
    if (status < 0) {
        (void)fprintf(stderr, "Player Select screen refused (%s): %s\n", motech_status_name(status), why);
        abort();
    }
    PakBoot_Register();
}
