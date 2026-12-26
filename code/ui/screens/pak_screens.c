/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The five Controller Pak page trees of screens 19 and 29, built over the per player Controller Pak model.
 *
 * Every page is the cartridge's page 19: the rock in the dark, the steel band with its box in the middle and one quarter of
 * the screen for each player, where the list, the name and the questions of that player's card stand. Every box is in cells
 * of the menu grid, read from page 19 of the menu resource archive.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { MAX_NODES = 56, TEXT_RING = 48, TEXT_BYTES = 96, MESSAGE_LINES = 5, MESSAGE_LINE_CHARS = 16 };

/** The size of a quarter's column of words, a row of it and the room its words take. */
#define QUARTER_W 70.0f
#define ROW_H 8.0f

/** The fills, scanlines and band reach this far past the page on both sides, so a wide window has no bare rock beside it. */
#define WIDE_X (-160.0f)
#define WIDE_W 604.0f

/** The nodes of one page. A page that closes and the one that follows it are drawn at once, so each keeps its own. */
typedef struct PageNodes {
    MwuiNode node[MAX_NODES];
    int count;
    MwuiNode pages[2];
    MwuiNode root;
} PageNodes;

static PageNodes s_pages[PAK_PAGE_COUNT];
static PageNodes *s_page;
static char ring[TEXT_RING][TEXT_BYTES];
static int ring_at;

/** The rock in the dark, the glow of the middle box, the scanlines and the steel band over all of it. */
static const MwuiNode k_frame[] = {
    {.kind = MWUI_FILL, .alpha = 235, .fade_down = 1, .cells = {WIDE_X, 0, WIDE_W, 109}},
    {.kind = MWUI_FILL, .alpha = 235, .fade_down = -1, .cells = {WIDE_X, 109, WIDE_W, 113}},
    /* The scanlines stand around the glow, which carries its own. */
    PAGE_SCANLINES(WIDE_X, 0, 92 - WIDE_X, 222),
    PAGE_SCANLINES(92, 0, 22, 54),
    PAGE_SCANLINES(92, 166, 22, 56),
    PAGE_SCANLINES(114, 0, 58, 222),
    PAGE_SCANLINES(172, 0, 22, 52),
    PAGE_SCANLINES(172, 164, 22, 58),
    PAGE_SCANLINES(194, 0, WIDE_X + WIDE_W - 194, 222),
    PAGE_GLOW(UI_ART_BAND_GLOW_LEFT, 92, 54, 22, 111),
    PAGE_GLOW(UI_ART_BAND_GLOW_RIGHT, 172, 52, 22, 111),
    PAGE_PICTURE(UI_ART_BAND_LEFT, -2, 52, 150, 114),
    PAGE_PICTURE(UI_ART_BAND_RIGHT, 138, 52, 150, 114),
    /* The band runs on to the sides of a wide window from the outer column of each half. */
    {.kind = MWUI_IMAGE, .text_key = UI_ART_BAND_LEFT, .fit = MWUI_FIT_STRETCH, .part = {0, 0, 1, 114},
     .cells = {WIDE_X, 52, -2 - WIDE_X, 114}},
    {.kind = MWUI_IMAGE, .text_key = UI_ART_BAND_RIGHT, .fit = MWUI_FIT_STRETCH, .part = {149, 0, 1, 114},
     .cells = {288, 52, WIDE_X + WIDE_W - 288, 114}},
};

/** The corner of each player's quarter. */
static const MwuiCells k_quarter[PAK_SLOTS] = {{12, 19, 0, 0}, {204, 19, 0, 0}, {12, 122, 0, 0}, {204, 122, 0, 0}};

/**
 * Appends one node to the page.
 * @param node The node.
 */
static void add(MwuiNode node)
{
    if (s_page->count >= MAX_NODES) {
        (void)fprintf(stderr, "pak page: more than %d nodes\n", MAX_NODES);
        abort();
    }
    s_page->node[s_page->count++] = node;
}

/**
 * Appends words of the thin gold font.
 * @param key The text key.
 * @param id The row the words are a part of and light up with, 0 for none.
 * @param place Where the words stand in the box.
 * @param cells The box.
 */
static void add_words(const char *key, int id, MwuiAlign place, MwuiCells cells)
{
    add((MwuiNode){.kind = MWUI_LABEL, .id = id, .text_key = key, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                   .align = place, .cells = cells});
}

/**
 * Appends a focusable row with centred words.
 * @param id The row id.
 * @param key The text key.
 * @param cells The box.
 * @param step The rows around it, nullptr to take the nearest.
 */
static void add_row(int id, const char *key, MwuiCells cells, const MwuiStep *step)
{
    add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .cells = cells, .step = step});
    add_words(key, id, MWUI_ALIGN_CENTRE, cells);
}

/**
 * Gives a box of the quarter of the card now shown.
 * @param box The box in cells from the corner of the quarter.
 * @return The box on the page.
 */
static MwuiCells at(MwuiCells box)
{
    const MwuiCells corner = k_quarter[Pak_State()->slot];
    return (MwuiCells){corner.x + box.x, corner.y + box.y, box.w, box.h};
}

/**
 * Tells whether the pages can show the state: the slot, profile and cursor index their tables and every string ends.
 * @param s The state.
 * @return true for a state the pages can show.
 */
static bool state_valid(const PakState *s)
{
    if (s->slot < 0 || s->slot >= PAK_SLOTS || s->profile < 0 || s->profile >= PAK_PROFILES || s->cursor < 0 ||
        s->cursor >= PAK_NAME_CHARS || !memchr(s->name, '\0', sizeof s->name) ||
        !memchr(s->message, '\0', sizeof s->message))
        return false;
    for (int i = 0; i < PAK_PROFILES; ++i) {
        if (!memchr(s->profile_names[i], '\0', sizeof s->profile_names[i]))
            return false;
    }
    return true;
}

/**
 * Appends a gold line or box.
 * @param cells The box.
 */
static void add_gold(MwuiCells cells)
{
    add((MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = cells});
}

/**
 * Seals the page.
 * @param focus_id Receives the row the focus starts on: the one it stood on, or the first.
 * @return The root.
 */
static const MwuiNode *page_end(int *focus_id)
{
    int first = 0;
    int chosen = 0;
    for (int i = 0; i < s_page->count; ++i) {
        const MwuiNode *node = &s_page->node[i];
        if (node->kind == MWUI_LABEL || node->id == 0)
            continue;
        if (first == 0)
            first = node->id;
        if (node->id == Pak_State()->focus)
            chosen = node->id;
    }
    s_page->pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_frame)};
    s_page->pages[1] = (MwuiNode){.kind = MWUI_PAGE, .children = s_page->node, .child_count = s_page->count};
    s_page->root = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(s_page->pages)};
    if (focus_id)
        *focus_id = chosen != 0 ? chosen : first;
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

/** The light of the button of an empty seat while the cursor is elsewhere, a little over that of its words. */
enum { BUTTON_ALPHA = 130 };

/**
 * Appends the button of an empty seat, lit while the cursor is on the seat: the button between its rays, 35 cells tall.
 * @param slot The seat.
 * @param x The middle of it.
 * @param y Its top.
 */
static void add_button(int slot, float x, float y)
{
    const struct {
        const char *key;
        MwuiCells cells;
    } parts[] = {{UI_ART_PAK_RAYS_OVER, {x - 13, y, 26, 9}},
                 {UI_ART_PAK_BUTTON, {x - 7, y + 12, 14, 12}},
                 {UI_ART_PAK_RAYS_UNDER, {x - 13, y + 26, 26, 9}}};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; ++i)
        add((MwuiNode){.kind = MWUI_IMAGE, .id = PAK_ID_SLOT + slot, .text_key = parts[i].key, .fit = MWUI_FIT_STRETCH,
                       .alpha = BUTTON_ALPHA, .cells = parts[i].cells});
}

/**
 * Builds the slot list: each player in its own quarter, and the ways on and back in the middle box.
 */
static void page_slots(void)
{
    static const char *const names[PAK_SLOTS] = {"pak.player.0", "pak.player.1", "pak.player.2", "pak.player.3"};
    static const char *const cards[PAK_SLOTS] = {"pak.slot.0", "pak.slot.1", "pak.slot.2", "pak.slot.3"};
    /* Up and down run through the players in order and on into the box. Left and right cross to the player beside. */
    static const MwuiStep across[PAK_SLOTS] = {{.right = PAK_ID_SLOT + 1, .down = PAK_ID_SLOT + 1},
                                               {.left = PAK_ID_SLOT, .up = PAK_ID_SLOT, .down = PAK_ID_SLOT + 2},
                                               {.right = PAK_ID_SLOT + 3, .up = PAK_ID_SLOT + 1, .down = PAK_ID_SLOT + 3},
                                               {.left = PAK_ID_SLOT + 2, .up = PAK_ID_SLOT + 2}};
    static MwuiStep steps[PAK_SLOTS];
    static const MwuiStep go_on = {.left = PAK_ID_SLOT, .right = PAK_ID_SLOT + 1, .up = PAK_ID_SLOT + 3, .down = PAK_ID_BACK};
    static MwuiStep back;
    const bool trials = Pak_State()->trials;
    memcpy(steps, across, sizeof steps);
    steps[PAK_SLOTS - 1].down = trials ? PAK_ID_CONTINUE : PAK_ID_BACK;
    back = (MwuiStep){.left = PAK_ID_SLOT + 2, .right = PAK_ID_SLOT + 3, .up = trials ? PAK_ID_CONTINUE : PAK_ID_SLOT + 3};
    for (int i = 0; i < PAK_SLOTS; ++i) {
        const float x = k_quarter[i].x, y = k_quarter[i].y;
        add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_SLOT + i, .cells = {x, y + 38, QUARTER_W, 24}, .step = &steps[i]});
        if (!IN_PakPresent(i))
            add_button(i, x + QUARTER_W / 2, y);
        add_words(names[i], PAK_ID_SLOT + i, MWUI_ALIGN_CENTRE, (MwuiCells){x, y + 41, QUARTER_W, ROW_H});
        add_words(cards[i], PAK_ID_SLOT + i, MWUI_ALIGN_CENTRE, (MwuiCells){x, y + 51, QUARTER_W, ROW_H});
    }
    if (trials)
        add_row(PAK_ID_CONTINUE, "pak.continue", (MwuiCells){100, 95, 86, 10}, &go_on);
    add_row(PAK_ID_BACK, "pak.back", (MwuiCells){100, trials ? 113 : 104, 86, 10}, &back);
}

/**
 * Builds the profile list: a tick box and a name for each player of the card, and DONE.
 */
static void page_profiles(void)
{
    static const char *const keys[PAK_PROFILES] = {"pak.profile.0", "pak.profile.1", "pak.profile.2", "pak.profile.3"};
    static const float tops[PAK_PROFILES] = {0, 15, 29, 43};
    for (int i = 0; i < PAK_PROFILES; ++i) {
        const int id = PAK_ID_PROFILE + i;
        const float y = tops[i];
        add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .cells = at((MwuiCells){0, y, QUARTER_W, ROW_H})});
        add_gold(at((MwuiCells){4, y, 2, 8}));
        add_gold(at((MwuiCells){11, y, 2, 8}));
        add_gold(at((MwuiCells){6, y, 5, 2}));
        add_gold(at((MwuiCells){6, y + 6, 5, 2}));
        if (Pak_Ticked(i))
            add_gold(at((MwuiCells){6, y + 2, 5, 4}));
        add_words(keys[i], id, MWUI_ALIGN_LEFT, at((MwuiCells){18, y, QUARTER_W - 18, ROW_H}));
    }
    add_row(PAK_ID_BACK, "pak.done", at((MwuiCells){17, 61, 36, 9}), nullptr);
}

/**
 * Builds the name entry: the eight letters over their lines, and a row for each thing a pad does to them.
 */
static void page_name(void)
{
    static const char *const letters[PAK_NAME_CHARS] = {"pak.char.0", "pak.char.1", "pak.char.2", "pak.char.3",
                                                        "pak.char.4", "pak.char.5", "pak.char.6", "pak.char.7"};
    add_words("pak.title.name", 0, MWUI_ALIGN_CENTRE, at((MwuiCells){0, 0, QUARTER_W, ROW_H}));
    add((MwuiNode){.kind = MWUI_TEXT_ENTRY, .id = PAK_ID_NAME_FIELD, .bare = 1,
                   .cells = at((MwuiCells){0, 12, QUARTER_W + 5, 16})});
    for (int i = 0; i < PAK_NAME_CHARS; ++i) {
        const float x = 2.0f + 9.0f * (float)i;
        add((MwuiNode){.kind = MWUI_LABEL, .id = PAK_ID_NAME_FIELD, .text_key = letters[i], .bare = 1,
                       .align = MWUI_ALIGN_CENTRE, .cells = at((MwuiCells){x - 1, 13, 10, 11})});
        /* The letter that is typed next stands on a heavy line. */
        add_gold(at((MwuiCells){x, 25, 8, i == Pak_State()->cursor ? 3 : 1}));
    }
    add_gold(at((MwuiCells){0, 33, 75, 2}));
    add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_NAME_LETTER, .cells = at((MwuiCells){0, 38, QUARTER_W, ROW_H})});
    add_words("pak.letter", PAK_ID_NAME_LETTER, MWUI_ALIGN_CENTRE, at((MwuiCells){0, 38, QUARTER_W, ROW_H}));
    add_row(PAK_ID_NAME_NEXT, "pak.name.next", at((MwuiCells){0, 46, QUARTER_W, ROW_H}), nullptr);
    add_row(PAK_ID_NAME_DELETE, "pak.name.delete", at((MwuiCells){0, 54, QUARTER_W, ROW_H}), nullptr);
    add_row(PAK_ID_NAME_OK, "pak.done", at((MwuiCells){0, 62, QUARTER_W, ROW_H}), nullptr);
    add_row(PAK_ID_BACK, "pak.back", at((MwuiCells){0, 70, QUARTER_W, ROW_H}), nullptr);
}

/**
 * Finds a line of the message as it breaks in the narrow quarter.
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
 * Builds the result notice.
 */
static void page_result(void)
{
    static const char *const keys[MESSAGE_LINES] = {"pak.line.0", "pak.line.1", "pak.line.2", "pak.line.3", "pak.line.4"};
    int length = 0;
    float y = 6;
    for (int i = 0; message_line(i, &length); ++i, y += 10) {
        if (i >= MESSAGE_LINES) {
            (void)fprintf(stderr, "pak page: the message \"%s\" has more than %d lines\n", Pak_State()->message, MESSAGE_LINES);
            abort();
        }
        add_words(keys[i], 0, MWUI_ALIGN_CENTRE, at((MwuiCells){-4, y, QUARTER_W + 8, ROW_H}));
    }
    add_row(PAK_ID_OK, "pak.ok", at((MwuiCells){17, 62, 36, 9}), nullptr);
    add_words("pak.prompt", 0, MWUI_ALIGN_CENTRE, (MwuiCells){42, 206, 200, 11});
}

/**
 * Builds the no players page: the notice over Create Player and Import Player.
 */
static void page_noplayers(void)
{
    add_words("pak.none.0", 0, MWUI_ALIGN_CENTRE, at((MwuiCells){-4, 0, QUARTER_W + 8, ROW_H}));
    add_words("pak.none.1", 0, MWUI_ALIGN_CENTRE, at((MwuiCells){-4, 10, QUARTER_W + 8, ROW_H}));
    add_words("pak.none.2", 0, MWUI_ALIGN_CENTRE, at((MwuiCells){-4, 20, QUARTER_W + 8, ROW_H}));
    add_row(PAK_ID_CREATE, "pak.create", at((MwuiCells){-2, 37, QUARTER_W + 4, 10}), nullptr);
    add_row(PAK_ID_IMPORT, "pak.import", at((MwuiCells){-2, 51, QUARTER_W + 4, 10}), nullptr);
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
    case PAK_PAGE_SLOTS:
        page_slots();
        break;
    case PAK_PAGE_PROFILES:
        page_profiles();
        break;
    case PAK_PAGE_NAME:
        page_name();
        break;
    case PAK_PAGE_RESULT:
        page_result();
        break;
    case PAK_PAGE_NOPLAYERS:
        page_noplayers();
        break;
    default:
        return nullptr;
    }
    return page_end(focus_id);
}

/**
 * Gives the fixed words of a key.
 * @param key The key.
 * @return The words, or nullptr for a key that is not fixed.
 */
static const char *fixed_text(const char *key)
{
    /* A row with rom_id 0 is a port word on the Controller Pak pages (19 and 29). The cartridge steps the letters with the
     * stick alone and reads no card file, so it has no NEXT LETTER, CLEAR LETTER or IMPORT PLAYER string. */
    static const struct {
        const char *key;
        int rom_id;
        const char *text;
    } table[] = {
        {"pak.back", ROM_TEXT_BACK, nullptr},
        {"pak.continue", ROM_TEXT_CONTINUE, nullptr},
        {"pak.done", ROM_TEXT_DONE, nullptr},
        {"pak.name.next", 0, "NEXT LETTER"},
        {"pak.name.delete", 0, "CLEAR LETTER"},
        {"pak.ok", ROM_TEXT_OK, nullptr},
        {"pak.none.0", ROM_TEXT_NO_RAGE_WARS, nullptr},
        {"pak.none.1", ROM_TEXT_PLAYERS, nullptr},
        {"pak.none.2", ROM_TEXT_DETECTED, nullptr},
        {"pak.create", ROM_TEXT_CREATE_PLAYER, nullptr},
        {"pak.import", 0, "IMPORT PLAYER"},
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
    if (strncmp(key, prefix, length) != 0 || key[length] < '0' || key[length] >= '0' + limit || key[length + 1] != '\0')
        return -1;
    return key[length] - '0';
}

/**
 * Gives the words of a key that follows the state of the card.
 * @param key The key.
 * @return The words, or nullptr for a key that is not dynamic.
 */
static const char *dynamic_text(const char *key)
{
    const PakState *s = Pak_State();
    if (!state_valid(s))
        return nullptr;
    char *out = ring_next();
    const int player = key_number(key, "pak.player.", PAK_SLOTS);
    const int slot = key_number(key, "pak.slot.", PAK_SLOTS);
    const int profile = key_number(key, "pak.profile.", PAK_PROFILES);
    const int letter = key_number(key, "pak.char.", PAK_NAME_CHARS);
    const int row = key_number(key, "pak.line.", MESSAGE_LINES);
    if (player >= 0) {
        (void)snprintf(out, TEXT_BYTES, "PLAYER %d", player + 1);
    } else if (slot >= 0) {
        (void)snprintf(out, TEXT_BYTES, "%s", IN_PakPresent(slot) ? "PAK READY" : "NO PAK");
    } else if (profile >= 0) {
        return s->profile_names[profile][0] ? s->profile_names[profile] : RomText(ROM_TEXT_EMPTY);
    } else if (letter >= 0) {
        (void)snprintf(out, TEXT_BYTES, "%c", s->name[letter] ? s->name[letter] : ' ');
    } else if (row >= 0) {
        int length = 0;
        const char *line = message_line(row, &length);
        (void)snprintf(out, TEXT_BYTES, "%.*s", line ? length : 0, line ? line : "");
    } else if (strcmp(key, "pak.title.name") == 0) {
        return s->profile_names[s->profile][0] ? "ENTER A NAME" : RomText(ROM_TEXT_NEW_PLAYER);
    } else if (strcmp(key, "pak.letter") == 0) {
        (void)snprintf(out, TEXT_BYTES, "LETTER  %c", s->name[s->cursor] ? s->name[s->cursor] : ' ');
    } else if (strcmp(key, "pak.prompt") == 0) {
        /* The confirm input of Player 1 as it is bound now, read at every draw. */
        char line[PROMPT_LINE_BYTES];
        const int status = prompt_press_confirm(line, sizeof line);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND)
            return nullptr;
        (void)snprintf(out, TEXT_BYTES, "%s%s", line, status == MOTECH_OK ? " TO CONTINUE" : "");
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
