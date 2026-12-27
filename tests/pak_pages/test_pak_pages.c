/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: the card
 * loads and saves byte for byte, the player note is found, the player names edit through the card checksum, every one of
 * the four pages solves into one square in the middle with a focusable row and no note, card file or file name text, the four
 * slots keep their own cards, a click on a row of each page reaches G_MenuPakAction and moves the pages, and the boot probe and
 * the pages say the same of a folder, a file of noise and a card with a lost id area or index.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/MENU_SEAM.H"
#include "in_cpak.h"
#include "in_life.h"
#include "motech/engine.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/mwui_menu.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/title_state.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_screen.h"

enum { PLAYER_NOTE_FIRST_PAGE = 5, PROFILE_BYTES = 400 };

/* The profiles of the game, which a trial loads the chosen player into. */
struct Profile g_localPlayerProfiles[4];

static uint8_t card[IN_CPAK_BYTES];
static uint8_t container[IN_CPAK_DEX_BYTES];

/**
 * Points a player at a card file.
 * @param player Zero based player.
 * @param path File name.
 */
static void set_card(int player, const char *path)
{
    char name[16];
    (void)snprintf(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
}

/**
 * Stores a file in the in memory file system.
 * @param path File name.
 * @param bytes File bytes.
 * @param size Byte count.
 */
static void put_file(const char *path, const uint8_t *bytes, size_t size)
{
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, path, bytes, size) == MOTECH_OK);
}

/**
 * Builds a card as the cartridge keeps it: one player note of seven pages with a sealed packet, and a second note.
 */
static void build_card(void)
{
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    static const uint8_t title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};
    IN_CpakFormat(card);
    for (int i = 0; i < PAK_PROFILES; ++i)
        memcpy(packet + (size_t)i * PROFILE_BYTES, i == 0 ? "ALPHA" : i == 1 ? "BETA" : "", i < 2 ? 5 : 1);
    uint8_t *note = card + 0x300;
    memcpy(note, "NRWE", 4);
    note[4] = 0x35;
    note[5] = 0x31;
    note[6] = 0;
    note[7] = PLAYER_NOTE_FIRST_PAGE;
    memcpy(note + 0x10, title, sizeof title);
    for (unsigned page = PLAYER_NOTE_FIRST_PAGE; page < PLAYER_NOTE_FIRST_PAGE + PAK_PLAYER_NOTE_PAGES; ++page)
        card[0x100 + page * 2 + 1] = page + 1 < PLAYER_NOTE_FIRST_PAGE + PAK_PLAYER_NOTE_PAGES ? (uint8_t)(page + 1) : 1;
    note = card + 0x320;
    memcpy(note, "NABC", 4);
    note[4] = 0x30;
    note[5] = 0x31;
    note[7] = 20;
    note[0x10] = 0x1A;
    card[0x100 + 20 * 2 + 1] = 1;
    in_pakfmt_players_encode(packet);
    for (unsigned page = 0, done = 0; page < PAK_PLAYER_NOTE_PAGES; ++page, done += IN_CPAK_PAGE) {
        const unsigned take = IN_PAKFMT_PLAYER_BYTES - done < IN_CPAK_PAGE ? IN_PAKFMT_PLAYER_BYTES - done : IN_CPAK_PAGE;
        memcpy(card + ((size_t)PLAYER_NOTE_FIRST_PAGE + page) * (size_t)IN_CPAK_PAGE, packet + done, take);
        if (take < IN_CPAK_PAGE)
            break;
    }
    IN_CpakIndexSeal(card);
}

/**
 * Builds the DexDrive container around the card: the magic, a recognisable header and the card.
 */
static void build_container(void)
{
    memset(container, 0, sizeof container);
    for (size_t i = 0; i < IN_CPAK_DEX_MAGIC_BYTES; ++i)
        container[i] = (uint8_t)IN_CPAK_DEX_MAGIC[i];
    for (unsigned i = IN_CPAK_DEX_MAGIC_BYTES; i < IN_CPAK_DEX_HEADER; ++i)
        container[i] = (uint8_t)(i * 31u + 7u);
    memcpy(container + IN_CPAK_DEX_HEADER, card, IN_CPAK_BYTES);
}

/**
 * A DexDrive container loads into the model and saves back byte for byte, with the header kept.
 */
static void dexdrive_is_byte_exact(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static uint8_t again[IN_CPAK_BYTES];
    size_t size = 0;
    put_file("dex.bin", container, sizeof container);
    set_card(0, "dex.bin");
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK && !memcmp(image, card, IN_CPAK_BYTES));
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    const uint8_t *file = InTest_File("dex.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, sizeof container));
    image[0x1234] = (uint8_t)((unsigned)image[0x1234] ^ 0xFFu);
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    file = InTest_File("dex.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER) &&
               file[IN_CPAK_DEX_HEADER + 0x1234] == (uint8_t)((unsigned)card[0x1234] ^ 0xFFu));
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK && Pak_CardRead(0, again) == MOTECH_OK && !memcmp(again, image, IN_CPAK_BYTES));
    image[0x1234] = (uint8_t)((unsigned)image[0x1234] ^ 0xFFu);
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    file = InTest_File("dex.bin", &size);
    TEST_CHECK(file && !memcmp(file, container, sizeof container));
    TEST_CHECK(Pak_CardRead(3, image) == MOTECH_ERR_NOT_FOUND && Pak_CardRead(9, image) == MOTECH_ERR_INVALID);
}

/**
 * The player note is the only note the model looks for: it is found by its title and nothing else of the card is listed.
 */
static void players_note_is_found(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_PlayersFind(image) == 0 && Pak_PlayersFind(nullptr) == MOTECH_ERR_INVALID);
    memcpy(image + 0x340, image + 0x300, 0x20); /* the player note moves to a later note slot */
    memset(image + 0x300, 0, 0x20);
    TEST_CHECK(Pak_PlayersFind(image) == 2);
    image[0x340 + 0x10] = (uint8_t)((unsigned)image[0x340 + 0x10] ^ 0x01u); /* a note with another title is not the player note */
    TEST_CHECK(Pak_PlayersFind(image) == MOTECH_ERR_NOT_FOUND);
    IN_CpakFormat(image);
    TEST_CHECK(Pak_PlayersFind(image) == MOTECH_ERR_NOT_FOUND);
}

/**
 * A profile name changes through the packet and the card checksum, and a damaged packet is refused.
 */
static void players_edit_through_the_checksum(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    char text[PAK_NAME_BYTES];
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(Pak_NameText(packet, text) && !strcmp(text, "ALPHA"));
    TEST_CHECK(Pak_NameText(packet + PROFILE_BYTES, text) && !strcmp(text, "BETA"));
    TEST_CHECK(Pak_NameText(packet + (size_t)2 * PROFILE_BYTES, text) && text[0] == 0);
    memset(packet + (size_t)2 * PROFILE_BYTES, 0, PAK_NAME_CHARS);
    static const uint8_t bob7[5] = {'B', 'O', 'B', ' ', '7'};
    memcpy(packet + (size_t)2 * PROFILE_BYTES, bob7, sizeof bob7);
    TEST_CHECK(Pak_PlayersWrite(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK && Pak_NameText(packet + (size_t)2 * PROFILE_BYTES, text) &&
               !strcmp(text, "BOB 7"));
    packet[0] = 0x01;
    TEST_CHECK(Pak_NameText(packet, text) == false);
    image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] =
        (uint8_t)((unsigned)image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] ^ 0x40u);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_ERR_CONTRACT);
}

/**
 * Tests that a text names no note, no card file and no file name.
 * @param text The words of a row.
 * @return True when the text is clean.
 */
static bool text_is_clean(const char *text)
{
    static const char *const banned[] = {"NOTE", "DEX", "BIOS", "ERASE", "FREE", "PAGES", " FILE", ".PAK", ".MPK", ".BIN", ".pak",
                                         ".mpk", ".bin"};
    for (size_t i = 0; i < sizeof banned / sizeof banned[0]; ++i)
        if (strstr(text, banned[i]))
            return false;
    return true;
}

/**
 * Every page of the state builds a tree that solves with at least one focusable row, and every key has words.
 * @return Count of the pages built.
 */
static int every_page_builds(void)
{
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    PakState *state = Pak_State();
    int built = 0;
    for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
        int focus = 0;
        state->page = (PakPage)page;
        (void)snprintf(state->message, sizeof state->message, "A MESSAGE");
        const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
        TEST_CHECK(root && root->kind == MWUI_PANEL && root->child_count > 0 && focus != 0);
        /* every page is the one square of glass, 224 design units a side, so it never jumps */
        float width = 0, height = 0;
        TEST_CHECK(mwui_measure(root, theme, 1.0f, &width, &height));
        TEST_CHECK(width == 672.0f / 3.0f && height == width);
        const int count = mwui_layout(root, theme, (MwuiRect){0, 0, 1280, 960}, 3.0f, boxes, UI_SCENE_MAX_BOXES);
        TEST_CHECK(count > 0);
        int focusable = 0;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            if (node->kind == MWUI_IMAGE)
                continue; /* the key of a picture */
            TEST_CHECK(!node->text_key || Pak_PageText(nullptr, node->text_key));
            TEST_CHECK(!node->value_key || Pak_PageText(nullptr, node->value_key));
            /* Only the name entry keeps a "title" key: no page carries an invented header. */
            TEST_CHECK(!node->text_key || strncmp(node->text_key, "pak.title.", 10) != 0 ||
                       !strcmp(node->text_key, "pak.title.name"));
            TEST_CHECK(!node->text_key || text_is_clean(Pak_PageText(nullptr, node->text_key)));
            TEST_CHECK(!node->value_key || text_is_clean(Pak_PageText(nullptr, node->value_key)));
            focusable += boxes[i].focusable;
        }
        TEST_CHECK(focusable > 0 && mwui_focus_first(boxes, count) != 0);
        ++built;
    }
    TEST_CHECK(Pak_PageText(nullptr, "pak.no.such.key") == nullptr);
    return built;
}

/**
 * Every page stands in the middle of odd window shapes inside the five percent safe area, with each focusable row in the window.
 */
static void every_page_fits_odd_windows(void)
{
    static const float windows[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    const MwuiTheme *theme = mwui_theme_shared();
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    PakState *state = Pak_State();
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
        const float width = windows[w][0], height = windows[w][1];
        const float fit = width / 4 < height / 3 ? width / 4 : height / 3;
        for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
            int focus = 0;
            state->page = (PakPage)page;
            const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
            TEST_CHECK(root && root->kind == MWUI_PANEL);
            const float scale = 3 * fit / theme->design_h;
            float w0 = 0, h0 = 0;
            TEST_CHECK(mwui_measure(root, theme, scale, &w0, &h0) && w0 <= 0.95f * width && h0 <= 0.95f * height);
            const MwuiRect pane = {(width - w0) * 0.5f, (height - h0) * 0.5f, (width + w0) * 0.5f, (height + h0) * 0.5f};
            const int count = mwui_layout(root, theme, pane, scale, boxes, UI_SCENE_MAX_BOXES);
            TEST_CHECK(count > 0 && mwui_focus_first(boxes, count) != 0);
            for (int i = 0; i < count; ++i) {
                const MwuiRect r = boxes[i].rect;
                TEST_CHECK(!boxes[i].focusable || (r.x0 >= 0 && r.y0 >= 0 && r.x1 <= width && r.y1 <= height &&
                                                   r.x1 > r.x0 && r.y1 > r.y0));
            }
        }
    }
}

/**
 * Clicks the row with an id on the page now up, as UI_ScreenInput does after the pointer solved it.
 * @param id The row id.
 * @return The status of G_MenuPakAction.
 */
static int click(int id)
{
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int focus = 0;
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
    const int count = mwui_layout(root, theme, (MwuiRect){0, 0, 1280, 960}, 3.0f, boxes, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; ++i) {
        if (boxes[i].node->id != id || !boxes[i].focusable)
            continue;
        const float x = (boxes[i].rect.x0 + boxes[i].rect.x1) * 0.5f;
        const float y = (boxes[i].rect.y0 + boxes[i].rect.y1) * 0.5f;
        TEST_CHECK(mwui_hit(boxes, count, x, y) == id);
        const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = id};
        return G_MenuPakAction(Pak_PageOwner(Pak_State()->page), &action);
    }
    TEST_CHECK(!"the row is not on the page");
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Reads the message as the lines of the result page put together again.
 * @return The words.
 */
static const char *message_shown(void)
{
    static char text[128];
    const char *const lines[] = {"pak.line.0", "pak.line.1", "pak.line.2"};
    text[0] = 0;
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        const char *line = Pak_PageText(nullptr, lines[i]);
        TEST_CHECK(line && strlen(line) <= 26);
        if (line[0] == 0)
            break;
        const size_t used = strlen(text);
        (void)snprintf(text + used, sizeof text - used, "%s%s", used ? " " : "", line);
    }
    return text;
}

/**
 * Turns a row of the page now up, as left and right do.
 * @param id The row id.
 * @param delta Minus one or one.
 * @return The status of G_MenuPakAction.
 */
static int turn(int id, int delta)
{
    const MwuiAction action = {.kind = MWUI_ACT_ADJUST, .id = id, .delta = delta};
    return G_MenuPakAction(Pak_PageOwner(Pak_State()->page), &action);
}

/**
 * Moves the cursor of the page now up to a row.
 * @param id The row id.
 */
static void stand_on(int id)
{
    const MwuiAction action = {.kind = MWUI_ACT_FOCUS, .id = id};
    TEST_CHECK(G_MenuPakAction(Pak_PageOwner(Pak_State()->page), &action) == MOTECH_OK);
}

/**
 * Turns the card page to one slot of the card, as a player would.
 * @param profile Zero based slot of the card.
 */
static void show_slot(int profile)
{
    for (int i = 0; i < PAK_PROFILES && Pak_State()->profile != profile; ++i)
        TEST_CHECK(turn(PAK_ID_SLOT, 1) == MOTECH_OK);
    TEST_CHECK(Pak_State()->profile == profile);
}

/**
 * Tells whether the words of a key are these.
 * @param key The key.
 * @param words The words.
 * @return True for the same words.
 */
static bool says(const char *key, const char *words)
{
    const char *text = Pak_PageText(nullptr, key);
    return text && !strcmp(text, words);
}

/**
 * Opens the pages at the card of a slot, with the player selector as a player would.
 * @param slot Zero based slot.
 */
static void open_at(int slot)
{
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    for (int i = 0; i < PAK_SLOTS && Pak_State()->slot != slot; ++i)
        TEST_CHECK(click(PAK_ID_PLAYER) == MOTECH_OK);
    TEST_CHECK(Pak_State()->slot == slot && Pak_State()->page == PAK_PAGE_CARD);
}

/**
 * Clicks through the pages: the player selector, a name edit, the refused ids of the removed rows and back out.
 */
static void clicks_walk_the_pages(void)
{
    size_t size = 0;
    put_file("walk.bin", container, sizeof container);
    set_card(1, "walk.bin");
    UI_ScreensPak();
    Pak_Begin();
    PakState *state = Pak_State();
    open_at(1);
    TEST_CHECK(says("pak.title", "CONTROLLER PAK") && says("pak.tab.1", "PLAYER 2") && says("pak.status", "PAK 2 READY"));
    TEST_CHECK(state->profile_ok && !strcmp(state->profile_names[0], "ALPHA") && state->players == 2);
    TEST_CHECK(state->profile == 0 && says("pak.name", "ALPHA") && says("pak.slot", "SLOT 1 OF 4") && says("pak.used", "2 OF 4 SLOTS USED"));
    /* Left and right turn the slot, all the way round. An empty one can only be created, and only a trial loads a player. */
    TEST_CHECK(turn(PAK_ID_SLOT, -1) == MOTECH_OK && state->profile == 3 && says("pak.name", "<EMPTY>") && says("pak.slot", "SLOT 4 OF 4"));
    TEST_CHECK(Pak_Can(PAK_ID_CREATE) && !Pak_Can(PAK_ID_RENAME) && !Pak_Can(PAK_ID_DELETE) && !Pak_Can(PAK_ID_LOAD));
    show_slot(1);
    TEST_CHECK(Pak_Can(PAK_ID_RENAME) && Pak_Can(PAK_ID_DELETE) && !Pak_Can(PAK_ID_CREATE) && !Pak_Can(PAK_ID_LOAD));
    const MwuiAction create = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_CREATE};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &create) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_CARD);
    /* A rename opens behind the last letter. A letter goes on, the last place keeps the cursor and a backspace takes it back. */
    TEST_CHECK(click(PAK_ID_RENAME) == MOTECH_OK && state->page == PAK_PAGE_NAME && !strncmp(state->name, "BETA    ", 8));
    TEST_CHECK(state->cursor == 4 && says("pak.title.name", "ENTER A NAME") && says("pak.key.Z", "Z") && !Pak_PageText(nullptr, "pak.key.ZZ"));
    TEST_CHECK(click(PAK_ID_NAME_ERASE) == MOTECH_OK && state->cursor == 3 && !strncmp(state->name, "BET     ", 8));
    TEST_CHECK(click(PAK_ID_NAME_SPACE) == MOTECH_OK && click(PAK_ID_NAME_KEY + 2) == MOTECH_OK && click(PAK_ID_NAME_KEY + 35) == MOTECH_OK);
    TEST_CHECK(state->cursor == 6 && !strncmp(state->name, "BET C9  ", 8));
    TEST_CHECK(click(PAK_ID_NAME_KEY) == MOTECH_OK && click(PAK_ID_NAME_KEY + 1) == MOTECH_OK && state->cursor == 7 &&
               !strcmp(state->name, "BET C9AB"));
    TEST_CHECK(click(PAK_ID_NAME_ERASE) == MOTECH_OK && state->cursor == 7 && !strcmp(state->name, "BET C9A "));
    TEST_CHECK(click(PAK_ID_NAME_ERASE) == MOTECH_OK && state->cursor == 6 && !strcmp(state->name, "BET C9  "));
    TEST_CHECK(click(PAK_ID_NAME_OK) == MOTECH_OK && state->page == PAK_PAGE_CARD && state->focus == PAK_ID_RENAME);
    TEST_CHECK(state->profile == 1 && !strcmp(state->profile_names[1], "BET C9") && says("pak.name", "BET C9"));
    const uint8_t *file = InTest_File("walk.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER));
    /* No note, erase or card file action survives: the ids of the removed rows are refused. */
    static const int removed[] = {10, 13, 20, 40, 50, 53, 60, 75, 80, 81, 82, 90, 91};
    for (size_t i = 0; i < sizeof removed / sizeof removed[0]; ++i) {
        const MwuiAction old = {.kind = MWUI_ACT_ACTIVATE, .id = removed[i]};
        TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &old) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_CARD);
    }
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->finished && UI_ScreenTop(UI_LAYER_MENU) != PAK_OWNER_PAGES);
    const MwuiAction none = {.kind = MWUI_ACT_ACTIVATE, .id = 999};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &none) == MOTECH_ERR_NOT_FOUND && G_MenuPakAction(7, &none) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, nullptr) == MOTECH_ERR_INVALID);
}

static int selections, selection_status;

/**
 * Stands in for the one opener of character select.
 * @return The status the test set.
 */
int G_MenuOpenCharacterSelect(void)
{
    ++selections;
    return selection_status;
}

/**
 * A one player trial opens the pages with a Continue row that leads on to character select. Any other visit has no such row
 * and refuses its id, and a refused character select leaves the page up.
 */
static void trials_continue_to_character_select(void)
{
    const MwuiAction go = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_CONTINUE};
    PakState *state = Pak_State();
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &go) == MOTECH_ERR_NOT_FOUND && selections == 0);
    TEST_CHECK(UI_ScreenClose(PAK_OWNER_PAGES) == MOTECH_OK);

    Pak_BeginTrials(0);
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.continue"), "CONTINUE"));
    selection_status = MOTECH_ERR_NOT_FOUND;
    TEST_CHECK(click(PAK_ID_CONTINUE) == MOTECH_ERR_NOT_FOUND && selections == 1 && state->trials);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES);
    selection_status = MOTECH_OK;
    TEST_CHECK(click(PAK_ID_CONTINUE) == MOTECH_OK && selections == 2 && !state->trials);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) != PAK_OWNER_PAGES);
}

/**
 * A one player trial opens on the card of the player who asked for it and loads the chosen player into the first seat with
 * everything the card holds, and asks for a new game or to continue. An empty row opens the name entry, and a card pulled in
 * between is reported.
 */
static void trials_load_a_saved_player(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    char text[96];
    Profile *player = &g_localPlayerProfiles[0];
    PakState *state = Pak_State();
    selection_status = MOTECH_OK;
    selections = 0;

    /* BETA finished trials 1 and 3, holds 1234 of progress and won 7 times. */
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK);
    Profile saved;
    memcpy(&saved, packet + PROFILE_BYTES, sizeof saved);
    saved.levelFlags[0][0] = 5;
    saved.progress = 1234;
    saved.wins = 7;
    memcpy(packet + PROFILE_BYTES, &saved, sizeof saved);
    TEST_CHECK(Pak_PlayersWrite(image, 0, packet) == MOTECH_OK);
    put_file("walk.bin", image, sizeof image);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);

    Pak_BeginTrials(1);
    TEST_CHECK(state->slot == 1 && UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    player->player = -1;
    show_slot(2);
    TEST_CHECK(!Pak_Can(PAK_ID_LOAD) && click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && selections == 0);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_CARD);

    /* The new game page is not registered yet, so it refuses and the card stays up. */
    show_slot(1);
    TEST_CHECK(Pak_Can(PAK_ID_LOAD) && click(PAK_ID_LOAD) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_CARD);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES && state->trials);
    UI_ScreensTitle();
    TEST_CHECK(click(PAK_ID_LOAD) == MOTECH_OK && selections == 0 && !state->trials);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME && UI_ScreenClose(TITLE_OWNER_NEW_GAME) == MOTECH_OK);
    TEST_CHECK(!memcmp(player->name, "BETA", 5) && player->owner == 1 && player->player == 1 && player->fresh == 0);
    TEST_CHECK(player->levelFlags[0][0] == 5 && player->progress == 1234 && player->wins == 7);

    /* The card goes away while its players are listed. */
    Pak_BeginTrials(1);
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    /* the page opens on the loaded player */
    int focus = 0;
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_LOAD && state->profile == 1 && Pak_Ticked(1));
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(click(PAK_ID_LOAD) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_RESULT && selections == 0);
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "THE PLAYER COULD NOT BE LOADED") && !memcmp(player->name, "BETA", 5));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_CARD && !state->present);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.status"), "NO PAK"));
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->finished);
    TEST_CHECK(Pak_ProfileRead(0, nullptr) == MOTECH_ERR_INVALID);
}

/**
 * A player goes back into its own profile of the card file and nothing else changes. Another card, another name, an empty slot
 * and a card with no players are refused and stay as they are.
 */
static bool profiles_equal(const uint8_t *bytes, const Profile *want)
{
    Profile got;
    memcpy(&got, bytes, sizeof got);
    return !memcmp(got.name, want->name, sizeof got.name) && got.time == want->time && got.owner == want->owner &&
           got.player == want->player && got.fresh == want->fresh && got.slot == want->slot &&
           got.progress == want->progress && got.bonus2 == want->bonus2 && got.bonus0 == want->bonus0 &&
           got.bonus1 == want->bonus1 && got.count == want->count &&
           !memcmp(got.levelProgress, want->levelProgress, sizeof got.levelProgress) && got.rank == want->rank &&
           !memcmp(got.plays, want->plays, sizeof got.plays) &&
           !memcmp(got.achievementFlags, want->achievementFlags, sizeof got.achievementFlags) &&
           !memcmp(got.kindFlags, want->kindFlags, sizeof got.kindFlags) && got.wins == want->wins &&
           got.kills == want->kills && got.deaths == want->deaths && got.statisticsTail == want->statisticsTail &&
           !memcmp(got.unlockFlags, want->unlockFlags, sizeof got.unlockFlags) && got.groupFlags == want->groupFlags &&
           !memcmp(got.levelFlags, want->levelFlags, sizeof got.levelFlags) &&
           !memcmp(got.times, want->times, sizeof got.times) && got.trackFlags == want->trackFlags &&
           !memcmp(got.slotLevels, want->slotLevels, sizeof got.slotLevels) &&
           !memcmp(got.setting, want->setting, sizeof got.setting);
}

static void player_saves_to_its_card(void)
{
    static uint8_t image[IN_CPAK_BYTES], before[IN_CPAK_BYTES], blank[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES], again[IN_PAKFMT_PLAYER_BYTES];
    size_t size = 0;
    Profile player;
    put_file("walk.bin", container, sizeof container);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK && Pak_CardRead(1, before) == MOTECH_OK);
    TEST_CHECK(Pak_PlayersRead(before, 0, packet) == MOTECH_OK);
    memcpy(&player, packet + PROFILE_BYTES, sizeof player);
    player.levelFlags[0][0] = 0x15;
    player.times[7] = 90;
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_OK);

    /* The bytes are in the file, behind the DexDrive header, and read back after the cards are dropped from memory. */
    const uint8_t *file = InTest_File("walk.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER));
    memcpy(image, file + IN_CPAK_DEX_HEADER, sizeof image);
    TEST_CHECK(Pak_PlayersRead(image, 0, again) == MOTECH_OK && profiles_equal(again + PROFILE_BYTES, &player));
    TEST_CHECK(!memcmp(again, packet, PROFILE_BYTES) &&
               !memcmp(again + (size_t)2 * PROFILE_BYTES, packet + (size_t)2 * PROFILE_BYTES, (size_t)2 * PROFILE_BYTES + 4));
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK && Pak_Load(1) == MOTECH_OK && !strcmp(Pak_State()->profile_names[1], "BETA"));

    TEST_CHECK(Pak_CardRead(1, before) == MOTECH_OK);
    Profile other = player;
    other.levelFlags[0][0] = 0xFF;
    other.name[0] = 'Z';
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    other = player;
    other.levelFlags[0][0] = 0xFF;
    other.time = 99; /* the number of another card */
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    TEST_CHECK(Pak_CardRead(1, image) == MOTECH_OK && !memcmp(image, before, sizeof image));
    TEST_CHECK(Pak_PlayerSave(4, 1, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, 4, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, 1, nullptr) == MOTECH_ERR_INVALID);
    IN_CpakFormat(blank);
    put_file("walk.bin", blank, sizeof blank);
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK && Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
}

/**
 * A player made on an empty row holds what a new player of the cartridge holds, so it can choose a character.
 */
static void created_player_is_a_new_player(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Profile player;
    PakState *state = Pak_State();
    IN_CpakFormat(blank);
    put_file("walk.bin", blank, sizeof blank);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);
    Pak_Begin();
    open_at(1);
    TEST_CHECK(!state->profile_ok && !state->damaged && !state->full);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && state->players_note >= 0);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.title.name"), "NEW PLAYER") && state->cursor == 0);
    for (int i = 0; i < PAK_PROFILES; ++i) {
        TEST_CHECK(Pak_ProfileRead(i, record) == MOTECH_OK);
        memcpy(&player, record, sizeof player);
        TEST_CHECK(player.name[0] == 0 && player.player == -1 && player.fresh == 0 && player.levelFlags[0][0] == 0);
        TEST_CHECK(player.achievementFlags[7] == 0xA1 && player.unlockFlags[0] == 0x1D);
        for (size_t level = 0; level < sizeof player.levelProgress; ++level)
            TEST_CHECK(player.levelProgress[level] == 2);
        static const uint8_t settings[5] = {0, 1, 134, 132, 0};
        TEST_CHECK(!memcmp(player.setting, settings, sizeof settings));
    }
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_CARD && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
}

static const char *picked_file;

/**
 * The file picker seam of the tests: stands in for the native dialog and the live load of the picked file.
 * @param slot Zero based slot.
 * @param label Receives the picked file name.
 * @param label_cap Capacity of label.
 * @return MOTECH_OK for a load or a cancel, MOTECH_ERR_FORMAT for a file that is not a Controller Pak.
 */
static int fake_picker(int slot, char *label, size_t label_cap)
{
    if (!picked_file)
        return MOTECH_OK;
    set_card(slot, picked_file);
    if (IN_PakReload(slot) != MOTECH_OK) {
        set_card(slot, "");
        (void)IN_PakReload(slot);
        return MOTECH_ERR_FORMAT;
    }
    (void)snprintf(label, label_cap, "%s", picked_file);
    return MOTECH_OK;
}

/**
 * Empties the seat of a slot, as it is before an import.
 * @param slot Zero based slot.
 */
static void seat_empty(int slot)
{
    set_card(slot, "");
    TEST_CHECK(IN_PakReload(slot) == MOTECH_ERR_NOT_FOUND);
}

/**
 * Import Player: a cancel, an unrecognized file and an empty pak on a seat with no pak, a pak with players, and the question before
 * a pak that holds players is changed for another.
 */
static void import_player_outcomes(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    static const uint8_t junk[100] = {1, 2, 3};
    char text[96];
    put_file("found.mpk", card, sizeof card);
    put_file("junk.mpk", junk, sizeof junk);
    IN_CpakFormat(blank);
    put_file("empty.mpk", blank, sizeof blank);
    seat_empty(3);
    Pak_ImportSet(fake_picker);
    PakState *state = Pak_State();
    Pak_BeginTrials(3); /* the player with no pak asked for the trial, so the page opens on that seat */
    open_at(3);

    /* The seat says NO PAK. With no card there is no slot to turn and nothing to create a player on. */
    int focus = 0;
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_IMPORT && says("pak.status", "NO PAK") && says("pak.import", "IMPORT"));
    static const int greyed[] = {PAK_ID_SLOT, PAK_ID_LOAD, PAK_ID_CREATE, PAK_ID_RENAME, PAK_ID_DELETE};
    for (size_t i = 0; i < sizeof greyed / sizeof greyed[0]; ++i) {
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = greyed[i]};
        TEST_CHECK(!Pak_Can(greyed[i]) && G_MenuPakAction(PAK_OWNER_PAGES, &press) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_CARD);
    }

    /* A cancelled picker leaves the page as it was. */
    picked_file = nullptr;
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_CARD && !IN_PakPresent(3));

    /* A file that is not a Controller Pak says ERROR UNRECOGNIZED and the seat stays empty. */
    picked_file = "junk.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) == PAK_OWNER_DIALOG);
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "ERROR UNRECOGNIZED") && !IN_PakPresent(3));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_CARD && UI_ScreenTop(UI_LAYER_NOTICE) != PAK_OWNER_DIALOG);

    /* A valid pak with zero players says NO PLAYERS FOUND, and its card then has four empty rows. */
    picked_file = "empty.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT && IN_PakPresent(3));
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "NO PLAYERS FOUND") && state->players == 0);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_CARD && Pak_Can(PAK_ID_CREATE));

    /* A pak with players goes straight back to the list. */
    seat_empty(3);
    picked_file = "found.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_CARD);
    TEST_CHECK(state->slot == 3 && state->players == 2 && !strcmp(state->profile_names[0], "ALPHA") &&
               !strcmp(state->profile_names[1], "BETA"));

    /* That pak holds players now, so another one takes its place only after a yes. The cursor opens on NO. */
    picked_file = "empty.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_ASK && state->ask == PAK_ASK_IMPORT);
    TEST_CHECK(Pak_PageBuild(nullptr, &(int){0}) && state->focus == PAK_ID_NO);
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && state->page == PAK_PAGE_CARD && state->players == 2);
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && click(PAK_ID_YES) == MOTECH_OK && state->page == PAK_PAGE_RESULT && state->players == 0);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
    Pak_ImportSet(nullptr);
}

/**
 * The rows of a player act on the slot shown: a delete asks first and takes that player alone, and no other controller answers a
 * question.
 */
static void rows_of_a_player(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES], before[IN_PAKFMT_PLAYER_BYTES];
    PakState *state = Pak_State();
    put_file("walk.bin", card, sizeof card);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK && Pak_CardRead(1, image) == MOTECH_OK && Pak_PlayersRead(image, 0, before) == MOTECH_OK);
    Pak_BeginTrials(1);
    open_at(1);
    show_slot(1);
    /* The cursor lights the row it moves to, and a pointer that leaves every row leaves the light. */
    stand_on(PAK_ID_DELETE);
    stand_on(0);
    int focus = 0;
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_DELETE);
    TEST_CHECK(click(PAK_ID_RENAME) == MOTECH_OK && state->page == PAK_PAGE_NAME);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_CARD && state->focus == PAK_ID_RENAME && state->profile == 1);

    /* The third controller asks. The first one is not heard until the question is closed. */
    const MwuiAction ask = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_DELETE, .seat = 2}, yes = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_YES, .seat = 2};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &ask) == MOTECH_OK && state->page == PAK_PAGE_ASK && state->ask == PAK_ASK_DELETE);
    TEST_CHECK(says("pak.name", "BETA") && says("pak.delete.0", "DELETE PLAYER"));
    TEST_CHECK(click(PAK_ID_YES) == MOTECH_OK && state->page == PAK_PAGE_ASK);
    const MwuiAction back = {.kind = MWUI_ACT_BACK, .seat = 2};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_DIALOG, &back) == MOTECH_OK && state->page == PAK_PAGE_CARD && state->players == 2);

    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &ask) == MOTECH_OK &&
               G_MenuPakAction(PAK_OWNER_DIALOG, &yes) == MOTECH_OK && state->page == PAK_PAGE_CARD);
    TEST_CHECK(state->players == 1 && state->profile_names[1][0] == 0 && state->profile == 1);
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_CREATE); /* DELETE is grey now, so the cursor leaves it */
    TEST_CHECK(Pak_CardRead(1, image) == MOTECH_OK && Pak_PlayersRead(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(!memcmp(packet, before, PROFILE_BYTES) &&
               !memcmp(packet + (size_t)2 * PROFILE_BYTES, before + (size_t)2 * PROFILE_BYTES, (size_t)2 * PROFILE_BYTES));
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->finished);
}

/** A card whose players cannot be read and a card filled by other games say so, and only another card helps. */
static void broken_and_full_cards(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    PakState *state = Pak_State();
    int focus = 0;
    memcpy(image, card, sizeof image);
    image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] = (uint8_t)((unsigned)image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] ^ 0x40u);
    put_file("walk.bin", image, sizeof image);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);
    Pak_BeginTrials(1);
    TEST_CHECK(state->damaged && !state->unusable && says("pak.status", "PAK 2 DAMAGED"));
    TEST_CHECK(says("pak.wrong.0", "THE PLAYERS ON THIS PAK") && says("pak.wrong.1", "CANNOT BE READ"));
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_IMPORT && !Pak_Can(PAK_ID_SLOT));

    IN_CpakFormat(image);
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
        image[0x100 + page * 2 + 1] = 1;
    IN_CpakIndexSeal(image);
    put_file("walk.bin", image, sizeof image);
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);
    Pak_BeginTrials(1);
    TEST_CHECK(state->full && !state->damaged && says("pak.wrong.1", "NO ROOM FOR A PLAYER") && says("pak.status", "PAK 2 READY"));
    focus = 0;
    TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_IMPORT && !Pak_Can(PAK_ID_CREATE) && !Pak_Can(PAK_ID_SLOT));
}

/**
 * Each of the four slots keeps its own Controller Pak: a player made on one slot never touches another, and the selector passes a
 * player with no pak and no controller.
 */
static void four_slots_are_independent(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    static uint8_t before[PAK_SLOTS][IN_CPAK_BYTES];
    static uint8_t after[IN_CPAK_BYTES];
    char path[16];
    IN_CpakFormat(blank);
    for (int slot = 0; slot < PAK_SLOTS; ++slot) {
        (void)snprintf(path, sizeof path, "slot%d.mpk", slot);
        if (slot != 2) /* the test file system holds eight files */
            put_file(path, blank, sizeof blank);
        set_card(slot, slot == 2 ? "" : path);
        (void)IN_PakReload(slot);
        TEST_CHECK(Pak_CardRead(slot, before[slot]) == (slot == 2 ? MOTECH_ERR_NOT_FOUND : MOTECH_OK));
    }
    PakState *state = Pak_State();
    Pak_Begin();
    TEST_CHECK(state->slot == 0 && Pak_SeatOffered(1) && !Pak_SeatOffered(2) && UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    static const int order[] = {1, 3, 0, 1};
    for (size_t i = 0; i < sizeof order / sizeof order[0]; ++i)
        TEST_CHECK(turn(PAK_ID_PLAYER, 1) == MOTECH_OK && state->slot == order[i]);
    TEST_CHECK(turn(PAK_ID_PLAYER, -1) == MOTECH_OK && state->slot == 0 && turn(PAK_ID_PLAYER, -1) == MOTECH_OK && state->slot == 3);
    TEST_CHECK(turn(PAK_ID_PLAYER, -1) == MOTECH_OK && state->slot == 1);
    /* The pointer goes straight to the tab of a player that has one. */
    TEST_CHECK(click(PAK_ID_SEAT + 3) == MOTECH_OK && state->slot == 3 && state->focus == PAK_ID_PLAYER);
    TEST_CHECK(click(PAK_ID_SEAT + 1) == MOTECH_OK && state->slot == 1);
    const MwuiAction no_tab = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_SEAT + 2};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &no_tab) == MOTECH_ERR_NOT_FOUND && state->slot == 1);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && state->players_note >= 0);
    TEST_CHECK(Pak_CardRead(1, after) == MOTECH_OK && memcmp(after, before[1], IN_CPAK_BYTES) != 0);
    TEST_CHECK(Pak_CardRead(0, after) == MOTECH_OK && !memcmp(after, before[0], IN_CPAK_BYTES));
    TEST_CHECK(Pak_CardRead(3, after) == MOTECH_OK && !memcmp(after, before[3], IN_CPAK_BYTES));
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
}

/**
 * Every message of the model breaks into short lines at its spaces and loses no word.
 */
static void messages_break_into_lines(void)
{
    static const char *const messages[] = {"ERROR UNRECOGNIZED", "NO PLAYERS FOUND", "THE PLAYER COULD NOT BE LOADED",
                                           "THE PLAYER COULD NOT BE CREATED", "THE PLAYER COULD NOT BE DELETED",
                                           "THE NAME COULD NOT BE SAVED TO THE CARD", "A NAME NEEDS AT LEAST ONE LETTER"};
    PakState *state = Pak_State();
    Pak_Begin();
    state->page = PAK_PAGE_RESULT;
    for (size_t i = 0; i < sizeof messages / sizeof messages[0]; ++i) {
        int focus = 0;
        (void)snprintf(state->message, sizeof state->message, "%s", messages[i]);
        TEST_CHECK(Pak_PageBuild(nullptr, &focus) && focus == PAK_ID_OK && !strcmp(message_shown(), messages[i]));
    }
}

/**
 * Every page is one square in the middle of a wide window: nothing stands outside it, so no corner has a menu of its own, and the
 * cursor runs down one column of the card page from the tabs to BACK and up again.
 */
static void one_square_in_the_middle(void)
{
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    PakState *state = Pak_State();
    put_file("walk.bin", card, sizeof card);
    set_card(1, "walk.bin");
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);
    Pak_BeginTrials(1);
    int count = 0;
    for (int page = PAK_PAGE_COUNT - 1; page >= 0; --page) { /* the card page last */
        int focus = 0;
        float w = 0, h = 0;
        state->page = (PakPage)page;
        state->focus = 0;
        const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
        TEST_CHECK(mwui_measure(root, theme, 4.5f, &w, &h) && w == 1008.0f && h == 1008.0f);
        const MwuiRect pane = {(1920 - w) * 0.5f, (1080 - h) * 0.5f, (1920 + w) * 0.5f, (1080 + h) * 0.5f};
        count = mwui_layout(root, theme, pane, 4.5f, boxes, UI_SCENE_MAX_BOXES);
        TEST_CHECK(count > 0);
        for (int i = 0; i < count; ++i) {
            const MwuiRect r = boxes[i].rect;
            TEST_CHECK(r.x0 >= pane.x0 && r.x1 <= pane.x1 && r.y0 >= pane.y0 && r.y1 <= pane.y1 && r.x1 > r.x0 && r.y1 > r.y0);
        }
    }
    TEST_CHECK(state->focus == PAK_ID_LOAD);
    static const int order[] = {PAK_ID_PLAYER, PAK_ID_SLOT, PAK_ID_LOAD, PAK_ID_RENAME, PAK_ID_DELETE, PAK_ID_IMPORT, PAK_ID_CONTINUE, PAK_ID_BACK};
    for (size_t i = 0; i + 1 < sizeof order / sizeof order[0]; ++i) {
        TEST_CHECK(mwui_focus_step(boxes, count, order[i], MWUI_DIR_DOWN) == order[i + 1]);
        TEST_CHECK(mwui_focus_step(boxes, count, order[i + 1], MWUI_DIR_UP) == order[i]);
    }
}

/**
 * The cursor reaches every letter and every row of the name page from the first one, by the four directions alone.
 */
static void name_page_is_walked(void)
{
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    PakState *state = Pak_State();
    int focus = 0;
    state->page = PAK_PAGE_NAME;
    state->focus = 0;
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
    const int count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 672, 672}, 3.0f, boxes, UI_SCENE_MAX_BOXES);
    TEST_CHECK(focus == PAK_ID_NAME_KEY && count > 0);
    int reached[PAK_NAME_KEYS + 4] = {focus};
    size_t found = 1;
    for (size_t at = 0; at < found; ++at)
        for (int dir = MWUI_DIR_UP; dir <= MWUI_DIR_RIGHT; ++dir) {
            const int next = mwui_focus_step(boxes, count, reached[at], (MwuiDir)dir);
            size_t known = 0;
            while (known < found && reached[known] != next)
                ++known;
            if (known == found && found < sizeof reached / sizeof reached[0])
                reached[found++] = next;
        }
    TEST_CHECK(found == sizeof reached / sizeof reached[0]);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_NAME_KEY, MWUI_DIR_RIGHT) == PAK_ID_NAME_KEY + 1 &&
               mwui_focus_step(boxes, count, PAK_ID_NAME_KEY, MWUI_DIR_DOWN) == PAK_ID_NAME_KEY + 9);
}

static MoTechFs folder_fs;
static const MoTechFs *file_fs;

/** Names one path a folder, over the memory file system, which holds none. */
static MoTechFsKind kind_with_folder(void *self, const char *path)
{
    return !strcmp(path, "folder") ? MOTECH_FS_DIR : file_fs->kind(self, path);
}

/**
 * The boot probe and the pages say the same of every slot: a folder, a file of noise, a card with no id area, one with no index and
 * a file of the wrong size are no Controller Pak on both, and no row but another card and the way out is left.
 */
static void bad_paks_are_refused_alike(void)
{
    static uint8_t noise[IN_CPAK_BYTES], no_id[IN_CPAK_BYTES], no_index[IN_CPAK_BYTES];
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    PakState *state = Pak_State();
    uint32_t next = 1;
    for (size_t i = 0; i < sizeof noise; ++i) {
        next = next * 1664525u + 1013904223u;
        noise[i] = (uint8_t)(next >> 24u);
    }
    memcpy(no_id, card, sizeof no_id);
    memset(no_id, 0, IN_CPAK_PAGE);
    memcpy(no_index, card, sizeof no_index);
    no_index[IN_CPAK_PAGE + 1] ^= 1u;
    no_index[2 * IN_CPAK_PAGE + 1] ^= 1u;
    file_fs = motech_engine_fs(InTest_Engine());
    folder_fs = *file_fs;
    folder_fs.kind = kind_with_folder;
    TEST_CHECK(IN_PakInit(cvars, &folder_fs) == MOTECH_OK);
    const struct {
        const char *path;
        const uint8_t *bytes;
        size_t size;
        PakBootResult boot;
    } slots[] = {{"walk.bin", card, sizeof card, PAK_BOOT_READY},         {"", nullptr, 0, PAK_BOOT_ABSENT},
                 {"folder", nullptr, 0, PAK_BOOT_UNUSABLE},               {"walk.bin", noise, sizeof noise, PAK_BOOT_UNUSABLE},
                 {"walk.bin", no_id, sizeof no_id, PAK_BOOT_UNUSABLE},    {"walk.bin", no_index, sizeof no_index, PAK_BOOT_UNUSABLE},
                 {"walk.bin", card, sizeof card - 1, PAK_BOOT_UNUSABLE}};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        if (slots[i].bytes)
            put_file(slots[i].path, slots[i].bytes, slots[i].size);
        set_card(1, slots[i].path);
        const bool ready = slots[i].boot == PAK_BOOT_READY;
        TEST_CHECK(IN_PakReload(1) == (ready ? MOTECH_OK : MOTECH_ERR_NOT_FOUND));
        TEST_CHECK(PakBoot_Look(1) == slots[i].boot);
        Pak_BeginTrials(1);
        TEST_CHECK(state->present == (slots[i].boot != PAK_BOOT_ABSENT) && state->unusable == (slots[i].boot == PAK_BOOT_UNUSABLE));
        TEST_CHECK(Pak_Can(PAK_ID_SLOT) == ready && Pak_Can(PAK_ID_LOAD) == ready && Pak_Can(PAK_ID_IMPORT));
        if (slots[i].boot == PAK_BOOT_UNUSABLE)
            TEST_CHECK(says("pak.status", "PAK 2 CANNOT BE USED") && says("pak.wrong.1", "CANNOT BE USED") && Pak_SeatOffered(1));
    }
    TEST_CHECK(PakBoot_Look(-1) == PAK_BOOT_ABSENT && PakBoot_Look(PAK_BOOT_PORTS) == PAK_BOOT_ABSENT);
    set_card(1, "");
    TEST_CHECK(IN_PakInit(cvars, file_fs) == MOTECH_OK);
}

/**
 * The loaded player alone has its box ticked, while its card holds it.
 */
static void loaded_player_is_marked(void)
{
    PakState *state = Pak_State();
    Pak_BeginTrials(0);
    state->slot = 2;
    (void)snprintf(state->profile_names[1], sizeof state->profile_names[1], "BETA");
    TEST_CHECK(!Pak_Ticked(0) && !Pak_Ticked(1) && !Pak_Ticked(2));
    Pak_Tick(1);
    TEST_CHECK(!Pak_Ticked(0) && Pak_Ticked(1) && !Pak_Ticked(2));
    state->slot = 3;
    TEST_CHECK(!Pak_Ticked(1));
    state->slot = 2;
    (void)snprintf(state->profile_names[1], sizeof state->profile_names[1], "GAMMA");
    TEST_CHECK(!Pak_Ticked(1));
}

/**
 * Runs the pak tests in order.
 * @return Zero when every check held.
 */
int main(void)
{
    ui_test_pack_load();
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT);
    build_card();
    build_container();
    dexdrive_is_byte_exact();
    players_note_is_found();
    players_edit_through_the_checksum();
    Pak_Begin();
    TEST_CHECK(PAK_PAGE_COUNT == 4 && every_page_builds() == PAK_PAGE_COUNT);
    every_page_fits_odd_windows();
    TEST_CHECK(Pak_PageText(nullptr, "pak.notes") == nullptr && Pak_PageText(nullptr, "pak.dexdrive") == nullptr &&
               Pak_PageText(nullptr, "pak.erase") == nullptr && Pak_PageText(nullptr, "pak.note.0") == nullptr &&
               Pak_PageText(nullptr, "pak.dex.save") == nullptr && Pak_PageText(nullptr, "pak.free") == nullptr);
    clicks_walk_the_pages();
    trials_continue_to_character_select();
    trials_load_a_saved_player();
    player_saves_to_its_card();
    created_player_is_a_new_player();
    import_player_outcomes();
    rows_of_a_player();
    broken_and_full_cards();
    four_slots_are_independent();
    messages_break_into_lines();
    one_square_in_the_middle();
    name_page_is_walked();
    bad_paks_are_refused_alike();
    loaded_player_is_marked();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak pages passed\n");
    return 0;
}
