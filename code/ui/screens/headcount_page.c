/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of the screen that asks who plays, over the state of headcount.h. It stands on the wide steel square, whose
 * doors slide in and land, with every word in one of the two menu fonts of the cartridge. Each warrior is a slot: yellow with the
 * leaping figure for a human, steel with the skull for a bot. Both rows grow from the middle, and a free place is not drawn.
 */
#include "ui/screens/headcount.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/archive_art.h"
#include "ui/screens/console_page.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

/** The alpha of an arrow that leads on while the cursor is elsewhere, of one that leads nowhere, and of the scanlines on a slot. */
enum { ALPHA_ARROW = 200, ALPHA_ARROW_IDLE = 70, ALPHA_LINES = 64 };
/** The nodes of one slot, which are its ground, the light on it, its symbol and its scanlines, and those beside the slots: the
 * heading, the row in force with two arrows, two counts, and CONTINUE and GO BACK with their words. */
enum { SLOT_NODES = 4, OTHER_NODES = 10 };
enum { PAGE_NODES = STEEL_SQUARE_NODES + SLOT_NODES * COM_SEAT_MAX + OTHER_NODES, WORD_BYTES = 24 };

/** The middles of the lines in pixels of the reference window, the heading and the two counts, and those of the arrows. */
#define HEADING_Y 262.0f
#define HUMANS_Y 704.0f
#define BOTS_Y 766.0f
#define ARROW_LEFT_X 412.0f
#define ARROW_RIGHT_X 1508.0f

/** How many times larger the words are than those of a page of the archive, for the room of the wide square: the heading, and the
 * counts and the buttons. */
static constexpr float HEADING_LETTERS = 1.2f, LINE_LETTERS = 1.3f;

/** The room of a full row of slots and the gap between two of them, in pixels of the reference window. */
static constexpr float ROW_WIDE = 984.0f, SLOT_GAP = 15.0f;

/** The rows of cells between the top of the row that turns and its slots. */
static constexpr float ROW_CLEAR = 3.0f;

/** How a row of warriors stands while it has at most so many: its columns, the rows of cells of a slot and the tops of its lines.
 * Every top is an even row, so the scanlines on a slot run on from those of the page. */
typedef struct RowLook {
    int most, columns, high;
    int top[2];
} RowLook;

/** Both rows get smaller slots as they grow in number. The last look of each holds the most there can be. */
static const RowLook k_humans_looks[] = {{4, 4, 24, {66, 0}}, {8, 8, 22, {66, 0}}};
static const RowLook k_bots_looks[] = {{4, 4, 24, {104, 0}}, {8, 8, 22, {104, 0}}, {16, 8, 17, {96, 116}}};
static_assert(COM_SEAT_LOCAL_MAX == 8 && COM_SEAT_MAX == 16, "the last looks have a slot for every person and for every seat");

/** A kind of warrior: its symbol, the part of the picture that is drawn, the texels that fit across and down a slot, and the colours
 * of the symbol and of the top and the foot of the slot. */
typedef struct Kind {
    const char *symbol;
    MwuiCells part;
    float across, down;
    uint32_t ink, light, ground;
} Kind;

/** The picture of the figure has a frame around it. The part leaves it out, with a clear texel to spare on every side. The colours are
 * those under the scanlines, which take a fourth of the light. */
static const Kind k_human = {UI_ART_FIGURE, {5, 3, 20, 18}, 23.0f, 22.0f, 0x2C1A00, 0xFFAB00, 0xC88500};
/** The same slots once the humans are accepted and the bots turn in their place. */
static const Kind k_human_dim = {UI_ART_FIGURE, {5, 3, 20, 18}, 23.0f, 22.0f, 0x261600, 0xB07600, 0x8A5C00};
static const Kind k_bot = {UI_ART_SKULL, {0, 0, 32, 32}, 32.0f, 32.0f, 0xF8FBFF, 0x666E7A, 0x505862};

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
    (void)add_words(id, y, words, LINE_LETTERS);
}

/**
 * Appends a button with its words.
 * @param id The row.
 * @param y The middle down in pixels of the reference window.
 * @param words The words.
 * @param step The rows its directions lead to.
 */
static void add_button(int id, float y, const char *words, const MwuiStep *step) {
    const float half = 0.5f * (STEEL_GO_BACK - STEEL_CONTINUE);
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = step,
                         .cells = Steel_Px(STEEL_MIDDLE - 170.0f, y - half, STEEL_MIDDLE + 170.0f, y + half)});
    add_small(id, y, words, LINE_LETTERS);
}

/**
 * Appends one slot: its ground, lighter toward the top, the symbol in the middle and the scanlines over both.
 * @param cells The slot.
 * @param kind Who is in it.
 */
static void add_slot(MwuiCells cells, const Kind *kind) {
    (void)add((MwuiNode){.kind = MWUI_FILL, .rgb = kind->ground, .cells = cells});
    (void)add((MwuiNode){.kind = MWUI_FILL, .rgb = kind->light, .fade_down = 1, .cells = cells});
    const float texel = fminf(cells.w / kind->across, cells.h / kind->down);
    const float wide = texel * kind->part.w, high = texel * kind->part.h;
    (void)add((MwuiNode){.kind = MWUI_IMAGE, .text_key = kind->symbol, .fit = MWUI_FIT_STRETCH, .part = kind->part,
                         .rgb = kind->ink,
                         .cells = {cells.x + 0.5f * (cells.w - wide), cells.y + 0.5f * (cells.h - high), wide, high}});
    (void)add((MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = ALPHA_LINES,
                         .cells = cells});
}

/**
 * Appends a row of warriors. Each line of it stands in the middle of the page, however many slots it has.
 * @param look How it stands.
 * @param kind Who is in it.
 * @param count How many.
 */
static void add_row(const RowLook *look, const Kind *kind, int count) {
    const float pitch = (ROW_WIDE + SLOT_GAP) / (float)look->columns;
    for (int i = 0; i < count; i++) {
        const int line = i / look->columns, left_over = count - line * look->columns;
        const int in_line = left_over < look->columns ? left_over : look->columns;
        const float left = STEEL_MIDDLE + pitch * ((float)(i % look->columns) - 0.5f * (float)in_line) + 0.5f * SLOT_GAP;
        MwuiCells cells = Steel_Px(left, 0.0f, left + pitch - SLOT_GAP, 0.0f);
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
 * Appends an arrow of the row in force. It is lit with the row while it has something to do, and dark when it has not.
 * @param id The row.
 * @param look Where a large row stands.
 * @param delta Below zero for the left one, which takes a warrior away, above zero for the right one.
 * @param turns Whether it has something to do.
 */
static void add_arrow(int id, const RowLook *look, int delta, bool turns) {
    const float middle = delta < 0 ? ARROW_LEFT_X : ARROW_RIGHT_X;
    const float y = STEEL_GRID_PX * ((float)look->top[0] + 0.5f * (float)look->high);
    const float half_w = 0.75f * STEEL_TEXEL * (float)STEEL_ARROW_DEEP, half_h = 0.75f * STEEL_TEXEL * (float)STEEL_ARROW_LONG;
    MwuiNode *arrow = add((MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_RIGHT, .fit = MWUI_FIT_STRETCH,
                                     .alpha = ALPHA_ARROW_IDLE,
                                     .cells = Steel_Px(middle - half_w, y - half_h, middle + half_w, y + half_h)});
    if (delta < 0) {
        arrow->text_key = UI_ART_ARROW_LEFT;
        arrow->turns_back = id;
    }
    if (turns) {
        arrow->id = id;
        arrow->alpha = ALPHA_ARROW;
    }
}

/**
 * Appends the row left and right turn, with its arrows. An accept on it leads on, and a press of the pointer turns it.
 * @param choice The choice.
 * @param id The row.
 * @param looks The looks of the row. The arrows stand beside the first one.
 * @param count How many warriors it has.
 * @param words_y The middle down of the last count that lights up with the row, in pixels of the reference window. The box of the
 *        row goes from its slots to the foot of that line, so the pointer and the highlight take all of it.
 * @param step The rows its directions lead to.
 */
static void add_turned(const HeadcountChoice *choice, int id, const RowLook *looks, int count, float words_y, const MwuiStep *step) {
    const float top = ((float)look_for(looks, count)->top[0] - ROW_CLEAR) * STEEL_GRID_PX;
    (void)add((MwuiNode){.kind = MWUI_CHOICE, .id = id, .bare = 1, .bar = MWUI_BAR_CURSOR, .say = MWUI_SAY_PRESS, .step = step,
                         .cells = Steel_Px(STEEL_MIDDLE - STEEL_WIDE_HALF, top, STEEL_MIDDLE + STEEL_WIDE_HALF,
                                           words_y + STEEL_LINE * LINE_LETTERS)});
    add_arrow(id, looks, -1, Headcount_Turns(choice, -1));
    add_arrow(id, looks, 1, Headcount_Turns(choice, 1));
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
    s_page.count = SteelSquare_Build(STEEL_SQUARE_WIDE, s_page.node);
    add_small(0, HEADING_Y, "WARRIORS", HEADING_LETTERS);
    add_turned(choice, row, bots ? k_bots_looks : k_humans_looks, bots ? count.bots : count.humans,
               bots ? BOTS_Y : HUMANS_Y, &steps[0]);
    add_row(look_for(k_humans_looks, count.humans), bots ? &k_human_dim : &k_human, count.humans);
    add_count(row, HUMANS_Y, count.humans, "HUMAN");
    if (bots) {
        add_row(look_for(k_bots_looks, count.bots), &k_bot, count.bots);
        add_count(row, BOTS_Y, count.bots, "BOT");
    }
    add_button(HEADCOUNT_ID_CONTINUE, STEEL_CONTINUE, "CONTINUE", &steps[1]);
    add_button(HEADCOUNT_ID_BACK, STEEL_GO_BACK, "GO BACK", &steps[2]);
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
