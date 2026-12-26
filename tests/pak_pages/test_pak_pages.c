/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: the card
 * loads and saves byte for byte, the player note is found, the player names edit through the card checksum, every one of
 * the five pages solves into a tree with a focusable row and no note, card file or file name text, the four slots keep
 * their own cards, and a click on a row of each page reaches G_MenuPakAction and moves the pages.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/MENU_SEAM.H"
#include "in_cpak.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_seat.h"
#include "motech/engine.h"
#include "motech/prompt.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/archive_art.h"
#include "ui/mwui_menu.h"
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
        TEST_CHECK(root && root->child_count > 0 && focus != 0);
        const int count = mwui_layout(root, theme, (MwuiRect){0, 0, 1280, 960}, 3.0f, boxes, UI_SCENE_MAX_BOXES);
        TEST_CHECK(count > 0);
        int focusable = 0;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            if (node->kind == MWUI_IMAGE)
                continue; /* the key of a picture is its archive record, not words */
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
 * Every page solves in odd window shapes at the scale of a cartridge page, with each focusable row inside the window.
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
            TEST_CHECK(root && root->kind == MWUI_PAGE);
            const int count = mwui_layout(root, theme, (MwuiRect){0, 0, width, height}, 3 * fit / theme->design_h, boxes,
                                          UI_SCENE_MAX_BOXES);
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
    const char *const lines[] = {"pak.line.0", "pak.line.1", "pak.line.2", "pak.line.3", "pak.line.4"};
    text[0] = 0;
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        const char *line = Pak_PageText(nullptr, lines[i]);
        TEST_CHECK(line && strlen(line) <= 16);
        if (line[0] == 0)
            break;
        const size_t used = strlen(text);
        (void)snprintf(text + used, sizeof text - used, "%s%s", used ? " " : "", line);
    }
    return text;
}

/**
 * Clicks through the pages: slot, profile, name edit, the refused ids of the removed rows and back out.
 */
static void clicks_walk_the_pages(void)
{
    size_t size = 0;
    put_file("walk.bin", container, sizeof container);
    set_card(1, "walk.bin");
    UI_ScreensPak();
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    PakState *state = Pak_State();
    TEST_CHECK(click(PAK_ID_SLOT + 2) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) == PAK_OWNER_DIALOG);
    TEST_CHECK(Pak_Back() == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_NOTICE) != PAK_OWNER_DIALOG);
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && state->page == PAK_PAGE_PROFILES && state->profile_ok);
    TEST_CHECK(!strcmp(state->profile_names[0], "ALPHA") && state->players == 2);
    TEST_CHECK(click(PAK_ID_PROFILE + 1) == MOTECH_OK && state->page == PAK_PAGE_NAME && !strncmp(state->name, "BETA", 4));
    TEST_CHECK(click(PAK_ID_NAME_LETTER) == MOTECH_OK && state->name[0] == 'C');
    TEST_CHECK(click(PAK_ID_NAME_NEXT) == MOTECH_OK && state->cursor == 1);
    TEST_CHECK(click(PAK_ID_NAME_DELETE) == MOTECH_OK && state->name[1] == ' ');
    TEST_CHECK(click(PAK_ID_NAME_OK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(!strcmp(state->profile_names[1], "C TA"));
    const uint8_t *file = InTest_File("walk.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER));
    /* No note, erase or card file action survives: the ids of the removed rows are refused. */
    static const int removed[] = {20, 40, 60, 75, 80, 81, 82, 90, 91};
    for (size_t i = 0; i < sizeof removed / sizeof removed[0]; ++i) {
        const MwuiAction old = {.kind = MWUI_ACT_ACTIVATE, .id = removed[i]};
        TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &old) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_PROFILES);
    }
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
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
 * A one player trial opens the slot list with a Continue row that leads on to character select. Any other visit has no such
 * row and refuses its id, and a refused character select leaves the slot list up.
 */
static void trials_continue_to_character_select(void)
{
    const MwuiAction go = {.kind = MWUI_ACT_ACTIVATE, .id = PAK_ID_CONTINUE};
    PakState *state = Pak_State();
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &go) == MOTECH_ERR_NOT_FOUND && selections == 0);
    TEST_CHECK(UI_ScreenClose(PAK_OWNER_PAGES) == MOTECH_OK);

    Pak_BeginTrials();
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
 * A one player trial loads the player chosen on the profile list into the first seat with everything the card holds, and asks
 * for a new game or to continue. An empty profile still opens the name entry, a card pulled in between is reported, and outside a
 * trial the list still edits names.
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

    Pak_BeginTrials();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    player->player = -1;
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(click(PAK_ID_PROFILE + 2) == MOTECH_OK && state->page == PAK_PAGE_NAME && selections == 0);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);

    /* The new game page is not registered yet, so it refuses and the profile list stays up. */
    TEST_CHECK(click(PAK_ID_PROFILE + 1) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_PROFILES);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES && state->trials);
    UI_ScreensTitle();
    TEST_CHECK(click(PAK_ID_PROFILE + 1) == MOTECH_OK && selections == 0 && !state->trials);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME && UI_ScreenClose(TITLE_OWNER_NEW_GAME) == MOTECH_OK);
    TEST_CHECK(!memcmp(player->name, "BETA", 5) && player->owner == 1 && player->player == 1 && player->fresh == 0);
    TEST_CHECK(player->levelFlags[0][0] == 5 && player->progress == 1234 && player->wins == 7);

    /* The card goes away while its players are listed. */
    Pak_BeginTrials();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(click(PAK_ID_PROFILE) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_RESULT && selections == 0);
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "THE PLAYER COULD NOT BE LOADED") && !memcmp(player->name, "BETA", 5));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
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
 * A player made by Create Player holds what a new player of the cartridge holds, so it can choose a character.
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
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_PROFILES);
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
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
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
 * Counts the pictures of a page with an archive record.
 * @param node Root of the tree.
 * @param key Archive record.
 * @return The count.
 */
static int pictures(const MwuiNode *node, const char *key)
{
    int count = node->kind == MWUI_IMAGE && node->text_key && !strcmp(node->text_key, key);
    for (int i = 0; i < node->child_count; ++i)
        count += pictures(&node->children[i], key);
    return count;
}

/** The slot page shows the button of the pak once for each seat with no pak in it, and never for a seat that has one. */
static void empty_seats_show_the_button(void)
{
    int empty = 0, focus = 0;
    seat_empty(3);
    for (int slot = 0; slot < PAK_SLOTS; ++slot)
        empty += !IN_PakPresent(slot);
    Pak_BeginTrials();
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
    TEST_CHECK(empty > 0 && root && pictures(root, UI_ART_PAK_BUTTON) == empty);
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
    TEST_CHECK(!strcasecmp(Pak_PageText(nullptr, "pak.none.0"), "NO RAGE WARS"));
    TEST_CHECK(!strcasecmp(Pak_PageText(nullptr, "pak.none.1"), "PLAYERS"));
    TEST_CHECK(!strcasecmp(Pak_PageText(nullptr, "pak.none.2"), "DETECTED."));
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.create"), "CREATE PLAYER"));
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.import"), "IMPORT PLAYER"));

    /* A cancelled picker leaves the page as it was. */
    picked_file = nullptr;
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS && !IN_PakPresent(3));

    /* A file that is not a Controller Pak says ERROR UNRECOGNIZED and the seat stays empty. */
    picked_file = "junk.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT);
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "ERROR UNRECOGNIZED") && !IN_PakPresent(3));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);

    /* A valid pak with zero players says NO PLAYERS FOUND. */
    picked_file = "empty.mpk";
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_RESULT && IN_PakPresent(3));
    (void)snprintf(text, sizeof text, "%s", message_shown());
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
 * Each of the four slots keeps its own Controller Pak: Create Player on one slot never touches another, and a slot with
 * no pak names itself so and refuses Create Player.
 */
static void four_slots_are_independent(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    static uint8_t before[PAK_SLOTS][IN_CPAK_BYTES];
    static uint8_t after[IN_CPAK_BYTES];
    char path[16];
    char text[96];
    IN_CpakFormat(blank);
    for (int slot = 0; slot < PAK_SLOTS; ++slot) {
        (void)snprintf(path, sizeof path, "slot%d.mpk", slot);
        if (slot != 2) /* the test file system holds eight files */
            put_file(path, blank, sizeof blank);
        set_card(slot, slot == 2 ? "" : path);
        (void)IN_PakReload(slot);
    }
    Pak_ImportSet(fake_picker);
    Pak_Begin();
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
    PakState *state = Pak_State();
    for (int slot = 0; slot < PAK_SLOTS; ++slot) {
        (void)snprintf(text, sizeof text, "%s", Pak_PageText(nullptr, slot == 0 ? "pak.slot.0" : slot == 1 ? "pak.slot.1" : slot == 2 ? "pak.slot.2" : "pak.slot.3"));
        TEST_CHECK(text_is_clean(text) && strstr(text, slot == 2 ? "NO PAK" : "PAK READY"));
        TEST_CHECK(Pak_CardRead(slot, before[slot]) == (slot == 2 ? MOTECH_ERR_NOT_FOUND : MOTECH_OK));
    }
    /* Create Player on slot 1 only. */
    TEST_CHECK(click(PAK_ID_SLOT + 1) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS && state->slot == 1);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_PROFILES && state->slot == 1 && state->players_note >= 0);
    TEST_CHECK(Pak_CardRead(1, after) == MOTECH_OK && memcmp(after, before[1], IN_CPAK_BYTES) != 0);
    TEST_CHECK(Pak_CardRead(0, after) == MOTECH_OK && !memcmp(after, before[0], IN_CPAK_BYTES));
    TEST_CHECK(Pak_CardRead(3, after) == MOTECH_OK && !memcmp(after, before[3], IN_CPAK_BYTES));
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
    /* The slot with no pak refuses Create Player and says so. */
    TEST_CHECK(click(PAK_ID_SLOT + 2) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS && !state->present);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_RESULT);
    (void)snprintf(text, sizeof text, "%s", message_shown());
    TEST_CHECK(!strcmp(text, "NO CONTROLLER PAK IN THIS SLOT"));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOPLAYERS);
    /* Slot 3 gets its own player too, and slot 1 keeps the one it made. */
    TEST_CHECK(Pak_Back() == MOTECH_OK && state->page == PAK_PAGE_SLOTS);
    TEST_CHECK(click(PAK_ID_SLOT + 3) == MOTECH_OK && click(PAK_ID_CREATE) == MOTECH_OK);
    TEST_CHECK(state->slot == 3 && state->page == PAK_PAGE_PROFILES && state->players_note >= 0);
    TEST_CHECK(Pak_Load(1) == MOTECH_OK && state->players_note >= 0 && state->profile_ok);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && click(PAK_ID_BACK) == MOTECH_OK && state->finished);
    Pak_ImportSet(nullptr);
}

/**
 * Tests whether a tree holds a node with a text key.
 * @param node The tree.
 * @param key The key.
 * @return True when it does.
 */
static bool has_key(const MwuiNode *node, const char *key)
{
    if (node->text_key && !strcmp(node->text_key, key))
        return true;
    for (int i = 0; i < node->child_count; ++i)
        if (has_key(&node->children[i], key))
            return true;
    return false;
}

/**
 * Every message of the model breaks into short lines at its spaces and loses no word.
 */
static void messages_break_into_lines(void)
{
    static const char *const messages[] = {"ERROR UNRECOGNIZED", "NO PLAYERS FOUND", "THE CARD HAS NO ROOM FOR A PLAYER",
                                           "THE CONTROLLER PAK COULD NOT BE READ", "THE PLAYER COULD NOT BE LOADED",
                                           "THE PLAYER COULD NOT BE CREATED", "THE PLAYERS OF THIS CARD CANNOT BE READ",
                                           "THE NAME COULD NOT BE SAVED TO THE CARD", "NO CONTROLLER PAK IN THIS SLOT",
                                           "A NAME NEEDS AT LEAST ONE LETTER"};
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
 * Finds the box of a node with an id, or of a picture with a key.
 * @param boxes The solved boxes.
 * @param count How many there are.
 * @param id The id, 0 to look for the key.
 * @param key The key.
 * @return The box.
 */
static const MwuiBox *box_of(const MwuiBox *boxes, int count, int id, const char *key)
{
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        if (id ? node->id == id && boxes[i].focusable : node->text_key && !strcmp(node->text_key, key))
            return &boxes[i];
    }
    TEST_CHECK(!"the box is on the page");
    return nullptr;
}

/**
 * The pages wear the steel band of the cartridge with each player in its own quarter, the band reaches both sides of a wide
 * window, and the cursor runs from the first player to the last row.
 */
static void pages_wear_the_steel_band(void)
{
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int focus = 0;
    Pak_BeginTrials();
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
    const int count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1920, 1080}, 4.0f, boxes, UI_SCENE_MAX_BOXES);
    TEST_CHECK(count > 0 && focus == PAK_ID_SLOT);
    const MwuiRect band = box_of(boxes, count, 0, "0005")->rect;
    float left = 1920, right = 0;
    for (int i = 0; i < count; ++i) {
        const char *key = boxes[i].node->text_key;
        if (!key || (strcmp(key, "0004") != 0 && strcmp(key, "0005") != 0))
            continue;
        left = boxes[i].rect.x0 < left ? boxes[i].rect.x0 : left;
        right = boxes[i].rect.x1 > right ? boxes[i].rect.x1 : right;
        TEST_CHECK(boxes[i].rect.y0 == band.y0 && boxes[i].rect.y1 == band.y1);
    }
    TEST_CHECK(left <= 0 && right >= 1920);
    for (int slot = 0; slot < PAK_SLOTS; ++slot) {
        const MwuiRect row = box_of(boxes, count, PAK_ID_SLOT + slot, nullptr)->rect;
        TEST_CHECK((slot % 2 == 0) == (row.x1 < 960) && (slot < 2) == (row.y1 < 540));
    }
    static const int order[] = {PAK_ID_SLOT, PAK_ID_SLOT + 1, PAK_ID_SLOT + 2, PAK_ID_SLOT + 3, PAK_ID_CONTINUE, PAK_ID_BACK};
    for (size_t i = 0; i + 1 < sizeof order / sizeof order[0]; ++i) {
        TEST_CHECK(mwui_focus_step(boxes, count, order[i], MWUI_DIR_DOWN) == order[i + 1]);
        TEST_CHECK(mwui_focus_step(boxes, count, order[i + 1], MWUI_DIR_UP) == order[i]);
    }
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_SLOT + 2, MWUI_DIR_RIGHT) == PAK_ID_SLOT + 3);
}

/**
 * The profile list has a tick box for each profile, and the box of the loaded player alone is ticked while its card holds it.
 */
static void loaded_player_is_ticked(void)
{
    PakState *state = Pak_State();
    Pak_Begin();
    state->slot = 2;
    (void)snprintf(state->profile_names[1], sizeof state->profile_names[1], "BETA");
    TEST_CHECK(!Pak_Ticked(0) && !Pak_Ticked(1) && !Pak_Ticked(2));
    Pak_Tick(1);
    TEST_CHECK(!Pak_Ticked(0) && Pak_Ticked(1) && !Pak_Ticked(2));
    TEST_CHECK(!strcasecmp(Pak_PageText(nullptr, "pak.profile.0"), "<EMPTY>"));
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.profile.1"), "BETA"));
    state->slot = 3;
    TEST_CHECK(!Pak_Ticked(1));
    state->slot = 2;
    (void)snprintf(state->profile_names[1], sizeof state->profile_names[1], "GAMMA");
    TEST_CHECK(!Pak_Ticked(1));
}

/**
 * The result page shows the keycap of the input Player 1 confirms with, read again at every draw: a keyboard rebind and a
 * pad of another family each change the line with no rebuild.
 */
static void result_page_names_the_confirm_input(void)
{
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK && IN_Config() != nullptr);
    PakState *state = Pak_State();
    state->page = PAK_PAGE_RESULT;
    (void)snprintf(state->message, sizeof state->message, "NO PLAYERS FOUND");
    int focus = 0;
    const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
    TEST_CHECK(root && has_key(root, "pak.prompt") && has_key(root, "pak.line.0"));
    motech_config_unbind_all(IN_Config());
    TEST_CHECK(IN_KeymapAssignMenu(IN_Config(), "f5", IN_MENU_CONFIRM) == MOTECH_OK);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.prompt"),
                       "PRESS THE " MWUI_CAP_MARK "cap/kb_f5" MWUI_CAP_MARK " KEY TO CONTINUE"));
    motech_config_unbind_all(IN_Config());
    TEST_CHECK(IN_KeymapAssignMenu(IN_Config(), "space", IN_MENU_CONFIRM) == MOTECH_OK);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.prompt"),
                       "PRESS THE " MWUI_CAP_MARK "cap/kb_space" MWUI_CAP_MARK " KEY TO CONTINUE"));
    TEST_CHECK(IN_SeatFamilySet(0, MOTECH_PROMPT_PLAYSTATION) == MOTECH_OK);
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.prompt"),
                       "PRESS THE " MWUI_CAP_MARK "cap/ps_cross" MWUI_CAP_MARK " BUTTON TO CONTINUE"));
    IN_SeatUnbind(0);
    motech_config_unbind_all(IN_Config());
    TEST_CHECK(!strcmp(Pak_PageText(nullptr, "pak.prompt"), "NO KEY BOUND TO CONFIRM"));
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
    TEST_CHECK(PAK_PAGE_COUNT == 5 && every_page_builds() == PAK_PAGE_COUNT);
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
    empty_seats_show_the_button();
    four_slots_are_independent();
    messages_break_into_lines();
    pages_wear_the_steel_band();
    loaded_player_is_ticked();
    result_page_names_the_confirm_input();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak pages passed\n");
    return 0;
}
