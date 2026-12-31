/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of the screen that asks who plays, over the state of headcount.h. It stands on the steel square, whose
 * doors slide in and land, with every word in one of the two menu fonts of the cartridge. Each warrior is a slot: yellow with the
 * leaping figure for a human, steel with the skull for a bot. Both rows grow from the middle, and a free place is not drawn.
 */
#include "ui/screens/headcount.h"

#include <stdio.h>
#include <stdlib.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/archive_art.h"
#include "ui/screens/action_pair.h"
#include "ui/screens/console_page.h"
#include "ui/screens/graphic_row.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

/** The nodes beside the steel and the slots: the heading, the row in force with two arrows, two counts, and CONTINUE and GO BACK with
 * their words. */
enum { OTHER_NODES = 10 };
enum { PAGE_NODES = STEEL_SQUARE_NODES + STEEL_SLOT_NODES * COM_SEAT_MAX + OTHER_NODES, WORD_BYTES = 24 };

/** The middles of the two arrows across, in pixels of the reference window. */
#define ARROW_LEFT_X 412.0f
#define ARROW_RIGHT_X 1508.0f

/** The room of a full row of slots and the gap between two of them, in pixels of the reference window. */
static constexpr float ROW_WIDE = 984.0f, SLOT_GAP = 15.0f;

/** The most slots of a line. */
enum { ROW_COLUMNS = 8 };

/** The width of every slot, whatever the number in its row: the one of which a full line fills the room. */
static constexpr float SLOT_WIDE = (ROW_WIDE - (float)(ROW_COLUMNS - 1) * SLOT_GAP) / (float)ROW_COLUMNS;

/** The rows of cells between the top of the row that turns and its slots. */
static constexpr float ROW_CLEAR = 2.0f;

/** How a row of warriors stands while it has at most so many: the rows of cells of a slot and the tops of its lines. Every top is an
 * even row, so the scanlines on a slot run on from those of the page. The count of a row stands GRAPHIC_ROW_GAP under its last line,
 * and every look of the bots starts below the foot of the count of the humans, so the box of the bots stays clear of it. */
typedef struct RowLook {
    int most, high;
    int top[2];
} RowLook;

/** The last look of each row holds the most there can be. */
static const RowLook k_humans_looks[] = {{8, 24, {66, 0}}};
static const RowLook k_bots_looks[] = {{8, 24, {110, 0}}, {16, 17, {110, 130}}};
static_assert(COM_SEAT_LOCAL_MAX == 8 && COM_SEAT_MAX == 16, "the last looks have a slot for every person and for every seat");

/** The page being built. It stays until the next build. */
typedef struct Page {
    MwuiNode node[PAGE_NODES];
    char words[PAGE_NODES][WORD_BYTES];
    int count;
    MwuiNode root;
} Page;

static Page s_page;
/** The step the page showed last. */
static HeadcountStep s_step;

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

/**
 * Appends a line of words in the large font in the middle of the page. A line with the id of a row lights up with it.
 * @param id The row, 0 for none.
 * @param y The middle down in pixels of the reference window.
 * @param words The words.
 * @param letters How many times larger they are than those of the archive.
 * @return The line.
 */
static MwuiNode *add_words(int id, float y, const char *words, float letters) {
    const float half = STEEL_LINE * letters;
    MwuiNode *node = add((MwuiNode){.kind = MWUI_LABEL, .id = id, .bare = 1, .align = MWUI_ALIGN_CENTRE, .letters = letters,
                                    .cells = Steel_Px(STEEL_MIDDLE - STEEL_WIDE_HALF, y - half, STEEL_MIDDLE + STEEL_WIDE_HALF, y + half)});
    char *held = s_page.words[s_page.count - 1];
    Com_Text(held, WORD_BYTES, "%c%s", MWUI_LITERAL_PREFIX, words);
    node->text_key = held;
    return node;
}

/**
 * Appends a line of words in the small gold font of the headings.
 * @param id The row, 0 for none.
 * @param y The middle down in pixels of the reference window.
 * @param words The words.
 * @param letters How many times larger they are than those of the archive.
 */
static void add_small(int id, float y, const char *words, float letters) {
    MwuiNode *node = add_words(id, y, words, letters);
    node->thin = 1;
    node->bank = UI_FONT_STYLE_THIN_GOLD;
}

/**
 * Appends the number of the warriors of one kind, as 1 HUMAN or 6 BOTS.
 * @param id The row it lights up with.
 * @param y The middle down in pixels of the reference window.
 * @param count The number.
 * @param kind HUMAN or BOT.
 */
static void add_count(int id, float y, int count, const char *kind) {
    char words[WORD_BYTES - 1];
    Com_Text(words, sizeof words, "%d %s%s", count, kind, count == 1 ? "" : "S");
    (void)add_words(id, y, words, STEEL_ACTION_LETTERS);
}

/**
 * Appends one slot.
 * @param cells The slot.
 * @param kind Who is in it.
 */
static void add_slot(MwuiCells cells, const SteelSlot *kind) {
    MwuiNode node[STEEL_SLOT_NODES];
    const int count = SteelSlot_Build(kind, cells, node);
    for (int i = 0; i < count; i++) {
        (void)add(node[i]);
    }
}

/**
 * Appends a row of warriors, whose lines each stand in the middle of the page.
 * @param look How it stands.
 * @param kind Who is in it.
 * @param count How many.
 */
static void add_row(const RowLook *look, const SteelSlot *kind, int count) {
    const float pitch = SLOT_WIDE + SLOT_GAP;
    for (int i = 0; i < count; i++) {
        const int line = i / ROW_COLUMNS, left_over = count - line * ROW_COLUMNS;
        const int in_line = left_over < ROW_COLUMNS ? left_over : ROW_COLUMNS;
        const float left = STEEL_MIDDLE + pitch * ((float)(i % ROW_COLUMNS) - 0.5f * (float)in_line) + 0.5f * SLOT_GAP;
        MwuiCells cells = Steel_Px(left, 0.0f, left + SLOT_WIDE, 0.0f);
        cells.y = (float)look->top[line];
        cells.h = (float)look->high;
        add_slot(cells, kind);
    }
}

/**
 * Finds how a row stands.
 * @param looks The looks of the row, whose last one holds the count.
 * @param count How many warriors it has.
 * @return The first look with room for them.
 */
static const RowLook *look_for(const RowLook *looks, int count) {
    while (count > looks->most) {
        looks++;
    }
    return looks;
}

/**
 * Gives the box of the graphic of a row: from the top of its first line of slots to the foot of its last.
 * @param look How the row stands.
 * @return The box, as wide as the room of a full line.
 */
static MwuiCells graphic_of(const RowLook *look) {
    const int last = look->most > ROW_COLUMNS ? 1 : 0;
    MwuiCells cells = Steel_Px(STEEL_MIDDLE - 0.5f * ROW_WIDE, 0.0f, STEEL_MIDDLE + 0.5f * ROW_WIDE, 0.0f);
    cells.y = (float)look->top[0];
    cells.h = (float)(look->top[last] + look->high - look->top[0]);
    return cells;
}

/**
 * Finds where the count of a row stands: its box starts a small gap under the slots.
 * @param look How the row stands.
 * @return The middle down of the count in pixels of the reference window.
 */
static float count_y(const RowLook *look) {
    return STEEL_GRID_PX * GraphicRow_Caption(graphic_of(look), 0.0f, 0.0f, 0.0f).y + STEEL_LINE * STEEL_ACTION_LETTERS;
}

/**
 * Appends the row left and right turn, with its arrows. An accept on it leads on, and a press of the pointer turns it. The box of the
 * row goes from its slots to the foot of its count, so the pointer and the highlight take the slots, the arrows and the count as one.
 * @param choice The choice.
 * @param id The row.
 * @param looks The looks of the row.
 * @param count How many warriors it has.
 * @param step The rows its directions lead to.
 */
static void add_turned(const HeadcountChoice *choice, int id, const RowLook *looks, int count, const MwuiStep *step) {
    const RowLook *look = look_for(looks, count);
    const float top = ((float)look->top[0] - ROW_CLEAR) * STEEL_GRID_PX;
    const float half_w = 0.75f * STEEL_TEXEL * (float)STEEL_ARROW_DEEP, half_h = 0.75f * STEEL_TEXEL * (float)STEEL_ARROW_LONG;
    const MwuiCells left = Steel_Px(ARROW_LEFT_X - half_w, 0.0f, ARROW_LEFT_X + half_w, 2.0f * half_h);
    const MwuiCells right = Steel_Px(ARROW_RIGHT_X - half_w, 0.0f, ARROW_RIGHT_X + half_w, 2.0f * half_h);
    MwuiNode node[GRAPHIC_ROW_NODES];
    GraphicRow_Build(&(const GraphicRow){.mode = GRAPHIC_ROW_COUNTER, .id = id, .step = step,
                                         .box = Steel_Px(STEEL_MIDDLE - STEEL_WIDE_HALF, top, STEEL_MIDDLE + STEEL_WIDE_HALF,
                                                         count_y(look) + STEEL_LINE * STEEL_ACTION_LETTERS),
                                         .graphic = graphic_of(look), .left = left.x, .right = right.x, .arrow_w = left.w,
                                         .arrow_h = left.h, .takes = Headcount_Turns(choice, -1), .adds = Headcount_Turns(choice, 1)},
                     node);
    for (int i = 0; i < GRAPHIC_ROW_NODES; i++) {
        (void)add(node[i]);
    }
}

/**
 * Builds the screen: WARRIORS, the humans, the bots once the humans are accepted, a count for each, CONTINUE and GO BACK. Nothing
 * that stands moves when the bots appear.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open and a new step start on the row that
 *        turns.
 * @return The root, which stays until the next build, or nullptr for a count outside its limits or of more warriors than there are
 *         slots for.
 */
static const MwuiNode *build(void *state, int *focus_id) {
    static MwuiStep steps[3];
    const HeadcountChoice *choice = Headcount_Choice();
    const Headcount count = choice->count;
    const bool bots = choice->step == HEADCOUNT_STEP_BOTS;
    (void)state;
    const bool fits = bots ? Headcount_Fits(&choice->limits, count) : Headcount_Keep(&choice->limits, count).humans == count.humans;
    if (!fits || count.humans > COM_SEAT_LOCAL_MAX || count.humans + count.bots > COM_SEAT_MAX) {
        return nullptr;
    }
    const int row = bots ? HEADCOUNT_ID_BOTS : HEADCOUNT_ID_HUMANS;
    steps[0] = (MwuiStep){.down = HEADCOUNT_ID_CONTINUE};
    steps[1] = (MwuiStep){.up = row, .down = HEADCOUNT_ID_BACK};
    steps[2] = (MwuiStep){.up = HEADCOUNT_ID_CONTINUE};
    const bool on_button = *focus_id == HEADCOUNT_ID_BACK || *focus_id == HEADCOUNT_ID_CONTINUE;
    if (!on_button || choice->step != s_step) {
        *focus_id = row;
    }
    s_step = choice->step;
    s_page.count = SteelSquare_Build(s_page.node);
    add_small(0, STEEL_HEADING, "WARRIORS", STEEL_HEADING_LETTERS);
    const RowLook *turned = bots ? k_bots_looks : k_humans_looks;
    add_turned(choice, row, turned, bots ? count.bots : count.humans, &steps[0]);
    const RowLook *humans = look_for(k_humans_looks, count.humans);
    add_row(humans, bots ? &STEEL_SLOT_HUMAN_DIM : &STEEL_SLOT_HUMAN, count.humans);
    add_count(bots ? 0 : row, count_y(humans), count.humans, "HUMAN");
    if (bots) {
        const RowLook *look = look_for(k_bots_looks, count.bots);
        add_row(look, &STEEL_SLOT_BOT, count.bots);
        add_count(row, count_y(look), count.bots, "BOT");
    }
    MwuiNode ways[ACTION_PAIR_NODES];
    ActionPair_Build(&(const ActionWay){HEADCOUNT_ID_CONTINUE, "=CONTINUE", &steps[1]}, &(const ActionWay){HEADCOUNT_ID_BACK, "=GO BACK", &steps[2]},
                     0.5f * (float)MWUI_PAGE_COLUMNS, ways);
    for (int i = 0; i < ACTION_PAIR_NODES; i++) {
        (void)add(ways[i]);
    }
    s_page.root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_window, .chrome = PAGE_CHROME_WARRIORS, .children = s_page.node,
                             .child_count = s_page.count};
    return &s_page.root;
}

/**
 * Answers the text callback of the registry. Every word of the screen is literal in its tree.
 * @param state Unused.
 * @param key The text key.
 * @return nullptr.
 */
static const char *no_words(void *state, const char *key) {
    (void)state;
    (void)key;
    return nullptr;
}

/** Registers the screen, and stops the process on a refusal. */
void UI_ScreensHeadcount(void) {
    static const UI_ScreenDef page = {.owner = HEADCOUNT_SCREEN, .type = &UI_SCREEN_CONSOLE, .backdrop = UI_BACKDROP_ROCK,
                                      .layer = UI_LAYER_MENU, .name = "Warriors", .build = build, .text = no_words};
    const int status = UI_ScreenRegister(&page);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "headcount screen refused with status %d\n", status);
        abort();
    }
}
