/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages of screens 19 and 29, built over the per player Controller Pak model.
 *
 * Every page is the same square of glass in the middle of the scaled rock, in the amber lines and letters of the cartridge's own
 * Controller Pak screen: a title, a tab for each player, the page itself and a foot that says how the card is. A page places its
 * parts itself in design units from the corner of the square, so nothing jumps from one page to the next.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "ui/archive_art.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { MAX_NODES = 112, MAX_ROWS = 16, TEXT_RING = 24, TEXT_BYTES = 96, MESSAGE_LINES = 3, MESSAGE_LINE_CHARS = 26 };

/** The side of the square and the hair of room its glass keeps around the page, in design units. */
#define PANE_SIDE 224.0f
#define PANE_PAD 0.5f
#define PAGE_SIDE (PANE_SIDE - 2.0f * PANE_PAD)

/** The left edge and the width of the lines that part a page. */
#define RULE_X 11.5f
#define RULE_W 200.0f
/** The heights of a line of the page, of a small line and of a line drawn as a rule. */
#define ROW_H 15.0f
#define SMALL_H 8.5f
#define RULE_H 0.7f

/** The strengths of the gold: a frame or rule, a picture of the page, the light behind the row of the cursor, the shown tab. */
enum { GOLD_RULE = 110, GOLD_ART = 220, GOLD_LIGHT = 44, GOLD_TAB = 72 };

/** The nodes of one page. A page that closes and the one that follows it are drawn at once, so each keeps its own. */
typedef struct PageNodes {
    MwuiNode node[MAX_NODES];
    int count;
    MwuiStep step[MAX_ROWS];
    MwuiNode page;
    MwuiNode root;
} PageNodes;

static PageNodes s_pages[PAK_PAGE_COUNT];
static PageNodes *s_page;
static char ring[TEXT_RING][TEXT_BYTES];
static int ring_at;

/**
 * Gives the cells of a box of the page.
 * @param x The left edge from the left edge of the square, in design units.
 * @param y The top edge from the top edge of the square.
 * @param w The width.
 * @param h The height.
 * @return The box on the menu grid, which covers the whole square.
 */
static MwuiCells units(float x, float y, float w, float h)
{
    const float across = (float)MWUI_PAGE_COLUMNS / PAGE_SIDE, down = (float)MWUI_PAGE_ROWS / PAGE_SIDE;
    return (MwuiCells){x * across, y * down, w * across, h * down};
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
 * Appends a line of words in the middle of a box.
 * @param key The text key.
 * @param cells The box.
 * @return The label.
 */
static MwuiNode *add_words(const char *key, MwuiCells cells)
{
    return add((MwuiNode){.kind = MWUI_LABEL, .text_key = key, .bare = 1, .align = MWUI_ALIGN_CENTRE, .cells = cells});
}

/**
 * Appends a row with one press, greyed while it can do nothing.
 * @param id The row id.
 * @param key The text key.
 * @param cells The box.
 * @param usable False for a greyed row.
 */
static void add_row(int id, const char *key, MwuiCells cells, bool usable)
{
    (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = key, .bare = 1, .align = MWUI_ALIGN_CENTRE,
                         .disabled = !usable, .cells = cells});
}

/**
 * Appends a rectangle.
 * @param cells The box.
 * @param gold The strength of the gold, or 0 for black.
 */
static void add_fill(MwuiCells cells, int gold)
{
    (void)add((MwuiNode){.kind = MWUI_FILL, .gold = gold != 0, .alpha = gold ? gold : 255, .cells = cells});
}

/**
 * Appends a line across the page.
 * @param y The top edge in design units.
 */
static void add_rule(float y)
{
    add_fill(units(RULE_X, y, RULE_W, RULE_H), GOLD_RULE);
}

/**
 * Appends the frame of a box, each side inside it.
 * @param box The box on the menu grid.
 */
static void add_frame(MwuiCells box)
{
    const MwuiCells side = units(0.0f, 0.0f, RULE_H, RULE_H);
    add_fill((MwuiCells){box.x, box.y, box.w, side.h}, GOLD_RULE);
    add_fill((MwuiCells){box.x, box.y + box.h - side.h, box.w, side.h}, GOLD_RULE);
    add_fill((MwuiCells){box.x, box.y, side.w, box.h}, GOLD_RULE);
    add_fill((MwuiCells){box.x + box.w - side.w, box.y, side.w, box.h}, GOLD_RULE);
}

/**
 * Appends the tick box the cartridge draws beside a player: a thick gold square, with its core lit for the loaded player.
 * @param x The left edge in design units.
 * @param y The top edge.
 * @param size The side of the box.
 * @param ticked True for the loaded player.
 */
static void add_tick_box(float x, float y, float size, bool ticked)
{
    const float wall = size * 0.22f, core = size * 0.36f;
    add_fill(units(x, y, size, size), GOLD_ART);
    add_fill(units(x + wall, y + wall, size - 2.0f * wall, size - 2.0f * wall), 0);
    if (ticked)
        add_fill(units(x + core, y + core, size - 2.0f * core, size - 2.0f * core), GOLD_ART);
}

/**
 * Tells whether the pages can show the state: the slot, profile and cursor index their tables and every string ends.
 * @param s The state.
 * @return true for a state the pages can show.
 */
static bool state_valid(const PakState *s)
{
    const bool slot_ok = s->slot >= 0 && s->slot < PAK_SLOTS;
    const bool profile_ok = s->profile >= 0 && s->profile < PAK_PROFILES;
    const bool cursor_ok = s->cursor >= 0 && s->cursor < PAK_NAME_CHARS;
    const bool texts_end = memchr(s->name, '\0', sizeof s->name) && memchr(s->message, '\0', sizeof s->message);
    if (!slot_ok || !profile_ok)
        return false;
    if (!cursor_ok || !texts_end)
        return false;
    for (int i = 0; i < PAK_PROFILES; ++i) {
        if (!memchr(s->profile_names[i], '\0', sizeof s->profile_names[i]))
            return false;
    }
    return true;
}

/**
 * Appends what every page wears: the frame, the title, the tabs of the players, the rules and the foot. The tabs turn on the card
 * page alone and tell elsewhere whose card is open.
 */
static void page_begin(void)
{
    static const char *const tabs[PAK_SLOTS] = {"pak.tab.0", "pak.tab.1", "pak.tab.2", "pak.tab.3"};
    const PakState *s = Pak_State();
    const bool turns = s->page == PAK_PAGE_CARD;
    const float pitch = RULE_W / (float)PAK_SLOTS;
    add_frame((MwuiCells){0.0f, 0.0f, (float)MWUI_PAGE_COLUMNS, (float)MWUI_PAGE_ROWS});
    add_words("pak.title", units(RULE_X, 5.0f, RULE_W, 16.0f))->letters = 1.15f;
    add_rule(23.5f);
    for (int i = 0; i < PAK_SLOTS; ++i) {
        const float x = RULE_X + pitch * (float)i + 1.0f;
        const MwuiCells tab = units(x, 27.2f, pitch - 2.0f, 11.6f), words = units(x, 28.8f, pitch - 2.0f, SMALL_H);
        const bool shown = i == s->slot, other = turns && Pak_SeatOffered(i), offered = shown || other;
        if (shown) {
            add_fill(tab, GOLD_TAB);
            add_frame(tab);
        }
        MwuiNode *label = add_words(tabs[i], words);
        label->disabled = !offered;
        if (!turns)
            continue;
        label->id = shown ? PAK_ID_PLAYER : PAK_ID_SEAT + i; /* the words light up with their tab */
        if (shown)
            (void)add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_PLAYER, .bare = 1, .cells = tab});
        else if (offered)
            (void)add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_SEAT + i, .bare = 1, .cells = tab});
    }
    add_rule(42.8f);
    add_rule(202.8f);
    add_words("pak.status", units(RULE_X + 1.0f, 208.0f, 118.0f, SMALL_H))->align = MWUI_ALIGN_LEFT;
    if (s->present && !s->damaged)
        add_words("pak.used", units(131.5f, 208.0f, 79.0f, SMALL_H))->align = MWUI_ALIGN_RIGHT;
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
 * Lets up and down walk the rows of the card page in the order they stand, past the tabs the pointer alone goes to.
 */
static void walk_rows(void)
{
    MwuiNode *row[MAX_ROWS];
    int count = 0;
    for (int i = 0; i < s_page->count; ++i) {
        MwuiNode *node = &s_page->node[i];
        const bool other_tab = node->id >= PAK_ID_SEAT && node->id < PAK_ID_SEAT + PAK_SLOTS;
        if (!is_row(node) || other_tab)
            continue;
        if (count >= MAX_ROWS) {
            (void)fprintf(stderr, "pak page: more than %d rows\n", MAX_ROWS);
            abort();
        }
        row[count++] = node;
    }
    for (int i = 0; i < count; ++i) {
        s_page->step[i] = (MwuiStep){0};
        if (i > 0)
            s_page->step[i].up = row[i - 1]->id;
        if (i + 1 < count)
            s_page->step[i].down = row[i + 1]->id;
        row[i]->step = &s_page->step[i];
    }
}

/**
 * Lights the row the cursor stands on.
 * @param id The row.
 */
static void light_row(int id)
{
    if (id == PAK_ID_PLAYER) /* the tab of the player shown has a light of its own */
        return;
    for (int i = 0; i < s_page->count; ++i) {
        const MwuiNode *node = &s_page->node[i];
        if (node->id != id || !is_row(node))
            continue;
        const MwuiCells box = node->cells;
        add_fill(box, GOLD_LIGHT);
        if (id >= PAK_ID_NAME_KEY && id < PAK_ID_NAME_KEY + PAK_NAME_KEYS)
            add_frame(box);
        return;
    }
}

/**
 * Seals the page.
 * @param opens The row the cursor opens on, or 0 for the first one.
 * @param focus_id Receives the row the focus starts on: the one it stood on, or the one the page opens on.
 * @return The root.
 */
static const MwuiNode *page_end(int opens, int *focus_id)
{
    int first = 0;
    int chosen = 0;
    for (int i = 0; i < s_page->count; ++i) {
        const MwuiNode *node = &s_page->node[i];
        if (!is_row(node))
            continue;
        if (first == 0)
            first = node->id;
        if (node->id == Pak_State()->focus)
            chosen = node->id;
    }
    if (!chosen)
        chosen = opens ? opens : first;
    Pak_Focus(chosen);
    light_row(chosen);
    s_page->page = (MwuiNode){.kind = MWUI_PAGE, .weight = 1.0f, .children = s_page->node, .child_count = s_page->count};
    s_page->root = (MwuiNode){.kind = MWUI_PANEL, .min_w = PANE_SIDE, .min_h = PANE_SIDE, .pad_x = PANE_PAD, .pad_y = PANE_PAD,
                              .children = &s_page->page, .child_count = 1};
    if (focus_id)
        *focus_id = chosen;
    return &s_page->root;
}

/**
 * Gives a text buffer from the ring that lives until the ring wraps.
 * @return A buffer of TEXT_BYTES bytes.
 */
static char *ring_next(void)
{
    char *text = ring[ring_at];
    ring_at = (ring_at + 1) % TEXT_RING;
    return text;
}

/** The rows of the card page under the slot, in the order they stand. */
static const struct {
    int id;
    const char *key;
} k_card_rows[] = {{PAK_ID_LOAD, "pak.load"},     {PAK_ID_CREATE, "pak.create"},     {PAK_ID_RENAME, "pak.rename"},
                   {PAK_ID_DELETE, "pak.delete"}, {PAK_ID_IMPORT, "pak.import"},     {PAK_ID_CONTINUE, "pak.continue"},
                   {PAK_ID_BACK, "pak.back"}};

/**
 * Finds the row the card page opens on: LOAD, else what makes or names a player, else what brings another card.
 * @return The row.
 */
static int card_opens(void)
{
    static const int order[] = {PAK_ID_LOAD, PAK_ID_CREATE, PAK_ID_RENAME};
    for (size_t i = 0; i < sizeof order / sizeof order[0]; ++i)
        if (Pak_Can(order[i]))
            return order[i];
    return PAK_ID_IMPORT;
}

/**
 * Appends the tick box and the name of the player of the slot, together in the middle of the page.
 * @param y The top edge of the tick box in design units.
 * @param id The row the name is a part of, or 0.
 */
static void add_player(float y, int id)
{
    static const float box = 15.0f, gap = 5.0f, letter = 7.6f, middle = 0.5f * PAGE_SIDE;
    const char *name = Pak_PageText(nullptr, "pak.name");
    const float words = letter * (float)strlen(name ? name : ""), x = middle - 0.5f * (box + gap + words);
    add_tick_box(x, y, box, Pak_Ticked(Pak_State()->profile));
    MwuiNode *label = add_words("pak.name", units(x + box + gap, y, words + letter, box));
    label->align = MWUI_ALIGN_LEFT;
    label->id = id;
}

/**
 * Builds the card page: one slot of the card, which left and right turn, or what is wrong with the card, over its rows.
 */
static void page_card(void)
{
    static const float top = 86.3f, pitch = 16.0f;
    const PakState *s = Pak_State();
    page_begin();
    if (Pak_Can(PAK_ID_SLOT)) {
        const MwuiCells arrows[2] = {units(45.0f, 54.5f, 5.0f, 11.0f), units(173.0f, 54.5f, 5.0f, 11.0f)};
        static const char *const art[2] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
        for (int i = 0; i < 2; ++i)
            (void)add((MwuiNode){.kind = MWUI_IMAGE, .id = PAK_ID_SLOT, .text_key = art[i], .fit = MWUI_FIT_STRETCH, .alpha = 150,
                                 .cells = arrows[i]});
        (void)add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_SLOT, .bare = 1, .cells = units(38.0f, 50.0f, 147.0f, 20.0f)});
        add_player(52.5f, PAK_ID_SLOT);
        add_words("pak.slot", units(RULE_X, 70.5f, RULE_W, SMALL_H));
    } else {
        add_words("pak.wrong.0", units(RULE_X, 49.0f, RULE_W, ROW_H));
        add_words("pak.wrong.1", units(RULE_X, 63.0f, RULE_W, ROW_H));
    }
    add_rule(81.5f);
    for (int i = 0; i < (int)(sizeof k_card_rows / sizeof k_card_rows[0]); ++i) {
        const int id = k_card_rows[i].id;
        if (id == PAK_ID_CONTINUE && !s->trials) /* only a trial goes on from here, so no other visit shows the row */
            continue;
        add_row(id, k_card_rows[i].key, units(41.5f, top + pitch * (float)i, 140.0f, ROW_H), Pak_Can(id));
    }
    walk_rows();
}

/**
 * Builds the name entry: the tick box, the eight letters over their lines, the letters to type and what else a pad does to them.
 */
static void page_name(void)
{
    static const char *const letters[PAK_NAME_CHARS] = {"pak.char.0", "pak.char.1", "pak.char.2", "pak.char.3",
                                                        "pak.char.4", "pak.char.5", "pak.char.6", "pak.char.7"};
    static const char *const keys[PAK_NAME_KEYS] = {
        "pak.key.A", "pak.key.B", "pak.key.C", "pak.key.D", "pak.key.E", "pak.key.F", "pak.key.G", "pak.key.H", "pak.key.I",
        "pak.key.J", "pak.key.K", "pak.key.L", "pak.key.M", "pak.key.N", "pak.key.O", "pak.key.P", "pak.key.Q", "pak.key.R",
        "pak.key.S", "pak.key.T", "pak.key.U", "pak.key.V", "pak.key.W", "pak.key.X", "pak.key.Y", "pak.key.Z", "pak.key.0",
        "pak.key.1", "pak.key.2", "pak.key.3", "pak.key.4", "pak.key.5", "pak.key.6", "pak.key.7", "pak.key.8", "pak.key.9"};
    static const float letter_x = 58.0f, letter_pitch = 16.7f, line_w = 13.4f, key_x = 25.8f, key_y = 102.8f, key_w = 17.0f,
                       key_h = 18.0f, key_across = 21.3f, key_down = 20.2f;
    enum { KEY_COLUMNS = 9 };
    page_begin();
    add_words("pak.title.name", units(RULE_X, 45.5f, RULE_W, 12.0f));
    add_tick_box(27.0f, 62.0f, 17.0f, false);
    for (int i = 0; i < PAK_NAME_CHARS; ++i) {
        const float x = letter_x + letter_pitch * (float)i;
        const bool typed_next = i == Pak_State()->cursor;
        const float line_h = typed_next ? 2.0f : 1.0f;
        add_words(letters[i], units(x, 62.5f, letter_pitch, ROW_H));
        /* The letter that is typed next stands on a heavy line. */
        add_fill(units(x + 0.5f * (letter_pitch - line_w), 78.5f, line_w, line_h), typed_next ? 255 : GOLD_RULE);
    }
    add_rule(86.8f);
    for (int i = 0; i < PAK_NAME_KEYS; ++i) {
        const int across = i % KEY_COLUMNS, down = i / KEY_COLUMNS;
        const float column = (float)across, line = (float)down;
        add_row(PAK_ID_NAME_KEY + i, keys[i],
                units(key_x + key_across * column - 0.5f * key_w, key_y + key_down * line - 0.5f * key_h, key_w, key_h), true);
    }
    add_row(PAK_ID_NAME_SPACE, "pak.name.space", units(17.0f, 180.0f, 42.0f, 12.0f), true);
    add_row(PAK_ID_NAME_ERASE, "pak.name.erase", units(61.0f, 180.0f, 66.0f, 12.0f), true);
    add_row(PAK_ID_NAME_OK, "pak.ok", units(132.0f, 180.0f, 28.0f, 12.0f), true);
    add_row(PAK_ID_BACK, "pak.cancel", units(161.0f, 180.0f, 48.0f, 12.0f), true);
}

/**
 * Finds a line of the message as it breaks in the pane.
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

/**
 * Builds the result notice: the message in the middle and OK.
 */
static void page_result(void)
{
    static const char *const keys[MESSAGE_LINES] = {"pak.line.0", "pak.line.1", "pak.line.2"};
    int length = 0;
    page_begin();
    for (int i = 0; message_line(i, &length); ++i) {
        if (i >= MESSAGE_LINES) {
            (void)fprintf(stderr, "pak page: the message \"%s\" has more than %d lines\n", Pak_State()->message, MESSAGE_LINES);
            abort();
        }
        add_words(keys[i], units(RULE_X, 86.0f + 15.0f * (float)i, RULE_W, ROW_H));
    }
    add_row(PAK_ID_OK, "pak.ok", units(41.5f, 160.0f, 140.0f, ROW_H), true);
}

/**
 * Builds the question before a player is deleted or the card is changed for another. The cursor opens on NO.
 */
static void page_ask(void)
{
    const bool deletes = Pak_State()->ask == PAK_ASK_DELETE;
    page_begin();
    if (deletes) {
        add_words("pak.delete.0", units(RULE_X, 45.5f, RULE_W, 12.0f));
        add_player(61.5f, 0);
        add_rule(81.5f);
    }
    add_words(deletes ? "pak.delete.1" : "pak.replace.0", units(RULE_X, 92.0f, RULE_W, ROW_H));
    add_words(deletes ? "pak.delete.2" : "pak.replace.1", units(RULE_X, 107.0f, RULE_W, ROW_H));
    add_row(PAK_ID_NO, "pak.no", units(41.5f, 142.0f, 140.0f, ROW_H), true);
    add_row(PAK_ID_YES, "pak.yes", units(41.5f, 160.0f, 140.0f, ROW_H), true);
}

/**
 * Builds the tree of the page now up.
 * @param state Unused, the pages keep one state.
 * @param focus_id Receives the first focused row.
 * @return The root node, valid until the next build of the same page.
 */
const MwuiNode *Pak_PageBuild(void *state, int *focus_id)
{
    const PakPage page = Pak_State()->page;
    (void)state;
    if ((unsigned)page >= PAK_PAGE_COUNT || !state_valid(Pak_State()))
        return nullptr;
    s_page = &s_pages[page];
    s_page->count = 0;
    switch (page) {
    case PAK_PAGE_CARD:
        page_card();
        return page_end(card_opens(), focus_id);
    case PAK_PAGE_NAME:
        page_name();
        return page_end(PAK_ID_NAME_KEY, focus_id);
    case PAK_PAGE_RESULT:
        page_result();
        return page_end(0, focus_id);
    case PAK_PAGE_ASK:
        page_ask();
        return page_end(0, focus_id);
    default:
        return nullptr;
    }
}

/**
 * Gives the fixed words of a key.
 * @param key The key.
 * @return The words, or nullptr for a key that is not fixed.
 */
static const char *fixed_text(const char *key)
{
    /* A row with rom_id 0 is a port word on the Controller Pak pages (19 and 29). The cartridge steps the letters with the
     * stick alone, reads no card file and puts each action on a page of its own, so it has none of these words. */
    static const struct {
        const char *key;
        int rom_id;
        const char *text;
    } table[] = {
        {"pak.title", ROM_TEXT_CONTROLLER_PAK, nullptr},
        {"pak.tab.0", ROM_TEXT_PLAYER_1, nullptr},
        {"pak.tab.1", ROM_TEXT_PLAYER_2, nullptr},
        {"pak.tab.2", ROM_TEXT_PLAYER_3, nullptr},
        {"pak.tab.3", ROM_TEXT_PLAYER_4, nullptr},
        {"pak.back", ROM_TEXT_GO_BACK, nullptr},
        {"pak.continue", ROM_TEXT_CONTINUE, nullptr},
        {"pak.load", 0, "LOAD"},
        {"pak.create", 0, "CREATE"},
        {"pak.rename", 0, "RENAME"},
        {"pak.delete", 0, "DELETE"},
        {"pak.import", 0, "IMPORT"},
        {"pak.name.space", 0, "SPACE"},
        {"pak.name.erase", 0, "BACKSPACE"},
        {"pak.cancel", 0, "CANCEL"},
        {"pak.ok", ROM_TEXT_OK, nullptr},
        {"pak.no", ROM_TEXT_NO, nullptr},
        {"pak.yes", ROM_TEXT_YES, nullptr},
        {"pak.delete.0", 0, "DELETE PLAYER"},
        {"pak.delete.1", 0, "ALL PROGRESS OF THIS"},
        {"pak.delete.2", 0, "PLAYER WILL BE LOST"},
        {"pak.replace.0", 0, "USE ANOTHER PAK HERE"},
        {"pak.replace.1", 0, "AND LEAVE THIS ONE OUT"},
    };
    for (size_t i = 0; i < sizeof table / sizeof table[0]; ++i) {
        if (strcmp(key, table[i].key) != 0)
            continue;
        return table[i].rom_id ? RomText(table[i].rom_id) : table[i].text;
    }
    return nullptr;
}

/**
 * Reads the number a key ends in.
 * @param key The key.
 * @param prefix What stands before the number, one digit.
 * @param limit The first number that is out of range, at most ten.
 * @return The number, or -1 for another key or a number out of range.
 */
static int key_number(const char *key, const char *prefix, int limit)
{
    const size_t length = strlen(prefix);
    if (strncmp(key, prefix, length) != 0)
        return -1;
    const bool in_range = key[length] >= '0' && key[length] < '0' + limit;
    if (!in_range || key[length + 1] != '\0')
        return -1;
    return key[length] - '0';
}

/**
 * Gives a line of what stands in the place of the slot when the card has none to show.
 * @param line Zero or one.
 * @return The words.
 */
static const char *wrong_words(int line)
{
    static const char *const absent[2] = {"NO CONTROLLER PAK", "FOR THIS PLAYER"};
    static const char *const unusable[2] = {"THIS CONTROLLER PAK", "CANNOT BE USED"};
    static const char *const damaged[2] = {"THE PLAYERS ON THIS PAK", "CANNOT BE READ"};
    static const char *const full[2] = {"THIS CONTROLLER PAK HAS", "NO ROOM FOR A PLAYER"};
    const PakState *s = Pak_State();
    if (!s->present)
        return absent[line];
    if (s->unusable)
        return unusable[line];
    return s->damaged ? damaged[line] : full[line];
}

/**
 * Writes how the card of the player shown is, in the words the boot screen has for the same card.
 * @param out Receives TEXT_BYTES characters.
 */
static void status_text(char *out)
{
    const PakState *s = Pak_State();
    if (!s->present) {
        (void)snprintf(out, TEXT_BYTES, "NO PAK");
        return;
    }
    const char *how = s->damaged ? "DAMAGED" : "READY";
    (void)snprintf(out, TEXT_BYTES, "PAK %d %s", s->slot + 1, s->unusable ? "CANNOT BE USED" : how);
}

/**
 * Gives the words of a key that follows the state of the card.
 * @param key The key.
 * @return The words, or nullptr for a key that is not dynamic.
 */
static const char *dynamic_text(const char *key)
{
    static const char key_prefix[] = "pak.key.";
    const PakState *s = Pak_State();
    if (!state_valid(s))
        return nullptr;
    if (strncmp(key, key_prefix, sizeof key_prefix - 1) == 0)
        return strlen(key) == sizeof key_prefix ? key + sizeof key_prefix - 1 : nullptr; /* the letter the key ends in */
    const char *held = s->profile_names[s->profile];
    char *out = ring_next();
    const int letter = key_number(key, "pak.char.", PAK_NAME_CHARS);
    const int row = key_number(key, "pak.line.", MESSAGE_LINES);
    const int wrong = key_number(key, "pak.wrong.", 2);
    if (strcmp(key, "pak.status") == 0) {
        status_text(out);
    } else if (strcmp(key, "pak.used") == 0) {
        (void)snprintf(out, TEXT_BYTES, "%d OF %d SLOTS USED", s->players, PAK_PROFILES);
    } else if (strcmp(key, "pak.slot") == 0) {
        (void)snprintf(out, TEXT_BYTES, "SLOT %d OF %d", s->profile + 1, PAK_PROFILES);
    } else if (strcmp(key, "pak.name") == 0) {
        return held[0] ? held : RomText(ROM_TEXT_EMPTY);
    } else if (wrong >= 0) {
        return wrong_words(wrong);
    } else if (letter >= 0) {
        (void)snprintf(out, TEXT_BYTES, "%c", s->name[letter] ? s->name[letter] : ' ');
    } else if (row >= 0) {
        int length = 0;
        const char *line = message_line(row, &length);
        const int shown = line ? length : 0;
        (void)snprintf(out, TEXT_BYTES, "%.*s", shown, line ? line : "");
    } else if (strcmp(key, "pak.title.name") == 0) {
        return held[0] ? "ENTER A NAME" : RomText(ROM_TEXT_NEW_PLAYER);
    } else {
        return nullptr;
    }
    return out;
}

/**
 * Gives the words of a text key of the pages.
 * @param state Unused.
 * @param key A key the page tree names.
 * @return The text, or nullptr for a key no page names.
 */
const char *Pak_PageText(void *state, const char *key)
{
    (void)state;
    if (!key)
        return nullptr;
    const char *fixed = fixed_text(key);
    return fixed ? fixed : dynamic_text(key);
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
                                       .text = Pak_PageText};
    static const UI_ScreenDef dialog = {.owner = PAK_OWNER_DIALOG,
                                        .backdrop = UI_BACKDROP_ROCK,
                                        .layer = UI_LAYER_NOTICE,
                                        .name = "Controller Pak dialog",
                                        .type = &UI_SCREEN_DIALOG,
                                        .build = Pak_PageBuild,
                                        .text = Pak_PageText};
    register_screen(&pages);
    register_screen(&dialog);
    PakBoot_Register();
}
