/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of Player Select, built over the state of player_select.h.
 *
 * The page stands on the steel square of steel_square.h. Every picture is a record of the menu archive of the cartridge and every word is in one of its two menu fonts, all at the
 * one scale the archive is drawn at. For one player the square is large and holds the rows. For more it is small and tells how
 * far everyone is, and the rows stand in the corners. The cursor shows in the light of the words alone, as each player has one.
 * The steel stands at once, and the contents fold in and out as the panes of the other menus do.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/player_select.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

enum { MAX_NODES = 384, MAX_STEPS = 128, WORD_BYTES = 48 };

/** The two fonts of the menu archive: the one of its menus and the small one of its headings and hints. */
typedef enum Face { FACE_MENU = 0, FACE_SMALL } Face;

/** How bright a line is: a heading, the row under a cursor, any other row and a row that cannot be taken. */
typedef enum Light { LIGHT_HEAD = 0, LIGHT_CURSOR, LIGHT_IDLE, LIGHT_OFF } Light;

/** How much the cartridge blends in, out of 255: the boxed icon and the row under a cursor. */
enum { ALPHA_EMBLEM = 148, ALPHA_CURSOR = 200 };
/** The size of a boxed icon of the archive in its own pixels. */
enum { BOXED_WIDE = 30, BOXED_HIGH = 24 };

/** Where the parts of the list of a player stand, in pixels of the reference window. */
typedef struct Panel {
    float middle, half;     /* the middle across and half the room for words */
    float head, notice;     /* the heading and the line for a notice */
    float list, pitch, foot; /* the first row, the way to the next and BACK */
    float hints, hint_pitch; /* what the controller does to a name */
} Panel;

static const Panel k_centre = {STEEL_MIDDLE, STEEL_HALF, STEEL_HEAD, STEEL_NOTICE,
                               STEEL_LIST, STEEL_PITCH, STEEL_FOOT, 580.0f, 67.0f};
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
    const float half_w = 0.5f * STEEL_TEXEL * (float)wide, half_h = 0.5f * STEEL_TEXEL * (float)high;
    return add((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH,
                          .cells = Steel_Px(x - half_w, y - half_h, x + half_w, y + half_h)});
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
    (void)add_words(Steel_Px(panel->middle - panel->half, y - STEEL_LINE, panel->middle + panel->half, y + STEEL_LINE), face, light,
                    words);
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
                         .bar = PlayerSelect_Focus(player) == PlayerSelect_Id(player, row) ? MWUI_BAR_STANDS : MWUI_BAR_NONE,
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
                   Steel_Px(panel->middle - 110.0f, panel->foot - STEEL_LINE, panel->middle + 110.0f, panel->foot + STEEL_LINE));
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
        const float left = panel->middle - panel->half, right = panel->middle + panel->half;
        const MwuiCells box = seen ? Steel_Px(left, y - STEEL_LINE, right, y + STEEL_LINE)
                                   : Steel_Px(panel->middle, panel->list, panel->middle, panel->list);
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
        (void)add_words(Steel_Px(x - 40.0f, y - STEEL_LINE, x + 40.0f, y + STEEL_LINE), FACE_MENU, light, words[part]);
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
    MwuiNode *arrow = add_icon(UI_ART_ARROWS_UPRIGHT, x, y, STEEL_ARROW_LONG, STEEL_ARROW_DEEP);
    arrow->part = (MwuiCells){0, up ? 0.0f : (float)(STEEL_ARROW_LONG - STEEL_ARROW_DEEP), STEEL_ARROW_LONG, STEEL_ARROW_DEEP};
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
        MwuiNode *line = add_words(Steel_Px(icons + 34.0f, y - STEEL_LINE, panel->middle + panel->half, y + STEEL_LINE), FACE_SMALL,
                                   LIGHT_HEAD, words[i]);
        line->align = MWUI_ALIGN_LEFT;
    }
    add_upright(true, icons, high - 13.0f);
    add_upright(false, icons, high + 13.0f);
    (void)add_icon(UI_ART_ARROW_LEFT, icons - 13.0f, places, STEEL_ARROW_DEEP, STEEL_ARROW_LONG);
    (void)add_icon(UI_ART_ARROW_RIGHT, icons + 13.0f, places, STEEL_ARROW_DEEP, STEEL_ARROW_LONG);
    const float left = icons - 36.0f, arrows = 24.0f;
    const MwuiCells cap = Steel_Px(left, done - STEEL_LINE, icons + 26.0f, done + STEEL_LINE);
    add_words(cap, FACE_SMALL, LIGHT_HEAD, "")->text_key = k_confirm_cap;
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_UP, Steel_Px(left, high - 26.0f, icons + 36.0f, high));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_DOWN, Steel_Px(left, high, icons + 36.0f, high + 24.0f));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_LEFT, Steel_Px(left, places - arrows, icons, places + arrows));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_ARROW_RIGHT, Steel_Px(icons, places - arrows, icons + 36.0f, places + arrows));
    (void)add_row(MWUI_BUTTON, player, PLAYER_ROW_DONE, Steel_Px(left, done - 24.0f, icons + 214.0f, done + STEEL_LINE));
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
    const MwuiCells nowhere = Steel_Px(panel->middle, panel->list, panel->middle, panel->list);
    for (int i = 0; i < PAK_NAME_CHARS; ++i)
        add_letter(who, panel, i, first + pitch * (float)i);
    const int row = who->turns % 2 ? PLAYER_ROW_LETTER_ODD : PLAYER_ROW_LETTER;
    MwuiStep *letter = add_row(MWUI_CHOICE, player, row,
                               Steel_Px(at - 0.5f * pitch, panel->list - STEEL_LINE, at + 0.5f * pitch, panel->list + STEEL_LINE));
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
    s_page.count = SteelSquare_Build(STEEL_SQUARE_LARGE, s_page.node);
    add_icon(naming ? UI_ART_PAK_CREATE : UI_ART_PAK_LOAD, STEEL_MIDDLE, 92.0f, BOXED_WIDE, BOXED_HIGH)->alpha = ALPHA_EMBLEM;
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
        const MwuiCells who = Steel_Px(left, y - STEEL_LINE, status, y + STEEL_LINE);
        const MwuiCells how = Steel_Px(status, y - STEEL_LINE, right, y + STEEL_LINE);
        add_words(who, FACE_SMALL, lights[phase], name)->align = MWUI_ALIGN_LEFT;
        add_words(how, FACE_SMALL, lights[phase], words[phase])->align = MWUI_ALIGN_LEFT;
    }
}

/**
 * Measures the open window.
 * @return Half its width in pixels of the reference window, never less than the page takes, and half of the reference window
 *         before there is a target.
 */
static float window_half(void)
{
    const float least = 0.5f * (float)MWUI_PAGE_COLUMNS * STEEL_GRID_PX;
    float w = 0.0f, h = 0.0f;
    UI_SceneTarget(&w, &h);
    if (!(w > 0.0f) || !(h > 0.0f))
        return STEEL_MIDDLE;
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
    const float square = SteelSquare_Outer(STEEL_SQUARE_SMALL);
    const float away = 0.5f * (s_window_half + square), room = 0.5f * (s_window_half - square) - CORNER_CLEAR;
    panel.middle = corner % 2 == 0 ? STEEL_MIDDLE - away : STEEL_MIDDLE + away;
    panel.half = room < CORNER_HALF ? room : CORNER_HALF;
    return panel;
}

/** Builds the page of two to eight players: a corner for each who picks around the small square. */
static void page_corners(void)
{
    s_page.count = SteelSquare_Build(STEEL_SQUARE_SMALL, s_page.node);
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
}
