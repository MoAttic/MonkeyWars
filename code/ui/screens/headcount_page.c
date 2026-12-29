/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of Screen 1, HOW MANY PLAYERS, and Screen 2, PLAYERS AND BOTS, over the state of headcount.h. Both stand on
 * the large steel square of Player Select, which is Screen 3, with every word in one of the two menu fonts of the cartridge.
 */
#include "ui/screens/headcount.h"

#include <stdio.h>
#include <stdlib.h>

#include "input/in_players.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/archive_art.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

/** The alphas of an arrow that leads on and of one that leads nowhere. */
enum { ALPHA_ARROW = 200, ALPHA_ARROW_IDLE = 100 };
/** The most nodes and the most words of a screen. Screen 1 has a row, its words, two arrows, a heading and BACK. */
enum { PAGE_NODES = STEEL_SQUARE_NODES + 2 * HEADCOUNT_ROWS_SHOWN + 12, WORD_BYTES = 24 };

/** The middles down of the two arrows of Screen 1, in pixels of the reference window. */
#define ARROW_UP_Y 370.0f
#define ARROW_DOWN_Y 725.0f
/** The rows of Screen 2: the first one, the left edge of its name, the middles of its arrows and its value, and the middles of BACK
 * and CONTINUE. */
#define SPLIT_FIRST_Y 476.0f
#define SPLIT_NAME_X 635.0f
#define SPLIT_LEFT_X 1100.0f
#define SPLIT_VALUE_X 1181.0f
#define SPLIT_RIGHT_X 1262.0f
#define SPLIT_BACK_X 770.0f
#define SPLIT_CONTINUE_X 1128.0f

/** The page being built. One screen is built at a time and stays until the next build. */
typedef struct Page {
    MwuiNode node[PAGE_NODES];
    char words[PAGE_NODES][WORD_BYTES];
    int count;
    MwuiNode root;
} Page;

static Page s_page;
/** The place in the list of the first row Screen 1 shows. */
static int s_top;

static const MwuiWiden k_window = {.most = 0.0f};

/**
 * Appends one node to the page.
 * @param node The node.
 * @return The node in the page.
 */
static MwuiNode *add(MwuiNode node) {
    if (s_page.count >= PAGE_NODES) {
        (void)fprintf(stderr, "headcount: more than %d nodes\n", (int)PAGE_NODES);
        abort();
    }
    s_page.node[s_page.count] = node;
    return &s_page.node[s_page.count++];
}

/** Starts a page with the rock and the steel. */
static void start(void) {
    s_page.count = SteelSquare_Build(STEEL_SQUARE_LARGE, s_page.node);
}

/**
 * Ends the page.
 * @return Its root.
 */
static const MwuiNode *finish(void) {
    s_page.root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_window, .children = s_page.node, .child_count = s_page.count};
    return &s_page.root;
}

/**
 * Gives the box of a line.
 * @param middle The middle across in pixels of the reference window.
 * @param y The middle down.
 * @param half Half its width.
 * @return The box on the menu grid.
 */
static MwuiCells line_box(float middle, float y, float half) {
    return Steel_Px(middle - half, y - STEEL_LINE, middle + half, y + STEEL_LINE);
}

/**
 * Appends a line of words in the large font. A line with the id of a row lights up with it.
 * @param id The row, 0 for none.
 * @param cells Its box, with the words in the middle.
 * @param words The words.
 * @return The line.
 */
static MwuiNode *add_words(int id, MwuiCells cells, const char *words) {
    MwuiNode *node = add((MwuiNode){.kind = MWUI_LABEL, .id = id, .bare = 1, .align = MWUI_ALIGN_CENTRE, .cells = cells});
    char *held = s_page.words[s_page.count - 1];
    Com_Text(held, WORD_BYTES, "%c%s", MWUI_LITERAL_PREFIX, words);
    node->text_key = held;
    return node;
}

/**
 * Appends a line of words in the small gold font of the headings.
 * @param id The row, 0 for none.
 * @param cells Its box.
 * @param words The words.
 */
static void add_small(int id, MwuiCells cells, const char *words) {
    MwuiNode *node = add_words(id, cells, words);
    node->thin = 1;
    node->bank = UI_FONT_STYLE_THIN_GOLD;
}

/**
 * Appends the box of a row that takes the cursor and has no words of its own.
 * @param kind MWUI_BUTTON or MWUI_CHOICE.
 * @param id The row.
 * @param cells The box.
 * @param step The rows its directions lead to, or nullptr for the nearest ones.
 * @return The row.
 */
static MwuiNode *add_row(MwuiKind kind, int id, MwuiCells cells, const MwuiStep *step) {
    return add((MwuiNode){.kind = kind, .id = id, .bare = 1, .cells = cells, .step = step});
}

/**
 * Appends an arrow of the archive.
 * @param key Its record.
 * @param middle The middle across in pixels of the reference window.
 * @param y The middle down.
 * @param wide The width in pixels of the archive.
 * @param high The height.
 * @return The picture.
 */
static MwuiNode *add_arrow(const char *key, float middle, float y, int wide, int high) {
    const float half_w = 0.5f * STEEL_TEXEL * (float)wide, half_h = 0.5f * STEEL_TEXEL * (float)high;
    return add((MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_ARROW_IDLE,
                          .cells = Steel_Px(middle - half_w, y - half_h, middle + half_w, y + half_h)});
}

/**
 * Appends one of the two upright arrows of Screen 1, which are one picture. It is bright while rows are out of sight on its side.
 * @param up True for the arrow that points up.
 * @param more True when the list goes on there.
 */
static void add_upright(bool up, bool more) {
    MwuiNode *arrow = add_arrow(UI_ART_ARROWS_UPRIGHT, STEEL_MIDDLE, up ? ARROW_UP_Y : ARROW_DOWN_Y, STEEL_ARROW_LONG,
                                STEEL_ARROW_DEEP);
    arrow->part = (MwuiCells){0, up ? 0.0f : (float)(STEEL_ARROW_LONG - STEEL_ARROW_DEEP), STEEL_ARROW_LONG, STEEL_ARROW_DEEP};
    arrow->alpha = more ? ALPHA_ARROW : ALPHA_ARROW_IDLE;
}

/**
 * Turns the list of Screen 1 so that the row under the cursor shows, with the next one on each side the list goes on.
 * @param at The place of the row in the list, or -1 for a cursor on BACK, which leaves the list where it is.
 * @param count The rows of the list.
 */
static void turn_list(int at, int count) {
    const int last = count > HEADCOUNT_ROWS_SHOWN ? count - HEADCOUNT_ROWS_SHOWN : 0;
    if (at >= 0 && at <= s_top) {
        s_top = at - 1;
    } else if (at >= s_top + HEADCOUNT_ROWS_SHOWN - 1) {
        s_top = at - HEADCOUNT_ROWS_SHOWN + 2;
    }
    s_top = s_top > last ? last : s_top;
    s_top = s_top < 0 ? 0 : s_top;
}

/**
 * Builds Screen 1: HOW MANY PLAYERS, a row for each number of fighters and BACK. An open starts on the number chosen last.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root, which stays until the next build, or nullptr for limits with no number or too many.
 */
static const MwuiNode *build_total(void *state, int *focus_id) {
    const HeadcountChoice *choice = Headcount_Choice();
    const int first = choice->limits.min_total, count = choice->limits.max_total - first + 1;
    (void)state;
    if (first < 1 || count < 1 || choice->limits.max_total > COM_SEAT_MAX) {
        return nullptr;
    }
    const bool opens = *focus_id == 0;
    int at = *focus_id - HEADCOUNT_ID_TOTAL - first;
    if (*focus_id == HEADCOUNT_ID_BACK) {
        at = -1;
    } else if (*focus_id < HEADCOUNT_ID_TOTAL || at < 0 || at >= count) {
        at = choice->count.humans + choice->count.bots - first;
        at = at < 0 || at >= count ? 0 : at;
        *focus_id = HEADCOUNT_ID_TOTAL + first + at;
    }
    s_top = opens ? 0 : s_top;
    turn_list(at, count);
    start();
    add_small(0, line_box(STEEL_MIDDLE, STEEL_HEAD, STEEL_HALF), "HOW MANY PLAYERS");
    if (count > HEADCOUNT_ROWS_SHOWN) {
        add_upright(true, s_top > 0);
        add_upright(false, s_top + HEADCOUNT_ROWS_SHOWN < count);
    }
    for (int i = 0; i < HEADCOUNT_ROWS_SHOWN && s_top + i < count; i++) {
        const int total = first + s_top + i;
        const MwuiCells box = line_box(STEEL_MIDDLE, STEEL_LIST + STEEL_PITCH * (float)i, STEEL_HALF);
        char words[WORD_BYTES - 1];
        Com_Text(words, sizeof words, "%d PLAYER%s", total, total == 1 ? "" : "S");
        (void)add_row(MWUI_BUTTON, HEADCOUNT_ID_TOTAL + total, box, nullptr);
        (void)add_words(HEADCOUNT_ID_TOTAL + total, box, words);
    }
    const MwuiCells foot = line_box(STEEL_MIDDLE, STEEL_FOOT, 110.0f);
    (void)add_row(MWUI_BUTTON, HEADCOUNT_ID_BACK, foot, nullptr);
    add_small(HEADCOUNT_ID_BACK, foot, "BACK");
    return finish();
}

/**
 * Appends HUMANS or BOTS: its name, its value and an arrow on each side of the value. With one way to share the fighters out the row
 * takes no cursor and has no arrows.
 * @param row The row.
 * @param value The value.
 * @param step The rows its directions lead to, or nullptr for a row that does not turn.
 */
static void add_split_row(HeadcountRow row, int value, const MwuiStep *step) {
    const int id = row == HEADCOUNT_HUMANS ? HEADCOUNT_ID_HUMANS : HEADCOUNT_ID_BOTS;
    const float y = SPLIT_FIRST_Y + (row == HEADCOUNT_HUMANS ? 0.0f : STEEL_PITCH);
    char number[12];
    Com_Text(number, sizeof number, "%d", value);
    MwuiNode *box = add_row(MWUI_CHOICE, id, line_box(STEEL_MIDDLE, y, STEEL_HALF), step);
    MwuiNode *name = add_words(id, Steel_Px(SPLIT_NAME_X, y - STEEL_LINE, SPLIT_LEFT_X - 40.0f, y + STEEL_LINE),
                               row == HEADCOUNT_HUMANS ? "HUMANS" : "BOTS");
    MwuiNode *shown = add_words(id, line_box(SPLIT_VALUE_X, y, 60.0f), number);
    name->align = MWUI_ALIGN_LEFT;
    if (!step) {
        box->disabled = name->disabled = shown->disabled = 1;
        name->undimmed = shown->undimmed = 1;
        return;
    }
    MwuiNode *left = add_arrow(UI_ART_ARROW_LEFT, SPLIT_LEFT_X, y, STEEL_ARROW_DEEP, STEEL_ARROW_LONG);
    left->id = left->turns_back = id;
    add_arrow(UI_ART_ARROW_RIGHT, SPLIT_RIGHT_X, y, STEEL_ARROW_DEEP, STEEL_ARROW_LONG)->id = id;
}

/**
 * Finds the row Screen 2 has the cursor on.
 * @param focus The row under the cursor, 0 for none.
 * @param turns Whether HUMANS and BOTS take the cursor.
 * @param seated Whether CONTINUE takes it.
 * @return That row while the page holds it, else HUMANS, or CONTINUE when nothing turns.
 */
static int split_focus(int focus, bool turns, bool seated) {
    const bool on_split = focus == HEADCOUNT_ID_HUMANS || focus == HEADCOUNT_ID_BOTS;
    const bool row = turns && on_split;
    const bool go = seated && focus == HEADCOUNT_ID_CONTINUE;
    const bool back = focus == HEADCOUNT_ID_BACK;
    if (row || go || back) {
        return focus;
    }
    if (turns) {
        return HEADCOUNT_ID_HUMANS;
    }
    return seated ? HEADCOUNT_ID_CONTINUE : HEADCOUNT_ID_BACK;
}

/**
 * Builds Screen 2: PLAYERS AND BOTS, HUMANS, BOTS, BACK and CONTINUE. With more humans than pads a line says so and CONTINUE is dim.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on HUMANS.
 * @return The root, which stays until the next build, or nullptr for a count outside its limits.
 */
static const MwuiNode *build_split(void *state, int *focus_id) {
    static MwuiStep steps[4];
    const HeadcountChoice *choice = Headcount_Choice();
    const Headcount count = choice->count;
    (void)state;
    if (!Headcount_Fits(&choice->limits, count)) {
        return nullptr;
    }
    const bool turns = Headcount_Turns(&choice->limits, count), seated = Headcount_Seated(count);
    const int over = turns ? HEADCOUNT_ID_BOTS : 0;
    steps[0] = (MwuiStep){.down = HEADCOUNT_ID_BOTS};
    steps[1] = (MwuiStep){.up = HEADCOUNT_ID_HUMANS, .down = seated ? HEADCOUNT_ID_CONTINUE : HEADCOUNT_ID_BACK};
    steps[2] = (MwuiStep){.up = over, .right = seated ? HEADCOUNT_ID_CONTINUE : 0};
    steps[3] = (MwuiStep){.up = over, .left = HEADCOUNT_ID_BACK};
    *focus_id = split_focus(*focus_id, turns, seated);
    start();
    add_small(0, line_box(STEEL_MIDDLE, STEEL_HEAD, STEEL_HALF), "PLAYERS AND BOTS");
    if (!seated) {
        char pads[WORD_BYTES - 1];
        Com_Text(pads, sizeof pads, "%d CONTROLLERS AT MOST", (int)IN_PLAYERS);
        add_small(0, line_box(STEEL_MIDDLE, STEEL_NOTICE, STEEL_HALF), pads);
    }
    add_split_row(HEADCOUNT_HUMANS, count.humans, turns ? &steps[0] : nullptr);
    add_split_row(HEADCOUNT_BOTS, count.bots, turns ? &steps[1] : nullptr);
    const MwuiCells back = line_box(SPLIT_BACK_X, STEEL_FOOT, 100.0f), go = line_box(SPLIT_CONTINUE_X, STEEL_FOOT, 170.0f);
    (void)add_row(MWUI_BUTTON, HEADCOUNT_ID_BACK, back, &steps[2]);
    (void)add_words(HEADCOUNT_ID_BACK, back, "BACK");
    add_row(MWUI_BUTTON, HEADCOUNT_ID_CONTINUE, go, &steps[3])->disabled = !seated;
    add_words(HEADCOUNT_ID_CONTINUE, go, "CONTINUE")->disabled = !seated;
    return finish();
}

/**
 * Answers the text callback of the registry. Every word of both screens is literal in its tree.
 * @param state Unused.
 * @param key The text key.
 * @return nullptr.
 */
static const char *no_words(void *state, const char *key) {
    (void)state;
    (void)key;
    return nullptr;
}

/** Registers Screen 1 and Screen 2, and stops the process on a refusal. */
void UI_ScreensHeadcount(void) {
    static const UI_ScreenDef defs[] = {
        {.owner = HEADCOUNT_SCREEN_TOTAL, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
         .name = "How many players", .build = build_total, .text = no_words},
        {.owner = HEADCOUNT_SCREEN_SPLIT, .type = &UI_SCREEN_MENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
         .name = "Players and bots", .build = build_split, .text = no_words}};
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        const int status = UI_ScreenRegister(&defs[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "headcount screen %d refused with status %d\n", defs[i].owner, status);
            abort();
        }
    }
}
