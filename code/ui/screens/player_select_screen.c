/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of Player Select, built over the state of player_select.h.
 *
 * The page stands on the steel square of the Warriors screen, which stays in its place between the two. Every picture is a record of the
 * menu archive of the cartridge and every word is in one of its two menu fonts. The middle holds the list of the player whose turn it is,
 * or the letters of the name. GUEST stays on the last row of a list too long to show at once, and arrows tell which way more rows
 * follow. Under it stands a slot for each player, as on Warriors: lit with the name for one who is ready, dimmer for
 * the one who picks and dark for one who waits. Once everyone is ready the slots stand in the middle alone. The cursor shows in the light
 * of the words and in the highlight.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak_shelf.h"
#include "motech/status.h"
#include "qcommon/com_letters.h"
#include "qcommon/com_seat.h"
#include "ui/prompt_line.h"
#include "ui/screens/action_pair.h"
#include "ui/screens/console_page.h"
#include "ui/screens/player_select.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/ui_text.h"

/** The most nodes beside the steel and the slots: the rows of a full pak in sight and out of it, or the letters and the hints of a name,
 * with the words of the slots and of the actions. */
enum { OTHER_NODES = 72 };
enum { MAX_NODES = STEEL_SQUARE_NODES + STEEL_SLOT_NODES * COM_SEAT_LOCAL_MAX + OTHER_NODES, MAX_STEPS = 32, WORD_BYTES = 128 };

/** The letters of the line of saved players. */
enum { SAVED_LETTERS = 46 };

/** The two fonts of the menu archive: the one of its menus and the small one of its headings and hints. */
typedef enum Face { FACE_MENU = 0, FACE_SMALL } Face;

/** How bright a line is: a heading, the row under a cursor, any other row and a row that cannot be taken. */
typedef enum Light { LIGHT_HEAD = 0, LIGHT_CURSOR, LIGHT_IDLE, LIGHT_OFF } Light;

/** How much the cartridge blends in, out of 255: the boxed icon and the row under a cursor. */
enum { ALPHA_EMBLEM = 148, ALPHA_CURSOR = 200 };
/** The size of a boxed icon of the archive in its own pixels. */
enum { BOXED_WIDE = 30, BOXED_HIGH = 24 };

/** The middles of the lines in pixels of the reference window: a notice, the first row of the list with the way to the next and half the
 * width of a row, the letters of a name with the way from one to the next, and what the controller does to a name. */
#define NOTICE_Y 326.0f
#define LIST_Y 397.0f
#define LIST_PITCH 71.0f
#define LIST_HALF 370.0f
/** The middle of the arrows of a list that scrolls, right of its longest words. */
#define LIST_ARROWS_X (STEEL_MIDDLE + 320.0f)
#define NAME_Y 410.0f
#define NAME_PITCH 72.0f
#define HINTS_Y 506.0f
#define HINTS_PITCH 60.0f

/** How many times larger the rows and the letters are than those of a page of the archive, and the names under the slots at most. */
static constexpr float LIST_LETTERS = 1.2f, SLOT_LETTERS = 0.8f;

/** How the slots stand: the way from one to the next and the gap between two in pixels of the reference window, the top and the height in
 * rows of cells, and the middle and the letters of the names. Every top is an even row, so the scanlines on a slot run on from those of
 * the page. */
typedef struct SlotLook {
    float pitch, gap;
    int top, high;
    float names, letters;
} SlotLook;

/** The room of the slots under a list, and the way from one to the next while there is room to spare. */
static constexpr float UNDER_ROOM = 984.0f, UNDER_PITCH = 180.0f;
/** The slots once everyone is ready, for up to four players and for more. They have the size of those on Warriors. */
enum { READY_WIDE_MOST = 4 };
static const SlotLook k_ready_wide = {249.75f, 15.0f, 96, 24, 620.0f, LIST_LETTERS};
static const SlotLook k_ready_narrow = {124.875f, 15.0f, 96, 24, 620.0f, LIST_LETTERS};
/** The middle of the pak names over them. */
#define NUMBERS_Y 436.0f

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
 * @param x The middle across in pixels.
 * @param y The middle down.
 * @param half Half the room across.
 * @param letters How many times larger they are than those of the archive. A line with less room is smaller.
 * @param face The font.
 * @param light How bright it is.
 * @param words The words.
 * @return The line, its words in the middle of the room.
 */
static MwuiNode *add_words(float x, float y, float half, float letters, Face face, Light light, const char *words)
{
    const float high = STEEL_LINE * letters;
    MwuiNode *node = add((MwuiNode){.kind = MWUI_LABEL, .bare = 1, .fits = 1, .align = MWUI_ALIGN_CENTRE, .letters = letters,
                                    .cells = Steel_Px(x - half, y - high, x + half, y + high), .disabled = light >= LIGHT_IDLE,
                                    .undimmed = light == LIGHT_IDLE, .alpha = light == LIGHT_CURSOR ? ALPHA_CURSOR : 0});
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
 * Appends a line of words across the square.
 * @param y The middle of the line.
 * @param letters How many times larger they are than those of the archive.
 * @param face The font.
 * @param light How bright it is.
 * @param words The words.
 */
static void add_line(float y, float letters, Face face, Light light, const char *words)
{
    (void)add_words(STEEL_MIDDLE, y, STEEL_WIDE_HALF, letters, face, light, words);
}

/**
 * Finds the arrow a secondary press on an arrow of the name entry counts as, which is the one that goes back.
 * @param row The row.
 * @return That row, or -1 for a row that is no arrow.
 */
static int back_arrow(int row)
{
    if (row == PLAYER_ROW_ARROW_UP || row == PLAYER_ROW_ARROW_DOWN)
        return PLAYER_ROW_ARROW_DOWN;
    return row == PLAYER_ROW_ARROW_LEFT || row == PLAYER_ROW_ARROW_RIGHT ? PLAYER_ROW_ARROW_LEFT : -1;
}

/**
 * Appends a row with no words of its own, over what else is drawn there. It belongs to the player whose turn it is, and the highlight
 * goes around the one under the cursor.
 * @param kind MWUI_BUTTON or MWUI_CHOICE.
 * @param row The row.
 * @param cells The box.
 * @return The steps of the row, none until the page names them.
 */
static MwuiStep *add_row(MwuiKind kind, int row, MwuiCells cells)
{
    if (s_page.steps >= MAX_STEPS) {
        (void)fprintf(stderr, "player select: more than %d rows\n", (int)MAX_STEPS);
        abort();
    }
    const int player = PlayerSelect_Active();
    MwuiStep *step = &s_page.step[s_page.steps++];
    const int back = back_arrow(row);
    const int turns_back = back >= 0 ? PlayerSelect_Id(player, back) : 0;
    *step = (MwuiStep){0};
    (void)add((MwuiNode){.kind = kind, .id = PlayerSelect_Id(player, row), .bare = 1, .cells = cells, .step = step,
                         .turns_back = turns_back,
                         .bar = PlayerSelect_Focus(player) == PlayerSelect_Id(player, row) ? MWUI_BAR_STANDS : MWUI_BAR_NONE,
                         .round = row == PLAYER_ROW_CONTINUE || row == PLAYER_ROW_BACK,
                         .disabled = !PlayerSelect_Can(player, row)});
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
 * Gives the light of a row of the player whose turn it is.
 * @param row The row.
 * @return The light.
 */
static Light row_light(int row)
{
    const int player = PlayerSelect_Active();
    const PlayerSelectPanel *panel = &PlayerSelect_State()->panel[player];
    if (panel->phase != PLAYER_NAMING && panel->row == row)
        return LIGHT_CURSOR;
    return PlayerSelect_Can(player, row) ? LIGHT_IDLE : LIGHT_OFF;
}

/**
 * Appends one of the two ways off the page, with the light and the highlight of a row of the player whose turn it is.
 * @param row PLAYER_ROW_CONTINUE or PLAYER_ROW_BACK.
 * @param button The row of the pair.
 * @param words Its words.
 * @return Its steps.
 */
static MwuiStep *add_action(int row, const MwuiNode *button, MwuiNode words)
{
    const Light light = row_light(row);
    words.id = 0; /* the page lights its words itself */
    words.disabled = light >= LIGHT_IDLE;
    words.undimmed = light == LIGHT_IDLE;
    if (light == LIGHT_CURSOR) {
        words.bank = UI_FONT_STYLE_THIN_WHITE; /* as on every other bar with round ends */
    }
    (void)add(words);
    return add_row(MWUI_BUTTON, row, button->cells);
}

/**
 * Appends CONTINUE over GO BACK. CONTINUE is dark and out of reach until everyone is ready.
 * @param above The steps of the last row above them that can be taken, or nullptr for none.
 * @param above_row That row.
 */
static void add_actions(MwuiStep *above, int above_row)
{
    const int player = PlayerSelect_Active();
    const bool ready = PlayerSelect_AllReady();
    MwuiNode ways[ACTION_PAIR_NODES];
    ActionPair_Build(&(const ActionWay){.text_key = "=CONTINUE"}, &(const ActionWay){.text_key = "=GO BACK"}, 0.5f * (float)MWUI_PAGE_COLUMNS, ways);
    MwuiStep *on = add_action(PLAYER_ROW_CONTINUE, &ways[ACTION_ON_ROW], ways[ACTION_ON_WORDS]);
    MwuiStep *foot = add_action(PLAYER_ROW_BACK, &ways[ACTION_BACK_ROW], ways[ACTION_BACK_WORDS]);
    if (ready) {
        on->down = PlayerSelect_Id(player, PLAYER_ROW_BACK);
        foot->up = PlayerSelect_Id(player, PLAYER_ROW_CONTINUE);
    } else if (above) {
        above->down = PlayerSelect_Id(player, PLAYER_ROW_BACK);
        foot->up = PlayerSelect_Id(player, above_row);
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

/**
 * Appends the list of the player whose turn it is: the players of the pak and what makes a new one, as many as show at once, over the two
 * actions. GUEST is pinned in the last place that shows, and the rows over it scroll, with an arrow for each way more of them follow.
 * A row that is out of sight stands on the page with no size while the cursor can step to it, and the list then scrolls.
 */
static void add_list(void)
{
    const int player = PlayerSelect_Active();
    const PlayerSelectPanel *who = &PlayerSelect_State()->panel[player];
    int rows[PLAYER_ROW_COUNT];
    const int count = PlayerSelect_Rows(player, rows), shown = PlayerSelect_Shown();
    MwuiStep *above = nullptr;
    int above_row = PLAYER_ROW_NONE;
    const int scrolled = count - 1, places = shown - 1; /* every row but GUEST, and the places they show in */
    for (int i = 0; i < count; ++i) {
        const bool pinned = i == scrolled;
        const int foot = scrolled < places ? scrolled : places; /* the place of GUEST */
        const int at = pinned ? foot : i - who->top;
        const bool inside = at >= 0 && at < places;
        const bool seen = pinned || inside;
        const float y = LIST_Y + LIST_PITCH * (float)at, high = 0.5f * LIST_PITCH;
        if (seen)
            add_line(y, LIST_LETTERS, FACE_MENU, row_light(rows[i]), row_words(who, rows[i]));
        const MwuiCells box = seen ? Steel_Px(STEEL_MIDDLE - LIST_HALF, y - high, STEEL_MIDDLE + LIST_HALF, y + high)
                                   : Steel_Px(STEEL_MIDDLE, LIST_Y, STEEL_MIDDLE, LIST_Y);
        MwuiStep *step = add_row(MWUI_BUTTON, rows[i], box);
        if (!PlayerSelect_Can(player, rows[i]))
            continue;
        if (above) {
            step->up = PlayerSelect_Id(player, above_row);
            above->down = PlayerSelect_Id(player, rows[i]);
        }
        above = step;
        above_row = rows[i];
    }
    if (who->top > 0)
        add_upright(true, LIST_ARROWS_X, LIST_Y);
    if (who->top + places < scrolled)
        add_upright(false, LIST_ARROWS_X, LIST_Y + LIST_PITCH * (float)(places - 1));
    add_actions(above, above_row);
}

/**
 * Appends one letter of a name on its line. The one being typed has the light of the cursor.
 * @param who The player.
 * @param index The letter.
 * @param x Its middle across in pixels.
 */
static void add_letter(const PlayerSelectPanel *who, int index, float x)
{
    const size_t start = Com_LettersFirst(who->name, (size_t)index), end = Com_LettersFirst(who->name, (size_t)index + 1);
    char words[2][COM_UTF8_MOST + 1] = {"_"};
    memcpy(words[1], who->name + start, end - start); /* nothing for a place without a letter */
    const bool blank = end == start || words[1][0] == ' ';
    static const float drop[2] = {12.0f, 0.0f}; /* the line stands clear of the foot of its letter */
    const Light light = index == who->cursor ? LIGHT_CURSOR : LIGHT_IDLE;
    for (int part = 0; part < (blank ? 1 : 2); ++part)
        (void)add_words(x, NAME_Y + drop[part], 48.0f, LIST_LETTERS, FACE_MENU, light, words[part]);
}

/** The text key of the keycap of the confirm input, which is read again at every draw. */
static const char k_confirm_cap[] = "player.confirm.cap";

/**
 * Appends the soft light behind what a press of the pointer takes in the hints, there while the pointer is on it.
 * @param row The row of the press.
 * @param cells The box of what it lights.
 */
static void add_hint_glow(int row, MwuiCells cells)
{
    static constexpr float REACH = (float)UI_SHADE_GLOW_REACH;
    (void)add((MwuiNode){.kind = MWUI_FILL, .id = PlayerSelect_Id(PlayerSelect_Active(), row), .glow = REACH, .lights = MWUI_LIGHTS_POINTED,
                         .cells = {cells.x - 0.5f * REACH, cells.y - 0.5f * REACH, cells.w + REACH, cells.h + REACH}});
}

/** Appends what the controller does to a name: the arrows for the letters and the places, and the button that ends it. */
static void add_hints(void)
{
    static const char *const words[] = {"- LETTERS", "- NEXT SLOT", "- DONE"};
    static constexpr float ICONS = STEEL_MIDDLE - 154.0f, LEFT = ICONS - 36.0f, HALF = 220.0f;
    static constexpr float HIGH = HINTS_Y, PLACES = HIGH + HINTS_PITCH, DONE = PLACES + HINTS_PITCH, ARROWS = 24.0f;
    add_hint_glow(PLAYER_ROW_ARROW_UP, Steel_Px(ICONS - 24.0f, HIGH - 24.0f, ICONS + 24.0f, HIGH - 2.0f));
    add_hint_glow(PLAYER_ROW_ARROW_DOWN, Steel_Px(ICONS - 24.0f, HIGH + 2.0f, ICONS + 24.0f, HIGH + 24.0f));
    add_hint_glow(PLAYER_ROW_ARROW_LEFT, Steel_Px(ICONS - 24.0f, PLACES - ARROWS, ICONS - 2.0f, PLACES + ARROWS));
    add_hint_glow(PLAYER_ROW_ARROW_RIGHT, Steel_Px(ICONS + 2.0f, PLACES - ARROWS, ICONS + 24.0f, PLACES + ARROWS));
    add_hint_glow(PLAYER_ROW_DONE, Steel_Px(LEFT, DONE - ARROWS, ICONS + 214.0f, DONE + STEEL_LINE));
    for (int i = 0; i < 3; ++i)
        add_words(ICONS + 34.0f + HALF, HIGH + HINTS_PITCH * (float)i, HALF, 1.0f, FACE_SMALL, LIGHT_HEAD, words[i])->align =
            MWUI_ALIGN_LEFT;
    add_upright(true, ICONS, HIGH - 13.0f);
    add_upright(false, ICONS, HIGH + 13.0f);
    (void)add_icon(UI_ART_ARROW_LEFT, ICONS - 13.0f, PLACES, STEEL_ARROW_DEEP, STEEL_ARROW_LONG);
    (void)add_icon(UI_ART_ARROW_RIGHT, ICONS + 13.0f, PLACES, STEEL_ARROW_DEEP, STEEL_ARROW_LONG);
    add_words(ICONS - 5.0f, DONE, 31.0f, 1.0f, FACE_SMALL, LIGHT_HEAD, "")->text_key = k_confirm_cap;
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_ARROW_UP, Steel_Px(LEFT, HIGH - 26.0f, ICONS + 36.0f, HIGH));
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_ARROW_DOWN, Steel_Px(LEFT, HIGH, ICONS + 36.0f, HIGH + 24.0f));
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_ARROW_LEFT, Steel_Px(LEFT, PLACES - ARROWS, ICONS, PLACES + ARROWS));
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_ARROW_RIGHT, Steel_Px(ICONS, PLACES - ARROWS, ICONS + 36.0f, PLACES + ARROWS));
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_DONE, Steel_Px(LEFT, DONE - ARROWS, ICONS + 214.0f, DONE + STEEL_LINE));
}

/** Appends the name entry of the player whose turn it is: the seven letters on their lines and what the controller does to them. */
static void add_name(void)
{
    const int player = PlayerSelect_Active();
    const PlayerSelectPanel *who = &PlayerSelect_State()->panel[player];
    const float first = STEEL_MIDDLE - 0.5f * NAME_PITCH * (float)(COM_PAKNAME_LETTERS - 1);
    const float at = first + NAME_PITCH * (float)who->cursor, high = STEEL_LINE * LIST_LETTERS;
    const MwuiCells nowhere = Steel_Px(STEEL_MIDDLE, NAME_Y, STEEL_MIDDLE, NAME_Y);
    for (int i = 0; i < (int)COM_PAKNAME_LETTERS; ++i)
        add_letter(who, i, first + NAME_PITCH * (float)i);
    const int row = who->turns % 2 ? PLAYER_ROW_LETTER_ODD : PLAYER_ROW_LETTER;
    MwuiStep *letter = add_row(MWUI_CHOICE, row, Steel_Px(at - 0.5f * NAME_PITCH, NAME_Y - high, at + 0.5f * NAME_PITCH, NAME_Y + high));
    letter->up = PlayerSelect_Id(player, PLAYER_ROW_LETTER_UP);
    letter->down = PlayerSelect_Id(player, PLAYER_ROW_LETTER_DOWN);
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_LETTER_UP, nowhere);
    (void)add_row(MWUI_BUTTON, PLAYER_ROW_LETTER_DOWN, nowhere);
    add_hints();
    add_actions(nullptr, PLAYER_ROW_NONE);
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
    return panel->pak.count == 0 && !panel->pak.room ? "PAK FULL" : nullptr;
}

/**
 * Finds the middle of a slot. The row of them stands in the middle of the page.
 * @param look How the slots stand.
 * @param player Zero based player.
 * @return The pixels across.
 */
static float slot_middle(const SlotLook *look, int player)
{
    return STEEL_MIDDLE + look->pitch * ((float)player - 0.5f * (float)(PlayerSelect_State()->players - 1));
}

/**
 * Appends a slot for each player: lit with the name under it for one who is ready, dimmer for the one who picks and dark for one who
 * waits. No name is taller than GUEST in its slot, so a short name does not tower over a long one.
 * @param look How they stand.
 */
static void add_slots(const SlotLook *look)
{
    static const SteelSlot *const slots[] = {[PLAYER_WAITING] = &STEEL_SLOT_HUMAN_DARK, [PLAYER_PICKING] = &STEEL_SLOT_HUMAN_DIM,
                                             [PLAYER_NAMING] = &STEEL_SLOT_HUMAN_DIM, [PLAYER_READY] = &STEEL_SLOT_HUMAN};
    const PlayerSelectState *state = PlayerSelect_State();
    const float half = 0.5f * (look->pitch - look->gap);
    for (int player = 0; player < state->players; ++player) {
        const PlayerSelectPanel *who = &state->panel[player];
        const float x = slot_middle(look, player);
        MwuiCells cells = Steel_Px(x - half, 0.0f, x + half, 0.0f);
        cells.y = (float)look->top;
        cells.h = (float)look->high;
        MwuiNode node[STEEL_SLOT_NODES];
        const int count = SteelSlot_Build(slots[who->phase], cells, node);
        for (int i = 0; i < count; ++i)
            (void)add(node[i]);
        if (who->phase == PLAYER_READY)
            add_words(x, look->names, half, look->letters, FACE_MENU, LIGHT_HEAD,
                      row_words(who, who->pick == PLAYER_PICK_GUEST ? PLAYER_ROW_GUEST : who->pick))
                ->tall_as = row_words(who, PLAYER_ROW_GUEST);
    }
}

/**
 * Names the Controller Pak a player reads.
 * @param panel The player.
 * @param out Receives the words.
 */
static void pak_of(const PlayerSelectPanel *panel, char out[PAK_SHOWN_TEXT])
{
    const char *path = IN_PakShelfPath(panel->slot);
    if (path[0] == '\0')
        Com_Text(out, PAK_SHOWN_TEXT, "%s", "NO CONTROLLER PAK");
    else
        Pak_ShownName(path, out);
}

/**
 * Appends the saved players of a pak on one line, as many as fit whole. Dots stand for the rest.
 * @param panel The player.
 */
static void add_saved(const PlayerSelectPanel *panel)
{
    static const char more[] = " ...";
    char line[WORD_BYTES - 1] = "SAVED:"; /* a byte of the words of a node is the mark of literal words */
    size_t used = strlen(line), letters = used;
    for (int place = 0; place < PAK_PLAYERS; ++place) {
        const char *name = panel->pak.name[place];
        if (name[0] == '\0')
            continue;
        letters += 1;
        for (size_t at = 0, size = strlen(name); at < size; ++letters)
            (void)Com_LetterNext(name, size, &at);
        if (letters + sizeof more - 1 > SAVED_LETTERS) {
            Com_Text(line + used, sizeof line - used, "%s", more);
            break;
        }
        Com_Text(line + used, sizeof line - used, " %s", name);
        used = strlen(line);
    }
    if (panel->pak.count > 0)
        add_line(NOTICE_Y, 1.0f, FACE_SMALL, LIGHT_IDLE, line);
}

/** Builds the page of a player's turn: whose pak it is, the boxed icon over the square, and the list or the name over the slots of everyone. */
static void page_turn(void)
{
    const PlayerSelectState *state = PlayerSelect_State();
    const PlayerSelectPanel *who = &state->panel[state->turn];
    const bool naming = who->phase == PLAYER_NAMING, alone = state->players == 1;
    const char *notice = notice_of(who);
    char pak[PAK_SHOWN_TEXT];
    char heading[WORD_BYTES];
    pak_of(who, pak);
    const char *own = naming ? "NEW PLAYER ON " : "";
    if (alone)
        Com_Text(heading, sizeof heading, "%s%s", own, pak);
    else
        Com_Text(heading, sizeof heading, "P%d - %s%s", state->turn + 1, own, pak);
    add_icon(naming ? UI_ART_PAK_CREATE : UI_ART_PAK_LOAD, STEEL_MIDDLE, 92.0f, BOXED_WIDE, BOXED_HIGH)->alpha = ALPHA_EMBLEM;
    add_line(STEEL_HEADING, STEEL_HEADING_LETTERS, FACE_SMALL, LIGHT_HEAD, heading);
    if (notice)
        add_line(NOTICE_Y, 1.0f, FACE_SMALL, LIGHT_IDLE, notice);
    else if (naming)
        add_saved(who);
    if (naming)
        add_name();
    else
        add_list();
    if (alone)
        return;
    const SlotLook under = {fminf(UNDER_PITCH, UNDER_ROOM / (float)state->players), 20.0f, 138, 14, 762.0f, SLOT_LETTERS};
    add_slots(&under);
}

/** Builds the page once everyone is ready: the slots with their paks and names in the middle, over the two actions. */
static void page_ready(void)
{
    const PlayerSelectState *state = PlayerSelect_State();
    const SlotLook *look = state->players > READY_WIDE_MOST ? &k_ready_narrow : &k_ready_wide;
    add_icon(UI_ART_PAK_LOAD, STEEL_MIDDLE, 92.0f, BOXED_WIDE, BOXED_HIGH)->alpha = ALPHA_EMBLEM;
    add_line(STEEL_HEADING, STEEL_HEADING_LETTERS, FACE_SMALL, LIGHT_HEAD, "PLAYERS");
    for (int player = 0; player < state->players; ++player) {
        char pak[PAK_SHOWN_TEXT];
        pak_of(&state->panel[player], pak);
        (void)add_words(slot_middle(look, player), NUMBERS_Y, 0.5f * (look->pitch - look->gap), 1.0f, FACE_SMALL, LIGHT_HEAD, pak);
    }
    add_slots(look);
    add_actions(nullptr, PLAYER_ROW_NONE);
}

/**
 * Tells whether every name of a panel ends.
 * @param panel The panel.
 * @return True when each does.
 */
static bool names_end(const PlayerSelectPanel *panel)
{
    for (int place = 0; place < PAK_PLAYERS; ++place)
        if (!memchr(panel->pak.name[place], '\0', sizeof panel->pak.name[place]))
            return false;
    return memchr(panel->name, '\0', sizeof panel->name) != nullptr;
}

/**
 * Tells whether the page can show a panel: every index is inside its table and its phase fits the turn.
 * @param panel The panel.
 * @param player Its player, zero based.
 * @param turn The player whose turn it is.
 * @return True for a panel the page can show.
 */
static bool panel_valid(const PlayerSelectPanel *panel, int player, int turn)
{
    const bool phase_ok = (unsigned)panel->phase <= PLAYER_READY;
    const bool cursor_ok = panel->cursor >= 0 && panel->cursor < (int)COM_PAKNAME_LETTERS;
    const bool row_ok = panel->row >= PLAYER_ROW_NONE && panel->row < PLAYER_ROW_COUNT;
    const bool pick_ok = panel->pick >= PLAYER_PICK_GUEST && panel->pick < PAK_PLAYERS;
    const bool top_ok = panel->top >= 0 && panel->top <= PAK_PLAYERS;
    const bool ready_ok = (panel->phase == PLAYER_READY) == (player < turn);
    const bool turn_ok = ready_ok && (panel->phase == PLAYER_WAITING) == (player > turn);
    const bool places_ok = cursor_ok && row_ok && pick_ok;
    if (!phase_ok || !places_ok || !top_ok)
        return false;
    return turn_ok && names_end(panel);
}

/**
 * Tells whether the page can show the state: every index is inside its table and every string ends.
 * @param state The state.
 * @return True for a state the page can show.
 */
static bool state_valid(const PlayerSelectState *state)
{
    const bool players_ok = state->players >= 1 && state->players <= PLAYER_SELECT_MOST;
    const bool turn_ok = state->turn >= 0 && state->turn <= state->players;
    if (!players_ok || !turn_ok)
        return false;
    for (int player = 0; player < state->players; ++player)
        if (!panel_valid(&state->panel[player], player, state->turn))
            return false;
    return true;
}

const MwuiNode *PlayerSelect_Build(void *state, int *focus_id)
{
    const PlayerSelectState *players = PlayerSelect_State();
    (void)state;
    if (!state_valid(players))
        return nullptr;
    s_page.steps = 0;
    s_page.count = SteelSquare_Build(s_page.node);
    if (PlayerSelect_AllReady())
        page_ready();
    else
        page_turn();
    s_page.root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_window, .chrome = PAGE_CHROME_WARRIORS, .children = s_page.node,
                             .child_count = s_page.count};
    if (focus_id)
        *focus_id = PlayerSelect_Focus(PlayerSelect_Active());
    return &s_page.root;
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
 * Finds the cursor of a controller for the registry.
 * @param state Unused.
 * @param seat Zero based controller.
 * @return The node id, or 0 for a controller that has nothing to do now.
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
                                      .type = &UI_SCREEN_CONSOLE,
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
