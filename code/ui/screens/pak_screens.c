/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The five Controller Pak page trees of screens 19 and 29, built over the per player Controller Pak model.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/prompt_line.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

enum { MAX_ROWS = 24, TEXT_RING = 32, TEXT_BYTES = 96 };

static MwuiNode rows[MAX_ROWS];
static MwuiNode root;
static int row_count;
static char ring[TEXT_RING][TEXT_BYTES];
static int ring_at;

/**
 * Starts a tree.
 * @param skin The skin of the root panel.
 */
static void tree_begin(MwuiSkin skin)
{
    row_count = 0;
    root = (MwuiNode){.kind = MWUI_PANEL, .skin = skin};
}

/**
 * Appends one node to the tree.
 * @param node The node.
 */
static void tree_add(MwuiNode node)
{
    if (row_count >= MAX_ROWS) {
        fprintf(stderr, "pak page: more than %d rows\n", MAX_ROWS);
        abort();
    }
    rows[row_count++] = node;
}

/**
 * Appends a label row.
 * @param key The text key.
 */
static void add_label(const char *key)
{
    tree_add((MwuiNode){.kind = MWUI_LABEL, .text_key = key});
}

/**
 * Appends a focusable button row.
 * @param id The row id.
 * @param key The text key.
 * @param disabled True to grey the row.
 */
static void add_button(int id, const char *key, bool disabled)
{
    tree_add((MwuiNode){.kind = MWUI_BUTTON, .id = id, .text_key = key, .disabled = disabled});
}

/**
 * Seals the tree: the rows become the children of the root.
 * @param focus_id Receives the row the focus starts on.
 * @return The root.
 */
static const MwuiNode *tree_end(int *focus_id)
{
    int first = 0;
    int chosen = 0;
    root.children = rows;
    root.child_count = row_count;
    for (int i = 0; i < row_count; ++i) {
        const bool focusable = rows[i].id != 0 && !rows[i].disabled;
        if (focusable && first == 0)
            first = rows[i].id;
        if (focusable && rows[i].id == Pak_State()->focus)
            chosen = rows[i].id;
    }
    if (focus_id)
        *focus_id = chosen != 0 ? chosen : first;
    return &root;
}

/**
 * Gives a formatted text from the ring that lives until the ring wraps.
 * @return A buffer of TEXT_BYTES bytes.
 */
static char *ring_next(void)
{
    char *text = ring[ring_at];
    ring_at = (ring_at + 1) % TEXT_RING;
    return text;
}

/**
 * Builds the slot list page.
 */
static void page_slots(void)
{
    static const char *const keys[PAK_SLOTS] = {"pak.slot.0", "pak.slot.1", "pak.slot.2", "pak.slot.3"};
    for (int i = 0; i < PAK_SLOTS; ++i)
        add_button(PAK_ID_SLOT + i, keys[i], false);
    if (Pak_State()->trials)
        add_button(PAK_ID_CONTINUE, "pak.continue", false);
    add_button(PAK_ID_BACK, "pak.back", false);
}

/**
 * Builds the profile list page.
 */
static void page_profiles(void)
{
    static const char *const keys[PAK_PROFILES] = {"pak.profile.0", "pak.profile.1", "pak.profile.2", "pak.profile.3"};
    for (int i = 0; i < PAK_PROFILES; ++i)
        add_button(PAK_ID_PROFILE + i, keys[i], false);
    add_button(PAK_ID_BACK, "pak.back", false);
}

/**
 * Builds the name entry page.
 */
static void page_name(void)
{
    add_label("pak.title.name");
    tree_add((MwuiNode){.kind = MWUI_TEXT_ENTRY, .id = PAK_ID_NAME_FIELD, .text_key = "pak.name.caption",
                        .value_key = "pak.name"});
    tree_add((MwuiNode){.kind = MWUI_CHOICE, .id = PAK_ID_NAME_LETTER, .text_key = "pak.letter.caption",
                        .value_key = "pak.letter"});
    add_button(PAK_ID_NAME_NEXT, "pak.name.next", false);
    add_button(PAK_ID_NAME_DELETE, "pak.name.delete", false);
    add_button(PAK_ID_NAME_OK, "pak.name.ok", false);
    add_button(PAK_ID_BACK, "pak.back", false);
}

/**
 * Builds the result notice page.
 */
static void page_result(void)
{
    add_label("pak.message");
    add_label("pak.prompt");
    add_button(PAK_ID_OK, "pak.ok", false);
}

/**
 * Builds the no players page: the notice over a stack of Create Player and Import Player.
 */
static void page_noplayers(void)
{
    add_label("pak.noplayers");
    add_button(PAK_ID_CREATE, "pak.create", false);
    add_button(PAK_ID_IMPORT, "pak.import", false);
}

/**
 * Builds the tree of the page now up.
 * @param state Unused, the pages keep one state.
 * @param focus_id Receives the first focused row.
 * @return The root node, valid until the next build.
 */
const MwuiNode *Pak_PageBuild(void *state, int *focus_id)
{
    (void)state;
    tree_begin(MWUI_SKIN_PANEL);
    switch (Pak_State()->page) {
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
    return tree_end(focus_id);
}

/**
 * Gives the fixed words of a key.
 * @param key The key.
 * @return The words, or nullptr for a key that is not fixed.
 */
static const char *fixed_text(const char *key)
{
    /* A row with rom_id 0 is a port word on the Controller Pak pages (19 and 29). The cartridge spells these pages out of
     * fragments such as NEW SLOT and LETTERS, so it has no ENTER A NAME, LETTER, NEXT LETTER, CLEAR LETTER, SAVE NAME,
     * NO PLAYERS DETECTED or IMPORT PLAYER string. */
    static const struct {
        const char *key;
        int rom_id;
        const char *text;
    } table[] = {
        {"pak.title.name", 0, "ENTER A NAME"},
        {"pak.back", ROM_TEXT_BACK, nullptr},
        {"pak.continue", ROM_TEXT_CONTINUE, nullptr},
        {"pak.name.caption", ROM_TEXT_NAME, nullptr},
        {"pak.letter.caption", 0, "LETTER"},
        {"pak.name.next", 0, "NEXT LETTER"},
        {"pak.name.delete", 0, "CLEAR LETTER"},
        {"pak.name.ok", 0, "SAVE NAME"},
        {"pak.ok", ROM_TEXT_OK, nullptr},
        {"pak.noplayers", 0, "NO PLAYERS DETECTED"},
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
 * Gives the words of a key that follows the state of the card.
 * @param key The key.
 * @return The words, or nullptr for a key that is not dynamic.
 */
static const char *dynamic_text(const char *key)
{
    const PakState *s = Pak_State();
    char *out = ring_next();
    int n = 0;
    if (sscanf(key, "pak.slot.%d", &n) == 1 && n >= 0 && n < PAK_SLOTS) {
        snprintf(out, TEXT_BYTES, "PLAYER %d  %s", n + 1, IN_PakPresent(n) ? "PAK READY" : "NO PAK");
    } else if (sscanf(key, "pak.profile.%d", &n) == 1 && n >= 0 && n < PAK_PROFILES) {
        const char *name = s->profile_names[n];
        snprintf(out, TEXT_BYTES, "PROFILE %d  %s", n + 1, name[0] ? name : "EMPTY");
    } else if (strcmp(key, "pak.name") == 0) {
        snprintf(out, TEXT_BYTES, "%s", s->name);
    } else if (strcmp(key, "pak.letter") == 0) {
        snprintf(out, TEXT_BYTES, "%c", s->name[s->cursor] ? s->name[s->cursor] : ' ');
    } else if (strcmp(key, "pak.message") == 0) {
        snprintf(out, TEXT_BYTES, "%s", s->message);
    } else if (strcmp(key, "pak.prompt") == 0) {
        /* The confirm input of Player 1 as it is bound now, read at every draw. */
        char line[PROMPT_LINE_BYTES];
        const int status = prompt_press_confirm(line, sizeof line);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND)
            return nullptr;
        snprintf(out, TEXT_BYTES, status == MOTECH_OK ? "%s TO CONTINUE" : "%s", line);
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
        fprintf(stderr, "Controller Pak screen %d refused (%s): %s\n", def->owner, motech_status_name(status), why);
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
                                       .build = Pak_PageBuild,
                                       .text = Pak_PageText};
    static const UI_ScreenDef dialog = {.owner = PAK_OWNER_DIALOG,
                                        .backdrop = UI_BACKDROP_LIVE,
                                        .layer = UI_LAYER_NOTICE,
                                        .name = "Controller Pak dialog",
                                        .build = Pak_PageBuild,
                                        .text = Pak_PageText};
    register_screen(&pages);
    register_screen(&dialog);
    PakBoot_Register();
}
