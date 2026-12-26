/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages of screens 19 and 29, built over the per player Controller Pak model.
 *
 * Every page is one pane of glass in the middle of the scaled rock, in the look of the options, and every page has the same size,
 * so the pane never jumps. The card page shows the card of one player at a time and a selector over it reaches the others, so
 * nothing in it counts on four of them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { MAX_NODES = 12, TEXT_RING = 24, TEXT_BYTES = 96, MESSAGE_LINES = 3, MESSAGE_LINE_CHARS = 26, NAME_NODES = 1 + 2 * PAK_NAME_CHARS };

/** The pane, the room that sets GO BACK apart and the row of the name, in design units. */
#define PANE_W 260.0f
#define PANE_H 172.8f
#define BACK_GAP 3.8f
#define NAME_H 20.0f

/** The nodes of one page. A page that closes and the one that follows it are drawn at once, so each keeps its own. */
typedef struct PageNodes {
    MwuiNode node[MAX_NODES];
    int count;
    MwuiNode name[NAME_NODES];
    MwuiNode root;
} PageNodes;

static PageNodes s_pages[PAK_PAGE_COUNT];
static PageNodes *s_page;
static char ring[TEXT_RING][TEXT_BYTES];
static int ring_at;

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
 * Appends a line of words.
 * @param key The text key.
 */
static void add_words(const char *key)
{
    add((MwuiNode){.kind = MWUI_LABEL, .text_key = key});
}

/**
 * Appends a row with one press.
 * @param id The row id.
 * @param key The text key.
 */
static void add_row(int id, const char *key)
{
    add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = key});
}

/** Appends the room the page has left, which keeps the rows under it at the foot of the pane. */
static void add_rest(void)
{
    add((MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f});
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
 * Finds the row the card page opens on: the loaded player, else the first one with a name, else the first empty one.
 * @return The row, or 0 for a card with no such rows.
 */
static int first_player(void)
{
    const PakState *s = Pak_State();
    if (!s->present || s->damaged || s->full)
        return 0;
    int named = 0;
    for (int i = PAK_PROFILES - 1; i >= 0; --i)
        named = s->profile_names[i][0] ? PAK_ID_PROFILE + i : named;
    for (int i = 0; i < PAK_PROFILES; ++i)
        if (s->profile_names[i][0] && Pak_Ticked(i))
            return PAK_ID_PROFILE + i;
    return named ? named : PAK_ID_PROFILE;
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
        if (node->id == 0 || node->disabled)
            continue;
        if (first == 0)
            first = node->id;
        if (node->id == Pak_State()->focus)
            chosen = node->id;
    }
    s_page->root = (MwuiNode){.kind = MWUI_PANEL, .min_w = PANE_W, .min_h = PANE_H, .children = s_page->node,
                              .child_count = s_page->count};
    if (focus_id) {
        if (chosen)
            *focus_id = chosen;
        else
            *focus_id = opens ? opens : first;
        Pak_Focus(*focus_id); /* the option of a row follows the cursor, also to the row a page opens on */
    }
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

/**
 * Builds the card page: the player, how the card is, its four players with what a press does to each, and the ways on.
 */
static void page_card(void)
{
    static const char *const names[PAK_PROFILES] = {"pak.profile.0", "pak.profile.1", "pak.profile.2", "pak.profile.3"};
    static const char *const options[PAK_PROFILES] = {"pak.option.0", "pak.option.1", "pak.option.2", "pak.option.3"};
    const PakState *s = Pak_State();
    add((MwuiNode){.kind = Pak_PlayerTurns() ? MWUI_TABS : MWUI_BUTTON, .id = PAK_ID_PLAYER, .text_key = "pak.player"});
    add_words("pak.status");
    if (s->present && s->damaged) {
        add_words("pak.damaged.0");
        add_words("pak.damaged.1");
    } else if (s->present && s->full) {
        add_words("pak.full");
        add((MwuiNode){.kind = MWUI_BUTTON, .id = PAK_ID_CREATE, .text_key = "pak.create", .disabled = 1});
    } else if (s->present) {
        for (int i = 0; i < PAK_PROFILES; ++i)
            add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_PROFILE + i, .text_key = names[i], .value_key = options[i]});
    }
    add_row(PAK_ID_IMPORT, "pak.import");
    add_rest();
    if (s->trials)
        add_row(PAK_ID_CONTINUE, "pak.continue");
    add((MwuiNode){.kind = MWUI_SPACER, .min_h = BACK_GAP});
    add_row(PAK_ID_BACK, "pak.back");
}

/**
 * Builds the name entry: the eight letters over their lines, and a row for each thing a pad does to them.
 */
static void page_name(void)
{
    static const char *const letters[PAK_NAME_CHARS] = {"pak.char.0", "pak.char.1", "pak.char.2", "pak.char.3",
                                                        "pak.char.4", "pak.char.5", "pak.char.6", "pak.char.7"};
    /* The letters stand on a page of their own in the pane, whose cells are shares of the row. */
    static const float letter_w = 20.0f, line_w = 16.0f, line_y = 190.0f;
    const float left = 0.5f * ((float)MWUI_PAGE_COLUMNS - letter_w * (float)PAK_NAME_CHARS);
    MwuiNode *name = s_page->name;
    int count = 0;
    name[count++] = (MwuiNode){.kind = MWUI_TEXT_ENTRY, .id = PAK_ID_NAME_FIELD, .bare = 1,
                               .cells = {left, 0, letter_w * (float)PAK_NAME_CHARS, (float)MWUI_PAGE_ROWS}};
    for (int i = 0; i < PAK_NAME_CHARS; ++i) {
        const float x = left + letter_w * (float)i;
        name[count++] = (MwuiNode){.kind = MWUI_LABEL, .id = PAK_ID_NAME_FIELD, .text_key = letters[i],
                                   .cells = {x, 0, letter_w, line_y - 10.0f}};
        /* The letter that is typed next stands on a heavy line. */
        name[count++] = (MwuiNode){.kind = MWUI_FILL, .gold = 1,
                                   .cells = {x + 0.5f * (letter_w - line_w), line_y, line_w,
                                             i == Pak_State()->cursor ? 32.0f : 11.0f}};
    }
    add_words("pak.title.name");
    add((MwuiNode){.kind = MWUI_PAGE, .min_h = NAME_H, .children = name, .child_count = count});
    add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_NAME_LETTER, .text_key = "pak.name.letter", .value_key = "pak.letter"});
    add_row(PAK_ID_NAME_NEXT, "pak.name.next");
    add_row(PAK_ID_NAME_DELETE, "pak.name.delete");
    add_row(PAK_ID_NAME_OK, "pak.done");
    add_rest();
    add_row(PAK_ID_BACK, "pak.back");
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
    add_rest();
    for (int i = 0; message_line(i, &length); ++i) {
        if (i >= MESSAGE_LINES) {
            (void)fprintf(stderr, "pak page: the message \"%s\" has more than %d lines\n", Pak_State()->message, MESSAGE_LINES);
            abort();
        }
        add_words(keys[i]);
    }
    add_rest();
    add_row(PAK_ID_OK, "pak.ok");
}

/**
 * Builds the question before a player is deleted or the card is changed for another. The cursor opens on NO.
 */
static void page_ask(void)
{
    if (Pak_State()->ask == PAK_ASK_DELETE) {
        add_words("pak.delete.0");
        add_words("pak.delete.name");
        add_words("pak.delete.1");
        add_words("pak.delete.2");
    } else {
        add_words("pak.replace.0");
        add_words("pak.replace.1");
    }
    add_rest();
    add_row(PAK_ID_NO, "pak.no");
    add_row(PAK_ID_YES, "pak.yes");
    add_rest();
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
        return page_end(first_player(), focus_id);
    case PAK_PAGE_NAME:
        page_name();
        return page_end(PAK_ID_NAME_LETTER, focus_id);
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
     * stick alone, reads no card file and lists its players with a tick box, so it has none of these words. */
    static const struct {
        const char *key;
        int rom_id;
        const char *text;
    } table[] = {
        {"pak.back", ROM_TEXT_GO_BACK, nullptr},
        {"pak.continue", ROM_TEXT_CONTINUE, nullptr},
        {"pak.done", ROM_TEXT_DONE, nullptr},
        {"pak.name.letter", 0, "LETTER"},
        {"pak.name.next", 0, "NEXT LETTER"},
        {"pak.name.delete", 0, "CLEAR LETTER"},
        {"pak.ok", ROM_TEXT_OK, nullptr},
        {"pak.no", ROM_TEXT_NO, nullptr},
        {"pak.yes", ROM_TEXT_YES, nullptr},
        {"pak.create", ROM_TEXT_CREATE_PLAYER, nullptr},
        {"pak.import", 0, "IMPORT PLAYER"},
        {"pak.damaged.0", 0, "THE PLAYERS ON THIS PAK"},
        {"pak.damaged.1", 0, "CANNOT BE READ"},
        {"pak.full", 0, "NO ROOM FOR A PLAYER"},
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
    if (strncmp(key, prefix, length) != 0 || key[length] < '0' || key[length] >= '0' + limit || key[length + 1] != '\0')
        return -1;
    return key[length] - '0';
}

/**
 * Gives the word of what a press on a profile does.
 * @param profile Zero based profile.
 * @return The word.
 */
static const char *option_word(int profile)
{
    switch (Pak_Option(profile)) {
    case PAK_OPTION_CREATE:
        return "CREATE";
    case PAK_OPTION_RENAME:
        return "RENAME";
    case PAK_OPTION_DELETE:
        return "DELETE";
    case PAK_OPTION_FIRST:
    case PAK_OPTION_LOAD:
        break;
    }
    return Pak_Ticked(profile) ? "LOADED" : "LOAD";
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
    const int profile = key_number(key, "pak.profile.", PAK_PROFILES);
    const int option = key_number(key, "pak.option.", PAK_PROFILES);
    const int letter = key_number(key, "pak.char.", PAK_NAME_CHARS);
    const int row = key_number(key, "pak.line.", MESSAGE_LINES);
    if (strcmp(key, "pak.player") == 0) {
        (void)snprintf(out, TEXT_BYTES, "PLAYER %d", s->slot + 1);
    } else if (strcmp(key, "pak.status") == 0) {
        const char *status = "NO PAK";
        if (s->present)
            status = s->damaged ? "PAK DAMAGED" : "PAK READY";
        (void)snprintf(out, TEXT_BYTES, "%s", status);
    } else if (profile >= 0) {
        (void)snprintf(out, TEXT_BYTES, "%d. %s", profile + 1, s->profile_names[profile][0] ? s->profile_names[profile] : "EMPTY");
    } else if (option >= 0) {
        return option_word(option);
    } else if (letter >= 0) {
        (void)snprintf(out, TEXT_BYTES, "%c", s->name[letter] ? s->name[letter] : ' ');
    } else if (row >= 0) {
        int length = 0;
        const char *line = message_line(row, &length);
        const int shown = line ? length : 0;
        (void)snprintf(out, TEXT_BYTES, "%.*s", shown, line ? line : "");
    } else if (strcmp(key, "pak.title.name") == 0) {
        return s->profile_names[s->profile][0] ? "ENTER A NAME" : RomText(ROM_TEXT_NEW_PLAYER);
    } else if (strcmp(key, "pak.delete.name") == 0) {
        return s->profile_names[s->profile];
    } else if (strcmp(key, "pak.letter") == 0) {
        (void)snprintf(out, TEXT_BYTES, "%c", s->name[s->cursor] ? s->name[s->cursor] : ' ');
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
