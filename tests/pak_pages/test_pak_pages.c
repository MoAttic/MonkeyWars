/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: the
 * DexDrive container loads and saves byte for byte, notes list and erase, the player names edit through the card
 * checksum, every one of the nine pages solves into a tree with a focusable row, and a click on a row of each page
 * reaches G_MenuPakAction and moves the pages.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/MENU_SEAM.H"
#include "in_cpak.h"
#include "in_life.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/mwui_menu.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

enum { PLAYER_NOTE_FIRST_PAGE = 5, PROFILE_BYTES = 400 };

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
    snprintf(name, sizeof name, "in_pak%d", player + 1);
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
        memcpy(card + (PLAYER_NOTE_FIRST_PAGE + page) * IN_CPAK_PAGE, packet + done, take);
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
    memcpy(container, IN_CPAK_DEX_MAGIC, IN_CPAK_DEX_MAGIC_BYTES);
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
    put_file("dex.n64", container, sizeof container);
    set_card(0, "dex.n64");
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK && !memcmp(image, card, IN_CPAK_BYTES));
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    const uint8_t *file = InTest_File("dex.n64", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, sizeof container));
    image[0x1234] ^= 0xFF;
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    file = InTest_File("dex.n64", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER) &&
               file[IN_CPAK_DEX_HEADER + 0x1234] == (uint8_t)(card[0x1234] ^ 0xFF));
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK && Pak_CardRead(0, again) == MOTECH_OK && !memcmp(again, image, IN_CPAK_BYTES));
    image[0x1234] ^= 0xFF;
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
    file = InTest_File("dex.n64", &size);
    TEST_CHECK(file && !memcmp(file, container, sizeof container));
    TEST_CHECK(Pak_CardRead(3, image) == MOTECH_ERR_NOT_FOUND && Pak_CardRead(9, image) == MOTECH_ERR_INVALID);
}

/**
 * The notes list, the player note is found, a note erases and its pages come back.
 */
static void notes_list_and_erase(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    PakNote notes[PAK_NOTES];
    uint32_t free_before = 0;
    uint32_t free_after = 0;
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_NotesScan(image, notes, &free_before) == MOTECH_OK);
    TEST_CHECK(notes[0].used && notes[0].pages == PAK_PLAYER_NOTE_PAGES && !strcmp(notes[0].name, "RAGE WARS") &&
               notes[0].game_code == 0x4E525745u && notes[0].company == 0x3531);
    TEST_CHECK(notes[1].used && notes[1].pages == 1 && !strcmp(notes[1].name, "A") && !notes[2].used);
    TEST_CHECK(Pak_PlayersFind(notes) == 0);
    TEST_CHECK(Pak_NoteErase(image, 2) == MOTECH_ERR_NOT_FOUND && Pak_NoteErase(image, 16) == MOTECH_ERR_INVALID);
    TEST_CHECK(Pak_NoteErase(image, 0) == MOTECH_OK);
    TEST_CHECK(Pak_NotesScan(image, notes, &free_after) == MOTECH_OK && !notes[0].used && notes[1].used);
    TEST_CHECK(free_after == free_before + PAK_PLAYER_NOTE_PAGES);
    TEST_CHECK(Pak_PlayersFind(notes) == MOTECH_ERR_NOT_FOUND);
    image[0x100 + 21 * 2 + 1] = 2;
    memcpy(image + 0x320 + 6, "\0\x15", 2);
    TEST_CHECK(Pak_NotesScan(image, notes, nullptr) == MOTECH_ERR_CONTRACT);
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
    TEST_CHECK(Pak_NameText(packet + 2 * PROFILE_BYTES, text) && text[0] == 0);
    memset(packet + 2 * PROFILE_BYTES, 0, PAK_NAME_CHARS);
    memcpy(packet + 2 * PROFILE_BYTES, "BOB 7", 5);
    TEST_CHECK(Pak_PlayersWrite(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK && Pak_NameText(packet + 2 * PROFILE_BYTES, text) &&
               !strcmp(text, "BOB 7"));
    packet[0] = 0x01;
    TEST_CHECK(Pak_NameText(packet, text) == false);
    image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] ^= 0x40;
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_ERR_CONTRACT);
    char name[PAK_NAME_BYTES] = "A       ";
    Pak_NameStep(name, 0, 1);
    TEST_CHECK(name[0] == 'B');
    Pak_NameStep(name, 0, -2);
    TEST_CHECK(name[0] == ' ');
    Pak_NameStep(name, 0, -1);
    TEST_CHECK(name[0] == '9');
    Pak_NameStep(name, 0, 1);
    TEST_CHECK(name[0] == ' ');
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
        state->note = 0;
        snprintf(state->message, sizeof state->message, "A MESSAGE");
        const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
        TEST_CHECK(root && root->child_count > 0 && focus != 0);
        const int count = mwui_layout(root, theme, (MwuiRect){0, 0, 1280, 960}, 3.0f, boxes, UI_SCENE_MAX_BOXES);
        TEST_CHECK(count > 0);
        int focusable = 0;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            TEST_CHECK(!node->text_key || Pak_PageText(nullptr, node->text_key));
            TEST_CHECK(!node->value_key || Pak_PageText(nullptr, node->value_key));
            /* Only the two questions keep a "title" key: no page carries an invented header. */
            TEST_CHECK(!node->text_key || strncmp(node->text_key, "pak.title.", 10) != 0 ||
                       !strcmp(node->text_key, "pak.title.name") || !strcmp(node->text_key, "pak.title.erase"));
            focusable += boxes[i].focusable;
        }
        TEST_CHECK(focusable > 0 && mwui_focus_first(boxes, count) != 0);
        ++built;
    }
    TEST_CHECK(Pak_PageText(nullptr, "pak.no.such.key") == nullptr);
    return built;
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
 * Clicks through the pages: slot, DexDrive save, name edit, notes, erase and back out.
 */
static void clicks_walk_the_pages(void)
{
    size_t size = 0;
    put_file("walk.n64", container, sizeof container);
    set_card(1, "walk.n64");
    UI_ScreensPak();
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    PakState *state = Pak_State();
    TEST_CHECK(click(PAK_ID_SLOT + 2) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) == PAK_OWNER_DIALOG);
    TEST_CHECK(Pak_Back() == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) != PAK_OWNER_DIALOG);
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && state->page == PAK_PAGE_PROFILES && state->profile_ok);
    TEST_CHECK(!strcmp(state->profile_names[0], "ALPHA") && state->free_pages == IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE - 8);
    TEST_CHECK(click(PAK_ID_DEXDRIVE) == MOTECH_OK && state->page == PAK_PAGE_DEXDRIVE);
    TEST_CHECK(click(PAK_ID_DEX_SAVE) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    const uint8_t *file = InTest_File("walk.n64", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, sizeof container));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(click(PAK_ID_DEXDRIVE) == MOTECH_OK && click(PAK_ID_DEX_LOAD) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES && state->profile_ok);
    TEST_CHECK(click(PAK_ID_PROFILE + 1) == MOTECH_OK && state->page == PAK_PAGE_NAME && !strncmp(state->name, "BETA", 4));
    TEST_CHECK(click(PAK_ID_NAME_LETTER) == MOTECH_OK && state->name[0] == 'C');
    TEST_CHECK(click(PAK_ID_NAME_NEXT) == MOTECH_OK && state->cursor == 1);
    TEST_CHECK(click(PAK_ID_NAME_DELETE) == MOTECH_OK && state->name[1] == ' ');
    TEST_CHECK(click(PAK_ID_NAME_OK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(!strcmp(state->profile_names[1], "C TA"));
    TEST_CHECK(click(PAK_ID_NOTES) == MOTECH_OK && state->page == PAK_PAGE_NOTES);
    TEST_CHECK(click(PAK_ID_NOTE + 1) == MOTECH_OK && state->page == PAK_PAGE_NOTE && state->note == 1);
    TEST_CHECK(click(PAK_ID_NOTE_ERASE) == MOTECH_OK && state->page == PAK_PAGE_ERASE);
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && state->page == PAK_PAGE_NOTE);
    TEST_CHECK(click(PAK_ID_NOTE_ERASE) == MOTECH_OK && click(PAK_ID_YES) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(!state->notes[1].used && state->notes[0].used);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOTES);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->finished && UI_ScreenTop(UI_LAYER_MENU) != PAK_OWNER_PAGES);
    const MwuiAction none = {.kind = MWUI_ACT_ACTIVATE, .id = 999};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &none) == MOTECH_ERR_NOT_FOUND && G_MenuPakAction(7, &none) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, nullptr) == MOTECH_ERR_INVALID);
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
    snprintf(label, label_cap, "%s", picked_file);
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
 * Import Player on a seat with no players: a cancel, a pak with players, an unrecognized file and an empty pak.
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
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    PakState *state = Pak_State();

    /* The seat shows No Players Detected over a stack of Create Player and Import Player, with no pak file name. */
    TEST_CHECK(click(PAK_ID_SLOT + 3) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.noplayers"), "NO PLAYERS DETECTED"));
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.create"), "CREATE PLAYER"));
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.import"), "IMPORT PLAYER"));

    /* A cancelled picker leaves the page as it was. */
    picked_file = nullptr;
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS && !IN_PakPresent(3));

    /* A file that is not a Controller Pak says ERROR UNRECOGNIZED and the seat stays empty. */
    picked_file = "junk.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    snprintf(text, sizeof text, "%s", Pak_PageText(nullptr, "pak.message"));
    TEST_CHECK(!strcmp(text, "ERROR UNRECOGNIZED") && !IN_PakPresent(3));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);

    /* A valid pak with zero players says NO PLAYERS FOUND. */
    picked_file = "empty.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT && IN_PakPresent(3));
    snprintf(text, sizeof text, "%s", Pak_PageText(nullptr, "pak.message"));
    TEST_CHECK(!strcmp(text, "NO PLAYERS FOUND") && state->players == 0);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);

    /* Create Player on that valid pak writes a player note and lists the profiles. */
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_PROFILES && state->profile_ok);
    TEST_CHECK(state->players_note >= 0 && state->players == 0);
    TEST_CHECK(click(PAK_ID_PROFILE) == MOTECH_OK && state->page == PAK_PAGE_NAME);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_SLOTS);

    /* A pak with players lists them straight away. */
    seat_empty(3);
    TEST_CHECK(click(PAK_ID_SLOT + 3) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);
    picked_file = "found.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(state->slot == 3 && state->players == 2 && !strcmp(state->profile_names[0], "ALPHA") &&
               !strcmp(state->profile_names[1], "BETA"));
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) != PAK_OWNER_DIALOG);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
    Pak_ImportSet(nullptr);
}

/**
 * Runs the pak tests in order.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT);
    build_card();
    build_container();
    dexdrive_is_byte_exact();
    notes_list_and_erase();
    players_edit_through_the_checksum();
    Pak_Begin();
    TEST_CHECK(every_page_builds() == PAK_PAGE_COUNT);
    clicks_walk_the_pages();
    import_player_outcomes();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak pages passed\n");
    return 0;
}
