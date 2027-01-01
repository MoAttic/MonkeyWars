/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Player Select on the real Input plugin and a MoTech engine over an in memory file system: a card loads and saves byte
 * for byte, one pak holds sixteen players in four notes, one to eight players pick one after another from the one list, nobody else
 * moves its cursor, back leads to the player before, a player taken from a shared pak is greyed for those after, CONTINUE waits for
 * everyone, a match goes on to its map page, each player saves to the own place and a guest to none, and the boot probe says the same
 * of a slot with no usable card.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/HONORS_PLAYER.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "in_cpak.h"
#include "in_life.h"
#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "in_pak.h"
#include "in_pak_shelf.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/archive_art.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/name_entry.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/player_select.h"
#include "ui/screens/select_state.h"
#include "ui/screens/steel_square.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/tests/wheel_fonts.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

enum { PLAYER_NOTE_FIRST_PAGE = 5, PROFILE_BYTES = 400 };

/* The profiles of the game, which a trial loads the chosen player into. */
struct Profile g_localPlayerProfiles[IN_PLAYERS];
Shared_Game g_gameSettings;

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
    Com_Text(name, sizeof name, "in_pak%d", player + 1);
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
    for (int i = 0; i < PAK_NOTE_PLAYERS; ++i)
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

/** Takes a C string as a logical string. */
static MoTechUtf8 utf8(const char *text)
{
    MoTechUtf8 view = {};
    TEST_CHECK(motech_utf8_view(text, strlen(text), &view) == MOTECH_OK);
    return view;
}

/**
 * A profile name changes through the packet and the card checksum, and a damaged packet is refused.
 */
static void players_edit_through_the_checksum(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    char text[COM_PAKNAME_TEXT];
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(Com_PakNameDecode(packet, text) == MOTECH_OK && !strcmp(text, "ALPHA"));
    TEST_CHECK(Com_PakNameDecode(packet + PROFILE_BYTES, text) == MOTECH_OK && !strcmp(text, "BETA"));
    TEST_CHECK(Com_PakNameDecode(packet + (size_t)2 * PROFILE_BYTES, text) == MOTECH_OK && text[0] == 0);
    memset(packet + (size_t)2 * PROFILE_BYTES, 0, COM_PAKNAME_BYTES);
    static const uint8_t bob7[5] = {'B', 'O', 'B', ' ', '7'};
    memcpy(packet + (size_t)2 * PROFILE_BYTES, bob7, sizeof bob7);
    TEST_CHECK(Pak_PlayersWrite(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_OK && Com_PakNameDecode(packet + (size_t)2 * PROFILE_BYTES, text) == MOTECH_OK &&
               !strcmp(text, "BOB 7"));
    packet[0] = 0x01;
    TEST_CHECK(Com_PakNameDecode(packet, text) == MOTECH_ERR_FORMAT);
    image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] =
        (uint8_t)((unsigned)image[PLAYER_NOTE_FIRST_PAGE * IN_CPAK_PAGE + 3] ^ 0x40u);
    TEST_CHECK(Pak_PlayersRead(image, 0, packet) == MOTECH_ERR_CONTRACT);
}

/** Tells whether two pixel positions are within a pixel. */
static bool near_px(float a, float b)
{
    return a - b <= 1.0f && b - a <= 1.0f;
}

/** The window the page is solved in, and the design scale of a page at that size. */
static const MwuiRect window_1080 = {0.0f, 0.0f, 1920.0f, 1080.0f};
#define SCALE_1080 4.5f

static MwuiBox boxes[UI_SCENE_MAX_BOXES];

/**
 * Builds and solves the page in a 1920 by 1080 window.
 * @return The box count.
 */
static int solve(void)
{
    int focus = 0;
    const MwuiNode *root = PlayerSelect_Build(nullptr, &focus);
    TEST_CHECK(root && root->kind == MWUI_PAGE && root->square && root->chrome);
    const int count = mwui_layout(root, mwui_theme_shared(), window_1080, SCALE_1080, boxes, UI_SCENE_MAX_BOXES);
    TEST_CHECK(count > 0);
    return count;
}

/**
 * Counts the lines of the page that read these words.
 * @param words The words.
 * @return How many nodes hold them.
 */
static int shows(const char *words)
{
    const int count = solve();
    int found = 0;
    for (int i = 0; i < count; ++i) {
        const char *key = boxes[i].node->kind == MWUI_IMAGE ? nullptr : boxes[i].node->text_key;
        found += key && key[0] == MWUI_LITERAL_PREFIX && !strcmp(key + 1, words);
    }
    return found;
}

/** Counts the slots of the players on the page. */
static int slots(void)
{
    const int count = solve();
    int found = 0;
    for (int i = 0; i < count; ++i)
        found += boxes[i].node->kind == MWUI_IMAGE && !strcmp(boxes[i].node->text_key, UI_ART_FIGURE);
    return found;
}

/** Counts the slots in the colours of a kind. */
static int slots_like(const SteelSlot *slot)
{
    const int count = solve();
    int found = 0;
    for (int i = 0; i < count; ++i)
        found += boxes[i].node->kind == MWUI_FILL && !boxes[i].node->fade_down && boxes[i].node->rgb == slot->ground;
    return found;
}

/** Counts the arrows of a list that point up or down. */
static int arrows(bool up)
{
    const int count = solve();
    int found = 0;
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        found += node->kind == MWUI_IMAGE && !strcmp(node->text_key, UI_ART_ARROWS_UPRIGHT) && (node->part.y == 0.0f) == up;
    }
    return found;
}

/** Finds the box of the one line in the list that reads these words. Names under slots are capped, the rows of a list are not. */
static MwuiRect row_line(const char *words)
{
    const int count = solve();
    MwuiRect found = {0};
    int lines = 0;
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        if (node->kind == MWUI_LABEL && node->text_key && !node->tall_as && !strcmp(node->text_key + 1, words)) {
            found = boxes[i].rect;
            ++lines;
        }
    }
    TEST_CHECK(lines == 1);
    return found;
}

/**
 * Sends one action of a controller to a row of the player whose turn it is.
 * @return The status of the game.
 */
static int act(MwuiActionKind kind, int player, int row, int delta)
{
    const MwuiAction action = {.kind = kind, .id = PlayerSelect_Id(PlayerSelect_Active(), row), .delta = delta, .seat = player};
    return G_MenuPakAction(PLAYER_SELECT_OWNER, &action);
}

/** Presses a row with the controller of a player. */
static int press(int player, int row)
{
    return act(MWUI_ACT_ACTIVATE, player, row, 0);
}

/** Presses the back button of a player. */
static int back(int player)
{
    const MwuiAction action = {.kind = MWUI_ACT_BACK, .seat = player};
    return G_MenuPakAction(PLAYER_SELECT_OWNER, &action);
}

/** Gives the row the cursor of a player stands on. */
static int row_of(int player)
{
    const int id = PlayerSelect_Focus(player);
    return id == 0 ? PLAYER_ROW_NONE : id - PlayerSelect_Id(PlayerSelect_Active(), 0);
}

/** Moves the cursor of a player one step as the scene does, and tells where it stands. */
static int step(int player, MwuiDir dir)
{
    const int count = solve();
    const int to = mwui_focus_step(boxes, count, PlayerSelect_Focus(player), dir);
    TEST_CHECK(act(MWUI_ACT_FOCUS, player, to - PlayerSelect_Id(PlayerSelect_Active(), 0), 0) == MOTECH_OK);
    return row_of(player);
}

/** Gives a player the pak of a file, with the bytes when there are any. */
static void plug(int slot, const char *path, const uint8_t *bytes)
{
    if (bytes)
        put_file(path, bytes, IN_CPAK_BYTES);
    set_card(slot, path);
    (void)IN_PakReload(slot);
}

/** Opens the shelf of paks, as the program does at its start. A controller that was given no pak stays without one. */
static void open_shelf(void)
{
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    for (int slot = 0; slot < IN_PAK_SLOTS; ++slot) {
        char name[16];
        Com_Text(name, sizeof name, "in_pak%d", slot + 1);
        const MoTechCvar *held = motech_cvar_find(cvars, name);
        if (!held || !held->string || !held->string[0])
            set_card(slot, IN_PAK_UNPLUGGED);
    }
    TEST_CHECK(IN_PakShelfOpen(cvars, motech_engine_fs(InTest_Engine()), "saves") == MOTECH_OK);
}

/** Puts one pak in the controllers of all eight players. */
static void share(const char *path, const uint8_t *bytes)
{
    put_file(path, bytes, IN_CPAK_BYTES);
    for (int slot = 0; slot < IN_PAK_SLOTS; ++slot) {
        set_card(slot, path);
        (void)IN_PakReload(slot);
    }
}

static int selections, selection_status, runs;

/**
 * Stands in for the first page of a player on a Trial with a map.
 * @return MOTECH_OK.
 */
int TrialsFlow_Enter(void)
{
    ++runs;
    return MOTECH_OK;
}

/**
 * Stands in for the one opener of character select.
 * @return The status the test set.
 */
int G_MenuOpenCharacterSelect(void)
{
    ++selections;
    return selection_status;
}

/** No page of fighters opens here. The start page shares its state with them. */
void G_SelectSnapshot(int owner, UI_SelectState *state)
{
    (void)owner;
    (void)state;
}

/** Opens the page in a play mode. */
static void open_page(int mode, int players)
{
    UI_ScreenReset();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    g_gameSettings.controllerMode = (u8)mode;
    selections = runs = 0;
    selection_status = MOTECH_OK;
    TEST_CHECK(G_MenuOpenPlayerSelect(players) == MOTECH_OK);
}

/** Opens the page before again, the humans and bots. */
int G_PlayerFlowReturn(void)
{
    return UI_ScreenOpen(HEADCOUNT_SCREEN);
}

/** Builds the pages before and after, which are empty here. */
static const MwuiNode *empty_page(void *state, int *focus)
{
    static const MwuiNode page = {.kind = MWUI_PANEL};
    (void)state;
    *focus = 0;
    return &page;
}

/** Tells whether the page is up. */
static bool is_up(void)
{
    return UI_ScreenTop(UI_LAYER_MENU) == PLAYER_SELECT_OWNER;
}

/** Tells whether a match went on to its map page. */
static bool on_maps(void)
{
    return UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE;
}

/** A pak of four notes holds sixteen players. The first note is the one of the cartridge and is not touched by the others. */
static void pak_holds_sixteen(void)
{
    static uint8_t blank[IN_CPAK_BYTES], image[IN_CPAK_BYTES];
    PakPlayers list;
    int place = -1;
    IN_CpakFormat(blank);
    plug(0, "big.mpk", blank);
    for (int i = 0; i < PAK_PLAYERS; ++i) {
        const char name[3] = {'P', (char)('A' + i), '\0'};
        TEST_CHECK(Pak_PlayerCreate(0, utf8(name), &place) == MOTECH_OK && place == i);
    }
    TEST_CHECK(Pak_PlayerCreate(0, utf8("LATE"), &place) == MOTECH_ERR_IO);
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    Pak_PlayersList(0, &list);
    TEST_CHECK(list.condition == PAK_USABLE && list.count == PAK_PLAYERS && !list.room);
    TEST_CHECK(!strcmp(list.name[0], "PA") && !strcmp(list.name[15], "PP"));
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK && IN_CpakOk(image));
    for (int which = 0; which < PAK_PLAYER_NOTES; ++which) {
        const int note = Pak_PlayersFind(image, which);
        TEST_CHECK(note == which && image[0x300 + note * 32 + 0x0C] == (which == 0 ? 0 : 0x1A + which));
    }
    TEST_CHECK(Pak_PlayersFind(image, PAK_PLAYER_NOTES) == MOTECH_ERR_INVALID && Pak_PlayersFind(image, -1) == MOTECH_ERR_INVALID);

    /* A pak with no free pages takes no player, and says so. */
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
        blank[0x100 + page * 2 + 1] = 1;
    IN_CpakIndexSeal(blank);
    plug(0, "big.mpk", blank);
    Pak_PlayersList(0, &list);
    TEST_CHECK(list.condition == PAK_USABLE && list.count == 0 && !list.room);
    TEST_CHECK(Pak_PlayerCreate(0, utf8("A"), &place) == MOTECH_ERR_IO);
    TEST_CHECK(Pak_PlayerCreate(0, utf8(""), &place) == MOTECH_ERR_INVALID && Pak_PlayerCreate(0, utf8("ABCDEFGH"), &place) == MOTECH_ERR_FULL);
}

/** A first note with the extension A is the one of the cartridge too. */
static void first_note_takes_any_extension(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    memcpy(image, card, sizeof image);
    TEST_CHECK(Pak_PlayersFind(image, 0) == 0 && Pak_PlayersFind(image, 1) == MOTECH_ERR_NOT_FOUND);
    image[0x30C] = 0x1A;
    TEST_CHECK(Pak_PlayersFind(image, 0) == 0);
    image[0x30C] = 0x1B;
    TEST_CHECK(Pak_PlayersFind(image, 0) == MOTECH_ERR_NOT_FOUND && Pak_PlayersFind(image, 1) == 0);
    image[0x310] ^= 1u;
    TEST_CHECK(Pak_PlayersFind(image, 1) == MOTECH_ERR_NOT_FOUND && Pak_PlayersFind(nullptr, 0) == MOTECH_ERR_INVALID);
}

/** A Trials run goes on to its first page with a saved player and with a guest alike, and back leads to the humans and bots, as in a match. */
static void run_goes_on_with_anyone(void)
{
    plug(0, "one.mpk", card);
    open_page(PLAY_MODE_TRIALS_GRAPH, 1);
    TEST_CHECK(press(0, 0) == MOTECH_OK && !is_up() && runs == 1 && selections == 0 && g_localPlayerProfiles[0].player == 0);
    plug(0, IN_PAK_UNPLUGGED, nullptr);
    open_page(PLAY_MODE_TRIALS_GRAPH, 1);
    TEST_CHECK(press(0, PLAYER_ROW_GUEST) == MOTECH_OK && !is_up() && runs == 1 && g_localPlayerProfiles[0].player == -1);
    open_page(PLAY_MODE_TRIALS_GRAPH, 1);
    TEST_CHECK(back(0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN && runs == 0);
    open_page(0, 2);
    TEST_CHECK(back(1) == MOTECH_OK && is_up()); /* player 2 waits */
    TEST_CHECK(back(0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN && selections == 0);
}

/** One player has the list alone: the players of the pak, one more row to make one, GUEST, and GO BACK under a dark CONTINUE. */
static void one_player_has_the_list(void)
{
    plug(0, "one.mpk", card);
    plug(2, IN_PAK_UNPLUGGED, nullptr);
    open_page(2, 1);
    TEST_CHECK(is_up() && shows("SELECT PLAYER") == 1 && shows("ONE") == 0 && shows("ALPHA") == 1 && shows("BETA") == 1);
    TEST_CHECK(shows("CREATE PLAYER") == 1 && shows("GO BACK") == 1 && shows("GUEST") == 1 && shows("PLAYER 1") == 0);
    TEST_CHECK(slots() == 0 && shows("CONTINUE") == 1 && !PlayerSelect_Can(0, PLAYER_ROW_CONTINUE));
    TEST_CHECK(row_of(0) == 0 && step(0, MWUI_DIR_DOWN) == 1 && step(0, MWUI_DIR_DOWN) == PLAYER_ROW_CREATE);
    TEST_CHECK(step(0, MWUI_DIR_DOWN) == PLAYER_ROW_GUEST && step(0, MWUI_DIR_DOWN) == PLAYER_ROW_BACK);
    TEST_CHECK(step(0, MWUI_DIR_DOWN) == PLAYER_ROW_BACK && step(0, MWUI_DIR_UP) == PLAYER_ROW_GUEST);
    TEST_CHECK(step(0, MWUI_DIR_UP) == PLAYER_ROW_CREATE);
    TEST_CHECK(PlayerSelect_Focus(3) == PlayerSelect_Focus(0)); /* every controller moves the one cursor */
    /* The steel is as high as on the pages of the cartridge. */
    const int count = solve();
    bool steel = false;
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        steel = steel || (node->stays && node->kind == MWUI_IMAGE && !strcmp(node->text_key, UI_ART_PAK_FRAME_LEFT) &&
                          node->part.h == 114.0f && near_px(boxes[i].rect.y0, 176.0f) && near_px(boxes[i].rect.y1, 1024.0f) &&
                          near_px(boxes[i].rect.x1, 960.0f));
    }
    TEST_CHECK(steel);
    TEST_CHECK(press(0, 1) == MOTECH_OK && !is_up() && selections == 1);
    TEST_CHECK(!memcmp(g_localPlayerProfiles[0].name, "BETA", 5) && g_localPlayerProfiles[0].player == PAK_SHARED_SLOT &&
               g_localPlayerProfiles[0].owner == 1);
    TEST_CHECK(G_MenuPakAction(7, &(MwuiAction){.id = 1}) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(G_MenuPakAction(PLAYER_SELECT_OWNER, nullptr) == MOTECH_ERR_INVALID);
}

/** A guest is picked beside a pak with free places and saved players, by one player after another, and the pak stays as it was. */
static void guest_beside_a_working_pak(void)
{
    share("shared.mpk", card);
    open_page(0, 1);
    const PakPlayers *pak = &PlayerSelect_State()->panel[0].pak;
    TEST_CHECK(pak->room && pak->count == 2 && PlayerSelect_Can(0, PLAYER_ROW_CREATE) && PlayerSelect_Can(0, PLAYER_ROW_GUEST));
    TEST_CHECK(press(0, PLAYER_ROW_GUEST) == MOTECH_OK && on_maps() && g_localPlayerProfiles[0].player == -1);

    open_page(0, 2);
    TEST_CHECK(press(0, PLAYER_ROW_GUEST) == MOTECH_OK && is_up() && shows("PLAYER 2") == 1 && shows("GUEST") == 2);
    TEST_CHECK(PlayerSelect_Can(1, 0) && PlayerSelect_Can(1, PLAYER_ROW_GUEST)); /* a guest takes no place from anyone */
    TEST_CHECK(press(1, PLAYER_ROW_GUEST) == MOTECH_OK && is_up() && press(0, PLAYER_ROW_CONTINUE) == MOTECH_OK && on_maps());
    TEST_CHECK(g_localPlayerProfiles[0].player == -1 && g_localPlayerProfiles[1].player == -1);
    size_t size = 0;
    const uint8_t *file = InTest_File("shared.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && !memcmp(file, card, sizeof card));
}

/** One or two players whose first one is saved are asked for a new game. A page that refuses brings the players back. */
static void trial_asks_for_a_new_game(void)
{
    plug(0, "one.mpk", card);
    open_page(1, 1);
    TEST_CHECK(press(0, 0) == MOTECH_ERR_NOT_FOUND && is_up() && row_of(0) == 0); /* the page is not registered yet */
    UI_ScreensTitle();
    TEST_CHECK(press(0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME && selections == 0);

    share("shared.mpk", card);
    open_page(2, 2);
    TEST_CHECK(press(0, 0) == MOTECH_OK && press(1, 1) == MOTECH_OK && press(0, PLAYER_ROW_CONTINUE) == MOTECH_OK);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME && selections == 0);
    open_page(2, 2);
    TEST_CHECK(press(0, PLAYER_ROW_GUEST) == MOTECH_OK && press(1, 0) == MOTECH_OK && press(0, PLAYER_ROW_CONTINUE) == MOTECH_OK);
    TEST_CHECK(selections == 1); /* the first player holds the map, and a guest has none to go on with */
    plug(0, "one.mpk", card);

    open_page(1, 1);
    TEST_CHECK(back(0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN && selections == 0);
    open_page(1, 1);
    TEST_CHECK(press(0, PLAYER_ROW_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN);
    TEST_CHECK(G_MenuOpenPlayerSelect(0) == MOTECH_ERR_INVALID && G_MenuOpenPlayerSelect(-1) == MOTECH_ERR_INVALID);
    TEST_CHECK(PlayerSelect_Begin(PLAYER_SELECT_MOST + 1) == MOTECH_ERR_INVALID);
}

/** Four players pick one after another from the one list: only the player whose turn it is moves the cursor, a name taken from the shared
 * pak is passed, back opens the turn before again, and CONTINUE waits for everyone and then takes a press of any of them. */
static void players_take_turns(void)
{
    share("shared.mpk", card);
    open_page(0, 4);
    TEST_CHECK(shows("PLAYER 1") == 1 && shows("PLAYER 2") == 0 && shows("SHARED") == 0 && shows("ALPHA") == 1 && slots() == 4);
    TEST_CHECK(slots_like(&STEEL_SLOT_HUMAN) == 0 && slots_like(&STEEL_SLOT_HUMAN_DIM) == 1 && slots_like(&STEEL_SLOT_HUMAN_DARK) == 3);

    /* The others have no cursor, and nothing they send changes the page. */
    for (int seat = 1; seat < 4; ++seat) {
        TEST_CHECK(PlayerSelect_Focus(seat) == 0 && press(seat, PLAYER_ROW_GUEST) == MOTECH_OK && back(seat) == MOTECH_OK);
        TEST_CHECK(act(MWUI_ACT_FOCUS, seat, 1, 0) == MOTECH_OK && is_up() && PlayerSelect_Active() == 0 && row_of(0) == 0);
    }

    /* Player 1 takes ALPHA. Player 2 sees it greyed, and the cursor starts on the next name. */
    TEST_CHECK(step(0, MWUI_DIR_DOWN) == 1 && step(0, MWUI_DIR_UP) == 0 && press(0, 0) == MOTECH_OK && is_up());
    TEST_CHECK(PlayerSelect_Active() == 1 && shows("PLAYER 2") == 1 && shows("PLAYER 1") == 0 && shows("ALPHA") == 2);
    TEST_CHECK(slots_like(&STEEL_SLOT_HUMAN) == 1 && slots_like(&STEEL_SLOT_HUMAN_DIM) == 1 && slots_like(&STEEL_SLOT_HUMAN_DARK) == 2);
    TEST_CHECK(row_of(1) == 1 && step(1, MWUI_DIR_UP) == 1 && !PlayerSelect_Can(1, 0) && press(1, 0) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(PlayerSelect_Focus(0) == 0 && press(1, 1) == MOTECH_OK && PlayerSelect_Active() == 2 && row_of(2) == PLAYER_ROW_CREATE);
    TEST_CHECK(g_localPlayerProfiles[0].owner == 0 && g_localPlayerProfiles[1].owner == 1 && g_localPlayerProfiles[1].player == PAK_SHARED_SLOT);

    /* Back opens the turn before again on the name it took, which nobody holds then. */
    TEST_CHECK(back(2) == MOTECH_OK && PlayerSelect_Active() == 1 && row_of(1) == 1 && PlayerSelect_Can(1, 1) && !PlayerSelect_Can(1, 0));
    TEST_CHECK(press(1, PLAYER_ROW_BACK) == MOTECH_OK && PlayerSelect_Active() == 0 && row_of(0) == 0 && PlayerSelect_Can(0, 0) && is_up());
    TEST_CHECK(press(0, 1) == MOTECH_OK && row_of(1) == 0 && press(1, 0) == MOTECH_OK);
    TEST_CHECK(g_localPlayerProfiles[0].owner == 1 && g_localPlayerProfiles[1].owner == 0);

    /* Two players make new ones. Both go to the shared pak, each to a place of its own. */
    TEST_CHECK(press(2, PLAYER_ROW_CREATE) == MOTECH_OK && shows("- DONE") == 1 && shows("NEW PLAYER") == 1 && slots() == 4);
    TEST_CHECK(shows("SAVED: ALPHA BETA") == 1); /* the name page lists who the pak holds */
    TEST_CHECK(back(2) == MOTECH_OK && PlayerSelect_Active() == 2 && PlayerSelect_State()->panel[2].phase == PLAYER_PICKING);
    TEST_CHECK(press(2, PLAYER_ROW_CREATE) == MOTECH_OK && press(2, PLAYER_ROW_LETTER) == MOTECH_OK && PlayerSelect_Active() == 3);
    TEST_CHECK(!PlayerSelect_AllReady() && press(3, PLAYER_ROW_CONTINUE) == MOTECH_ERR_NOT_FOUND && !PlayerSelect_Can(3, 2));
    TEST_CHECK(press(3, PLAYER_ROW_CREATE) == MOTECH_OK && press(3, PLAYER_ROW_DONE) == MOTECH_OK && is_up() && PlayerSelect_AllReady());
    TEST_CHECK(g_localPlayerProfiles[2].owner == 2 && g_localPlayerProfiles[3].owner == 3 && g_localPlayerProfiles[3].player == PAK_SHARED_SLOT);

    /* Everyone is ready, so every player has the cursor, and nobody who does not play. */
    TEST_CHECK(slots_like(&STEEL_SLOT_HUMAN) == 4 && shows("ALPHA") == 1 && shows("BETA") == 1 && shows("SHARED") == 0 && shows("PLAYER 4") == 0);
    for (int seat = 0; seat < 4; ++seat)
        TEST_CHECK(row_of(seat) == PLAYER_ROW_CONTINUE && step(seat, MWUI_DIR_DOWN) == PLAYER_ROW_BACK && step(seat, MWUI_DIR_UP) == PLAYER_ROW_CONTINUE);
    TEST_CHECK(PlayerSelect_Focus(4) == 0);
    TEST_CHECK(back(1) == MOTECH_OK && PlayerSelect_Active() == 3 && !PlayerSelect_AllReady() && row_of(3) == 3 && press(3, 3) == MOTECH_OK);
    const MwuiAction level = {.kind = MWUI_ACT_LEVEL, .seat = 7};
    TEST_CHECK(G_MenuPakAction(PLAYER_SELECT_OWNER, &level) == MOTECH_ERR_INVALID); /* no row has a level, whoever asks */
    TEST_CHECK(is_up() && press(1, PLAYER_ROW_CONTINUE) == MOTECH_OK && on_maps() && selections == 0);
}

/** Each of eight players saves to the own place of one shared pak, and a guest saves nothing. */
static void writes_go_to_their_own_place(void)
{
    static uint8_t blank[IN_CPAK_BYTES], before[IN_CPAK_BYTES], after[IN_CPAK_BYTES];
    uint8_t record[IN_PAKFMT_PROFILE_BYTES], read[IN_PAKFMT_PROFILE_BYTES];
    IN_CpakFormat(blank);
    share("shared.mpk", blank);
    for (int player = 0; player < IN_PAK_SLOTS; ++player) {
        const char name[3] = {'P', (char)('1' + player), '\0'};
        int place = -1;
        TEST_CHECK(Pak_PlayerCreate(player, utf8(name), &place) == MOTECH_OK && place == player);
    }
    for (int player = IN_PAK_SLOTS - 1; player >= 0; --player) {
        TEST_CHECK(Pak_PlayerRead(player, player, record) == MOTECH_OK);
        record[100] = (uint8_t)(50 + player);
        TEST_CHECK(Pak_PlayerSave(player, player, record) == MOTECH_OK);
        TEST_CHECK(Pak_PlayerSave(player, (player + 1) % IN_PAK_SLOTS, record) == MOTECH_ERR_CONTRACT);
    }
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    for (int player = 0; player < IN_PAK_SLOTS; ++player)
        TEST_CHECK(Pak_PlayerRead(0, player, read) == MOTECH_OK && read[0] == 'P' && read[1] == '1' + player && read[100] == 50 + player);

    TEST_CHECK(Pak_CardRead(0, before) == MOTECH_OK);
    set_card(7, IN_PAK_UNPLUGGED);
    TEST_CHECK(IN_PakCheck(7) == IN_PAK_ABSENT && Pak_PlayerSave(7, 7, record) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_PakWrite(7, 40, record) == MOTECH_ERR_NOT_FOUND && IN_PakFlush(1) == MOTECH_OK);
    size_t size = 0;
    const uint8_t *file = InTest_File("shared.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && !memcmp(file, before, sizeof before));
    TEST_CHECK(!InTest_File(IN_PAK_UNPLUGGED, &size));
    TEST_CHECK(Pak_CardRead(0, after) == MOTECH_OK && !memcmp(before, after, sizeof before));
}

/** With no pak, a damaged one or a full one with nobody on it every player has the guest row alone, whatever the other slots hold. */
static void guests_have_no_pak(void)
{
    static uint8_t noise[IN_CPAK_BYTES];
    memset(noise, 0x5A, sizeof noise);
    static uint8_t full[IN_CPAK_BYTES];
    IN_CpakFormat(full);
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
        full[0x100 + page * 2 + 1] = 1;
    IN_CpakIndexSeal(full);
    const struct {
        const char *path;
        const uint8_t *bytes;
        const char *notice;
    } paks[] = {{IN_PAK_UNPLUGGED, nullptr, "UNPLUGGED"}, {"noise.mpk", noise, "DAMAGED CONTROLLER PAK"}, {"full.mpk", full, "PAK FULL"}};
    share("one.mpk", card);
    for (size_t i = 0; i < sizeof paks / sizeof paks[0]; ++i) {
        plug(PAK_SHARED_SLOT, paks[i].path, paks[i].bytes);
        open_page(0, 2);
        for (int player = 0; player < 2; ++player) {
            TEST_CHECK(shows(paks[i].notice) == 1 && shows("CREATE PLAYER") == 0 && row_of(player) == PLAYER_ROW_GUEST);
            TEST_CHECK(step(player, MWUI_DIR_DOWN) == PLAYER_ROW_BACK && step(player, MWUI_DIR_UP) == PLAYER_ROW_GUEST);
            TEST_CHECK(press(player, PLAYER_ROW_GUEST) == MOTECH_OK && g_localPlayerProfiles[player].player == -1);
        }
        TEST_CHECK(press(1, PLAYER_ROW_CONTINUE) == MOTECH_OK && on_maps());
    }
    size_t size = 0;
    const uint8_t *file = InTest_File("noise.mpk", &size);
    TEST_CHECK(file && size == sizeof noise && !memcmp(file, noise, sizeof noise));
}

/** Every player reads the pak of the shared slot, and the paks left in the other slots from before are never asked. */
static void everyone_reads_the_shared_pak(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    IN_CpakFormat(blank);
    share("other.mpk", blank);
    plug(PAK_SHARED_SLOT, "shared.mpk", card);
    open_page(0, 4);
    for (int player = 0; player < 4; ++player) {
        TEST_CHECK(PlayerSelect_State()->panel[player].slot == PAK_SHARED_SLOT);
        TEST_CHECK(shows("ALPHA") >= 1 && shows("BETA") >= 1 && press(player, player < 2 ? player : PLAYER_ROW_GUEST) == MOTECH_OK);
    }
    TEST_CHECK(g_localPlayerProfiles[1].player == PAK_SHARED_SLOT && g_localPlayerProfiles[1].owner == 1);
}

/** At every count the turns go from the first player to the last and back leads the same way to the page before. */
static void every_count_takes_turns(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    IN_CpakFormat(blank);
    share("shared.mpk", blank);
    for (int players = 1; players <= PLAYER_SELECT_MOST; ++players) {
        open_page(0, players);
        for (int player = 0; player < players; ++player) {
            char heading[16];
            Com_Text(heading, sizeof heading, "PLAYER %d", player + 1);
            TEST_CHECK(is_up() && PlayerSelect_Active() == player && shows(players == 1 ? "SELECT PLAYER" : heading) == 1);
            TEST_CHECK(slots() == (players == 1 ? 0 : players) && slots_like(&STEEL_SLOT_HUMAN) == player);
            for (int seat = 0; seat < PLAYER_SELECT_MOST; ++seat)
                TEST_CHECK((PlayerSelect_Focus(seat) != 0) == (players == 1 || seat == player));
            TEST_CHECK(!PlayerSelect_Can(player, PLAYER_ROW_CONTINUE) && press(player, PLAYER_ROW_GUEST) == MOTECH_OK);
        }
        if (players == 1) {
            TEST_CHECK(on_maps());
            continue;
        }
        TEST_CHECK(is_up() && PlayerSelect_AllReady() && shows("GUEST") == players && slots_like(&STEEL_SLOT_HUMAN) == players);
        for (int player = players - 1; player >= 0; --player) {
            /* The player whose turn it is goes back, and once everyone is ready any player does. */
            const int presses = player + 1 < players ? player + 1 : 0;
            TEST_CHECK(back(presses) == MOTECH_OK && is_up() && PlayerSelect_Active() == player && row_of(player) == PLAYER_ROW_GUEST);
            TEST_CHECK(slots_like(&STEEL_SLOT_HUMAN) == player);
        }
        TEST_CHECK(back(0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN && selections == 0);
    }
}

/** PLAYER AWARDS and CAREER STATS show one player: the first of the pak of the first controller until somebody has played, and then
 * the player at the first seat. No other pak and no other player of a pak is asked. */
static void honors_shows_player_1(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    HonorsPlayer_Clear();
    TEST_CHECK(!HonorsPlayer_Record());
    share("shared.mpk", card);
    HonorsPlayer_Refresh();
    TEST_CHECK(HonorsPlayer_Record() && !memcmp(HonorsPlayer_Record()->name, "ALPHA", 6));

    IN_CpakFormat(blank);
    share("empty.mpk", blank);
    plug(1, "my_friends.mpk", card);
    HonorsPlayer_Refresh();
    TEST_CHECK(!HonorsPlayer_Record());

    static Profile played;
    memcpy(played.name, "BETA\0\0\0", sizeof played.name);
    HonorsPlayer_Set(&played);
    share("shared.mpk", card);
    HonorsPlayer_Refresh(); /* the player who played stays */
    TEST_CHECK(HonorsPlayer_Record() && !memcmp(HonorsPlayer_Record()->name, "BETA", 5));
    HonorsPlayer_Clear();
    TEST_CHECK(!HonorsPlayer_Record());
}

/** A list longer than its room scrolls with the cursor over GUEST, which stays on the last row, and passes a player who is taken.
 * Arrows tell which way more rows follow. */
static void long_list_scrolls(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    int place = 0;
    IN_CpakFormat(blank);
    share("shared.mpk", blank);
    for (int i = 0; i < 2; ++i) {
        const char name[2] = {(char)('A' + i), '\0'};
        TEST_CHECK(Pak_PlayerCreate(0, utf8(name), &place) == MOTECH_OK);
    }
    /* Two names, CREATE PLAYER and GUEST fill the four rows over the slots exactly. */
    open_page(0, 2);
    TEST_CHECK(shows("CREATE PLAYER") == 1 && shows("GUEST") == 1 && arrows(true) == 0 && arrows(false) == 0);
    const float last = row_line("GUEST").y0;

    /* From three names on the rows over GUEST scroll. */
    TEST_CHECK(Pak_PlayerCreate(0, utf8("C"), &place) == MOTECH_OK);
    open_page(0, 2);
    TEST_CHECK(shows("C") == 1 && shows("CREATE PLAYER") == 0 && near_px(row_line("GUEST").y0, last));
    TEST_CHECK(arrows(true) == 0 && arrows(false) == 1);

    for (int i = 3; i < 6; ++i) {
        const char name[2] = {(char)('A' + i), '\0'};
        TEST_CHECK(Pak_PlayerCreate(0, utf8(name), &place) == MOTECH_OK);
    }
    open_page(0, 2);
    TEST_CHECK(shows("A") == 1 && shows("C") == 1 && shows("D") == 0 && near_px(row_line("GUEST").y0, last));
    TEST_CHECK(arrows(true) == 0 && arrows(false) == 1 && press(0, 3) == MOTECH_OK);
    TEST_CHECK(step(1, MWUI_DIR_DOWN) == 1 && step(1, MWUI_DIR_DOWN) == 2 && step(1, MWUI_DIR_DOWN) == 4);
    TEST_CHECK(PlayerSelect_State()->panel[1].top == 2 && shows("E") == 1 && shows("A") == 0);
    TEST_CHECK(arrows(true) == 1 && arrows(false) == 1 && near_px(row_line("GUEST").y0, last));
    TEST_CHECK(step(1, MWUI_DIR_DOWN) == 5 && step(1, MWUI_DIR_DOWN) == PLAYER_ROW_CREATE && step(1, MWUI_DIR_DOWN) == PLAYER_ROW_GUEST);
    TEST_CHECK(arrows(true) == 1 && arrows(false) == 0 && shows("CREATE PLAYER") == 1 && near_px(row_line("GUEST").y0, last));
    TEST_CHECK(step(1, MWUI_DIR_DOWN) == PLAYER_ROW_BACK && step(1, MWUI_DIR_UP) == PLAYER_ROW_GUEST);
    TEST_CHECK(step(1, MWUI_DIR_UP) == PLAYER_ROW_CREATE);
    for (int i = 0; i < 5; ++i)
        (void)step(1, MWUI_DIR_UP);
    TEST_CHECK(row_of(1) == 0 && PlayerSelect_State()->panel[1].top == 0 && step(1, MWUI_DIR_UP) == 0);

    /* One player alone has six rows: five scroll over GUEST. */
    open_page(0, 1);
    TEST_CHECK(shows("E") == 1 && shows("F") == 0 && shows("GUEST") == 1 && arrows(true) == 0 && arrows(false) == 1);
}

/** With eight players no name under a slot is taller than GUEST, whether it is short or wide, under the list and once all are ready. */
static void eight_names_are_capped_alike(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    int place = 0;
    IN_CpakFormat(blank);
    share("shared.mpk", blank);
    TEST_CHECK(Pak_PlayerCreate(0, utf8("BA"), &place) == MOTECH_OK && Pak_PlayerCreate(0, utf8("WWWWWWW"), &place) == MOTECH_OK);
    open_page(0, PLAYER_SELECT_MOST);
    for (int player = 0; player < PLAYER_SELECT_MOST; ++player) {
        TEST_CHECK(press(player, player < 2 ? player : PLAYER_ROW_GUEST) == MOTECH_OK);
        const int count = solve();
        const MwuiNode *first = nullptr;
        float wide = 0.0f;
        int capped = 0;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            if (!node->tall_as)
                continue;
            if (!first) {
                first = node;
                wide = boxes[i].rect.x1 - boxes[i].rect.x0;
            }
            TEST_CHECK(!strcmp(node->tall_as, "GUEST") && node->fits && node->letters == first->letters);
            TEST_CHECK(near_px(boxes[i].rect.x1 - boxes[i].rect.x0, wide));
            ++capped;
        }
        TEST_CHECK(capped == player + 1);
    }
    TEST_CHECK(PlayerSelect_AllReady() && shows("BA") == 1 && shows("WWWWWWW") == 1 && shows("GUEST") == 6);
}

/**
 * A name with an accent is typed, stands on the pak in the letters of the cartridge and shows with its accent again. A letter that
 * no cartridge has types nothing.
 */
static void accents_go_to_the_pak_and_back(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    static const uint8_t want[COM_PAKNAME_BYTES] = {'Z', 'O', 'h'};
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    PlayerSelectAnswer answer;
    IN_CpakFormat(blank);
    plug(0, "accent.bin", blank);
    open_page(0, 1);
    name_entry_reset();
    TEST_CHECK(press(0, PLAYER_ROW_CREATE) == MOTECH_OK && PlayerSelect_Typist() == 0);
    name_entry_tick(0);
    TEST_CHECK(!PlayerSelect_Keys(&answer));
    TEST_CHECK(name_entry_offer(NAME_KEY_CHAR, 'z') && name_entry_offer(NAME_KEY_CHAR, 'o') && name_entry_offer(NAME_KEY_CHAR, 0xEB));
    TEST_CHECK(!name_entry_offer(NAME_KEY_CHAR, 0xF9) && !name_entry_offer(NAME_KEY_CHAR, 0x1F996));
    TEST_CHECK(PlayerSelect_Keys(&answer) && !strcmp(PlayerSelect_State()->panel[0].name, "ZO\u00CB"));
    TEST_CHECK(PlayerSelect_State()->panel[0].cursor == 3 && name_entry_offer(NAME_KEY_CONFIRM, 0));
    TEST_CHECK(PlayerSelect_Keys(&answer) && answer.wish == PLAYER_WISH_PICK);
    TEST_CHECK(Pak_PlayerRead(0, answer.pick, record) == MOTECH_OK && !memcmp(record, want, sizeof want));
    open_page(0, 1);
    TEST_CHECK(shows("ZO\u00CB") == 1);
    name_entry_reset();
}

/** The file name of a pak keeps its letters, and a long one is cut behind a whole letter. */
static void file_names_keep_their_letters(void)
{
    static const struct {
        const char *path, *want;
    } names[] = {
        {"/paks/caf\u00E9_z\u00FCrich-2.mpk", "CAF\u00E9 Z\u00FCRICH 2"},
        {"\u4E2D\u6587\U0001F996.mpk", "\u4E2D\u6587\U0001F996"},
        {"abcdefghijklmnopqrst.mpk", "ABCDEFGHIJKLMNOPQRST"},
        {"abcdefghijklmnopqrstu.mpk", "ABCDEFGHIJKLMNOPQ..."},
        {"\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9.mpk",
         "\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9\u00E9..."},
        {"a\x02" "b.mpk", "A?B"},
        {"", ""},
    };
    char out[PAK_SHOWN_TEXT];
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        Pak_ShownName(names[i].path, out);
        TEST_CHECK(!strcmp(out, names[i].want));
    }
}

/** The letter before A is the last one the font of the cartridge can draw. A step forward goes back to A. */
static void wheel_offers_what_the_font_has(void)
{
    static const struct {
        bool accents;
        const char *before;
    } cartridges[] = {{false, "@"}, {true, "\u00BF"}};
    const PlayerSelectPanel *panel = &PlayerSelect_State()->panel[0];
    for (size_t i = 0; i < sizeof cartridges / sizeof cartridges[0]; ++i) {
        const WheelFont font = wheel_font_bind(cartridges[i].accents);
        TEST_CHECK(press(0, PLAYER_ROW_ARROW_DOWN) == MOTECH_OK && !strcmp(panel->name, cartridges[i].before));
        TEST_CHECK(press(0, PLAYER_ROW_ARROW_UP) == MOTECH_OK && !strcmp(panel->name, "A"));
        wheel_font_unbind(font);
    }
}

/** A name is typed with the four directions, and a press on it makes a new player of the cartridge and picks it. */
static void create_types_a_name(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Profile player;
    const PlayerSelectPanel *panel = &PlayerSelect_State()->panel[0];
    IN_CpakFormat(blank);
    plug(0, "walk.bin", blank);
    open_page(0, 1);
    TEST_CHECK(row_of(0) == PLAYER_ROW_CREATE && press(0, PLAYER_ROW_CREATE) == MOTECH_OK && shows("NEW PLAYER") == 1);
    TEST_CHECK(shows("- LETTERS") == 1 && shows("- NEXT SLOT") == 1 && shows("- DONE") == 1 && row_of(0) == PLAYER_ROW_LETTER);
    /* Each turn of a letter moves the cursor to the twin of the row, so it is heard. */
    TEST_CHECK(step(0, MWUI_DIR_UP) == PLAYER_ROW_LETTER_ODD && !strcmp(panel->name, "B"));
    TEST_CHECK(step(0, MWUI_DIR_DOWN) == PLAYER_ROW_LETTER && step(0, MWUI_DIR_DOWN) == PLAYER_ROW_LETTER_ODD);
    TEST_CHECK(!strcmp(panel->name, "@")); /* no font is bound, so no letter with an accent is offered */
    TEST_CHECK(press(0, PLAYER_ROW_ARROW_UP) == MOTECH_OK && !strcmp(panel->name, "A"));
    wheel_offers_what_the_font_has();
    for (int i = 0; i < 10; ++i)
        TEST_CHECK(act(MWUI_ACT_ADJUST, 0, PLAYER_ROW_LETTER, 1) == MOTECH_OK);
    TEST_CHECK(panel->cursor == 6 && !strcmp(panel->name, "AAAAAAA"));
    /* The drawn arrows do the same for the pointer. */
    TEST_CHECK(press(0, PLAYER_ROW_ARROW_LEFT) == MOTECH_OK && panel->cursor == 5);
    TEST_CHECK(press(0, PLAYER_ROW_ARROW_RIGHT) == MOTECH_OK && panel->cursor == 6);
    TEST_CHECK(act(MWUI_ACT_ADJUST, 0, PLAYER_ROW_LETTER, -1) == MOTECH_OK && press(0, PLAYER_ROW_ARROW_UP) == MOTECH_OK);
    TEST_CHECK(!strcmp(panel->name, "AAAAABA") && press(0, PLAYER_ROW_LETTER) == MOTECH_OK && on_maps());
    TEST_CHECK(Pak_PlayerRead(0, 0, record) == MOTECH_OK && !memcmp(record, "AAAAABA", 8));
    memcpy(&player, record, sizeof player);
    TEST_CHECK(player.fresh == 0 && player.levelFlags[0][0] == 0);
    TEST_CHECK(player.achievementFlags[7] == 0xA1 && player.unlockFlags[0] == 0x1D);
    for (size_t level = 0; level < sizeof player.levelProgress; ++level)
        TEST_CHECK(player.levelProgress[level] == 2);
    static const uint8_t settings[5] = {0, 1, 134, 132, 0};
    TEST_CHECK(!memcmp(player.setting, settings, sizeof settings));

    /* A name of spaces alone is no name, and back leaves the entry with nothing made. */
    open_page(0, 1);
    TEST_CHECK(press(0, PLAYER_ROW_CREATE) == MOTECH_OK);
    PlayerSelect_State()->panel[0].name[0] = ' ';
    TEST_CHECK(press(0, PLAYER_ROW_DONE) == MOTECH_OK && shows("A NAME NEEDS A LETTER") == 1 && panel->phase == PLAYER_NAMING);
    TEST_CHECK(back(0) == MOTECH_OK && panel->phase == PLAYER_PICKING && panel->pak.count == 1 && is_up());

    /* The pak goes away while a name is typed. */
    TEST_CHECK(press(0, PLAYER_ROW_CREATE) == MOTECH_OK);
    plug(0, IN_PAK_UNPLUGGED, nullptr);
    TEST_CHECK(press(0, PLAYER_ROW_DONE) == MOTECH_OK && shows("NOT SAVED") == 1 && row_of(0) == PLAYER_ROW_GUEST);
}

/** The keyboard types for the player whose turn it is, and the pointer acts for that one too. */
static void keyboard_types_for_the_turn(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    PlayerSelectAnswer answer;
    IN_CpakFormat(blank);
    share("shared.mpk", blank);
    open_page(0, 3);
    name_entry_reset();
    TEST_CHECK(PlayerSelect_Typist() == -1 && press(0, PLAYER_ROW_GUEST) == MOTECH_OK && PlayerSelect_Typist() == -1);
    /* The pointer comes as the first seat, whoever's turn it is. */
    TEST_CHECK(press(0, PLAYER_ROW_CREATE) == MOTECH_OK && PlayerSelect_Active() == 1 && PlayerSelect_Typist() == 1);
    TEST_CHECK(act(MWUI_ACT_ADJUST, 0, PLAYER_ROW_LETTER, -1) == MOTECH_OK && PlayerSelect_Typist() == 1);
    name_entry_tick(PlayerSelect_Typist());
    TEST_CHECK(!PlayerSelect_Keys(&answer) && name_entry_offer(NAME_KEY_CHAR, 'z') && name_entry_offer(NAME_KEY_CHAR, 'o'));
    TEST_CHECK(PlayerSelect_Keys(&answer) && answer.wish == PLAYER_WISH_NOTHING && !strcmp(PlayerSelect_State()->panel[1].name, "ZO"));
    TEST_CHECK(name_entry_offer(NAME_KEY_CONFIRM, 0) && PlayerSelect_Keys(&answer) && answer.wish == PLAYER_WISH_PICK && answer.player == 1);
    TEST_CHECK(G_MenuPlayerSelectAnswer(&answer) == MOTECH_OK && !memcmp(g_localPlayerProfiles[1].name, "ZO", 3));
    TEST_CHECK(PlayerSelect_Active() == 2 && PlayerSelect_Typist() == -1 && shows("ZO") == 2);
    name_entry_reset();
}

/** Tells whether a picture is one the Controller Pak pages of the cartridge draw, by its record. */
static bool is_pak_art(const char *key)
{
    static const char figure[] = UI_ART_FIGURE;
    static const char *const art[] = {UI_ART_PAK_FRAME_LEFT, UI_ART_PAK_FRAME_RIGHT, UI_ART_PAK_GLOW_LEFT, UI_ART_PAK_GLOW_RIGHT,
                                      UI_ART_SCANLINE,       UI_ART_PAK_LOAD,        UI_ART_PAK_CREATE,    UI_ART_ARROWS_UPRIGHT,
                                      UI_ART_ARROW_LEFT,     UI_ART_ARROW_RIGHT,     figure};
    for (size_t i = 0; i < sizeof art / sizeof art[0]; ++i)
        if (!strcmp(key, art[i]))
            return true;
    return false;
}

/** Checks one box: words in one of the menu fonts of the archive, the plate of a slot or a picture of the cartridge. */
static void check_plain(const MwuiBox *box)
{
    const MwuiNode *node = box->node;
    TEST_CHECK(node->kind != MWUI_FILL || node->rgb || node->glow > 0.0f || (node->stays && node->fade_down && !node->gold));
    TEST_CHECK(node->kind != MWUI_IMAGE || is_pak_art(node->text_key));
    if (node->kind == MWUI_IMAGE || !node->text_key)
        return;
    TEST_CHECK(node->bare && node->fits && node->letters > 0.0f && !node->bold && !node->plain);
    TEST_CHECK(node->bank == (node->thin ? UI_FONT_STYLE_THIN_GOLD : UI_FONT_STYLE_NORMAL));
    /* The words of CONTINUE and GO BACK carry the id of their row, so they pulse with the bar under the cursor. */
    const bool on = strcmp(node->text_key, "=CONTINUE") == 0, off = strcmp(node->text_key, "=GO BACK") == 0;
    if (on || off)
        TEST_CHECK(node->id == PlayerSelect_Id(PlayerSelect_Active(), on ? PLAYER_ROW_CONTINUE : PLAYER_ROW_BACK));
    TEST_CHECK(!strstr(node->text_key, "SEAT") && !strstr(node->text_key, ".PAK") && !strstr(node->text_key, ".MPK"));
}

/** Tells whether two boxes share more than their edges. */
static bool cross(MwuiRect a, MwuiRect b)
{
    return a.x0 + 1.0f < b.x1 && b.x0 + 1.0f < a.x1 && a.y0 + 1.0f < b.y1 && b.y0 + 1.0f < a.y1;
}

/** The highlight goes around the row under the one cursor, clear of the slots, and around nothing else. */
static void check_bar(int count)
{
    int bars = 0;
    for (int i = 1; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        TEST_CHECK(!node->round); /* every bar is the flat one of the theme */
        if (node->bar == MWUI_BAR_NONE)
            continue;
        TEST_CHECK(node->bar == MWUI_BAR_STANDS && node->id == PlayerSelect_Focus(PlayerSelect_Active()));
        for (int other = 1; other < count; ++other)
            TEST_CHECK(boxes[other].node->kind != MWUI_FILL || !boxes[other].node->rgb || !cross(boxes[i].rect, boxes[other].rect));
        ++bars;
    }
    TEST_CHECK(bars == 1);
}

/** Checks the solved page: every line of words stands inside the steel, clear of every slot, and over CONTINUE and GO BACK, which stand
 * where they do on every page. */
static void check_places(int count)
{
    int actions = 0;
    check_bar(count);
    for (int i = 1; i < count; ++i) {
        check_plain(&boxes[i]);
        const MwuiNode *node = boxes[i].node;
        const MwuiRect r = boxes[i].rect;
        if (!node->text_key || node->kind == MWUI_IMAGE)
            continue;
        TEST_CHECK(r.x0 >= STEEL_MIDDLE - STEEL_WIDE_HALF - 1.0f && r.x1 <= STEEL_MIDDLE + STEEL_WIDE_HALF + 1.0f);
        const float middle = 0.5f * (r.y0 + r.y1);
        const bool on = !strcmp(node->text_key + 1, "CONTINUE"), off = !strcmp(node->text_key + 1, "GO BACK");
        actions += on || off;
        if (on || off)
            TEST_CHECK(near_px(middle, on ? STEEL_CONTINUE : STEEL_GO_BACK));
        else
            TEST_CHECK(middle <= STEEL_CONTINUE - STEEL_ACTIONS_CLEAR + 1.0f && r.y0 >= 200.0f);
        for (int other = 1; other < count; ++other)
            TEST_CHECK(boxes[other].node->kind != MWUI_FILL || !boxes[other].node->rgb || !cross(r, boxes[other].rect));
    }
    TEST_CHECK(actions == 2);
}

/** At every count of players and on every turn the page draws with the art and the fonts of the cartridge, each part in its place. */
static void every_count_is_plain_and_apart(void)
{
    share("shared.mpk", card);
    for (int players = 1; players <= PLAYER_SELECT_MOST; ++players) {
        TEST_CHECK(PlayerSelect_Begin(players) == MOTECH_OK);
        for (int player = 0; player < players; ++player) {
            check_places(solve());
            PlayerSelect_State()->panel[player].phase = PLAYER_NAMING;
            check_places(solve());
            PlayerSelect_Ready(player, player < 2 ? player : PLAYER_PICK_GUEST);
        }
        TEST_CHECK(PlayerSelect_AllReady());
        check_places(solve());
    }
}

/** Answers no words. */
static const char *no_words(void *user, const char *key)
{
    (void)user;
    (void)key;
    return "";
}

/** Every row stays in an odd window shape. */
static void every_count_fits_odd_windows(void)
{
    static const float windows[][2] = {{2000, 1098}, {1337, 777}, {419, 1999}, {1440, 1080}, {3440, 1440}};
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
        const float width = windows[w][0], height = windows[w][1];
        for (int players = 1; players <= PLAYER_SELECT_MOST; ++players) {
            TEST_CHECK(PlayerSelect_Begin(players) == MOTECH_OK);
            const MwuiNode *root = PlayerSelect_Build(nullptr, nullptr);
            const int count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, width, height}, SCALE_1080 * height / 1080.0f,
                                          boxes, UI_SCENE_MAX_BOXES);
            TEST_CHECK(count > 0);
            for (int i = 0; i < count; ++i) {
                const MwuiRect r = boxes[i].rect;
                const bool sized = r.x1 > r.x0 && r.y1 > r.y0;
                TEST_CHECK(!boxes[i].focusable || !sized || (r.x0 >= 0 && r.y0 >= 0 && r.x1 <= width && r.y1 <= height));
            }
        }
    }
}

/** Plays no cue. */
static int silent(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

/** The steel slides in and out as two doors, and stands still from one turn to the next. */
static void doors_open_and_shut(void)
{
    share("shared.mpk", card);
    open_page(0, 4);
    TEST_CHECK(!UI_SceneSettled(UI_LAYER_MENU));
    int opening = 0;
    for (; !UI_SceneSettled(UI_LAYER_MENU) && opening < 1000; ++opening)
        TEST_CHECK(UI_ScreenStep(MENU_STEP, silent) == MOTECH_OK);
    TEST_CHECK(opening > 1 && opening < 1000);
    TEST_CHECK(press(0, 0) == MOTECH_OK && PlayerSelect_Active() == 1 && UI_SceneSettled(UI_LAYER_MENU));
    TEST_CHECK(back(1) == MOTECH_OK && PlayerSelect_Active() == 0 && UI_SceneSettled(UI_LAYER_MENU));
    TEST_CHECK(back(0) == MOTECH_OK && !UI_SceneSettled(UI_LAYER_MENU));
    int closing = 0;
    for (; !UI_SceneSettled(UI_LAYER_MENU) && closing < 1000; ++closing)
        TEST_CHECK(UI_ScreenStep(MENU_STEP, silent) == MOTECH_OK);
    TEST_CHECK(closing > 1 && closing < 1000 && UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN);
}

/** A broken state builds no page. */
static void broken_state_is_refused(void)
{
    PlayerSelectState *state = PlayerSelect_State();
    TEST_CHECK(PlayerSelect_Begin(2) == MOTECH_OK);
    const PlayerSelectState good = *state;
    for (int broken = 0; broken < 10; ++broken) {
        *state = good;
        PlayerSelectPanel *panel = &state->panel[1];
        switch (broken) {
        case 0:
            state->players = PLAYER_SELECT_MOST + 1;
            break;
        case 1:
            state->players = 0;
            break;
        case 2:
            panel->cursor = (int)COM_PAKNAME_LETTERS;
            break;
        case 3:
            panel->row = PLAYER_ROW_COUNT;
            break;
        case 4:
            panel->top = -1;
            break;
        case 5:
            memset(panel->name, 'A', sizeof panel->name);
            break;
        case 6:
            state->turn = 3;
            break;
        case 7:
            panel->phase = PLAYER_READY; /* before the turn has come */
            break;
        case 8:
            panel->pick = PAK_PLAYERS;
            break;
        default:
            memset(panel->pak.name[PAK_PLAYERS - 1], 'A', sizeof panel->pak.name[0]);
            break;
        }
        TEST_CHECK(PlayerSelect_Build(nullptr, nullptr) == nullptr);
    }
    *state = good;
}

/**
 * A player goes back into its own profile of the card file and nothing else changes. Another card, another name, an empty slot
 * and a card with no players are refused and stay as they are.
 */
static void player_saves_to_its_card(void)
{
    static uint8_t image[IN_CPAK_BYTES], before[IN_CPAK_BYTES], blank[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES], again[IN_PAKFMT_PLAYER_BYTES];
    size_t size = 0;
    Profile player;
    put_file("walk.bin", container, sizeof container);
    plug(1, "walk.bin", nullptr);
    TEST_CHECK(Pak_CardRead(1, before) == MOTECH_OK && Pak_PlayersRead(before, 0, packet) == MOTECH_OK);
    memcpy(&player, packet + PROFILE_BYTES, sizeof player);
    player.levelFlags[0][0] = 0x15;
    player.times[7] = 90;
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_OK);
    memcpy(packet + PROFILE_BYTES, &player, sizeof player);

    /* The bytes are in the file, behind the DexDrive header, and read back after the cards are dropped from memory. */
    const uint8_t *file = InTest_File("walk.bin", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && !memcmp(file, container, IN_CPAK_DEX_HEADER));
    memcpy(image, file + IN_CPAK_DEX_HEADER, sizeof image);
    TEST_CHECK(Pak_PlayersRead(image, 0, again) == MOTECH_OK && !memcmp(again, packet, PROFILE_BYTES + sizeof player));
    PakPlayers list;
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    Pak_PlayersList(1, &list);
    TEST_CHECK(!strcmp(list.name[1], "BETA"));

    TEST_CHECK(Pak_CardRead(1, before) == MOTECH_OK);
    Profile other = player;
    other.name[0] = 'Z';
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    other = player;
    other.time = 99; /* the number of another card */
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    TEST_CHECK(Pak_CardRead(1, image) == MOTECH_OK && !memcmp(image, before, sizeof image));
    TEST_CHECK(Pak_PlayerSave(IN_PAK_SLOTS, 1, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, PAK_PLAYERS, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, 1, nullptr) == MOTECH_ERR_INVALID);
    IN_CpakFormat(blank);
    plug(1, "walk.bin", blank);
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(Pak_PlayerRead(1, 0, nullptr) == MOTECH_ERR_INVALID && Pak_PlayerRead(1, -1, image) == MOTECH_ERR_INVALID);
}

/** Writes a player with progress to a place of the shared pak and gives its record. */
static void make_progress(int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    Profile player;
    TEST_CHECK(Pak_PlayerRead(0, place, record) == MOTECH_OK);
    memcpy(&player, record, sizeof player);
    player.levelFlags[0][0] = 0x15;
    player.times[7] = 90;
    player.unlockFlags[0] = 0x7F;
    player.wins = (typeof(player.wins))(place + 3);
    memcpy(record, &player, sizeof player);
    TEST_CHECK(Pak_PlayerSave(0, place, record) == MOTECH_OK);
}

/** Reads the packet of a note from the card file alone, which holds only what was saved and sealed. */
static void file_packet(const char *path, int which, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    size_t size = 0;
    const uint8_t *file = InTest_File(path, &size);
    TEST_CHECK(file && size == sizeof image);
    memcpy(image, file, sizeof image);
    TEST_CHECK(IN_CpakOk(image) && Pak_PlayersRead(image, Pak_PlayersFind(image, which), packet) == MOTECH_OK);
}

/** Fills a new pak with six players, who take two notes, and puts a card number into both. */
static void six_players(const char *path)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    int place = 0;
    IN_CpakFormat(image);
    share(path, image);
    for (int i = 0; i < 6; ++i) {
        const char name[3] = {'P', (char)('1' + i), '\0'};
        TEST_CHECK(Pak_PlayerCreate(0, utf8(name), &place) == MOTECH_OK && place == i);
    }
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK);
    for (int which = 0; which < 2; ++which) {
        const int note = Pak_PlayersFind(image, which);
        TEST_CHECK(Pak_PlayersRead(image, note, packet) == MOTECH_OK);
        for (int i = 0; i < PAK_NOTE_PLAYERS; ++i)
            packet[(size_t)i * PROFILE_BYTES + 11] = 42;
        packet[IN_PAKFMT_PLAYER_CRC_BYTES + 3] = 42;
        TEST_CHECK(Pak_PlayersWrite(image, note, packet) == MOTECH_OK);
    }
    TEST_CHECK(Pak_CardWrite(0, image) == MOTECH_OK);
}

/** A new name changes the eight bytes of the name in the sealed card file and nothing else, in the first note and in a further one. */
static void rename_keeps_the_record(void)
{
    static const uint8_t accents[COM_PAKNAME_BYTES] = {'Z', 'O', 'h'};
    uint8_t before[IN_PAKFMT_PLAYER_BYTES], after[IN_PAKFMT_PLAYER_BYTES], record[IN_PAKFMT_PROFILE_BYTES];
    static const int places[] = {1, 5};
    six_players("rename.mpk");
    for (size_t i = 0; i < sizeof places / sizeof places[0]; ++i) {
        const int place = places[i], which = place / PAK_NOTE_PLAYERS;
        make_progress(place, record);
        file_packet("rename.mpk", which, before);
        TEST_CHECK(Pak_PlayerRename(0, place, utf8("ZO\u00CB")) == MOTECH_OK);
        file_packet("rename.mpk", which, after);
        memcpy(before + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES, accents, sizeof accents);
        TEST_CHECK(!memcmp(before, after, IN_PAKFMT_PLAYER_CRC_BYTES + 4)); /* all but the checksum, which has to change */
        memcpy(record, accents, sizeof accents);
        TEST_CHECK(Pak_PlayerSave(0, place, record) == MOTECH_OK); /* a player seated under the new name saves to the place */
    }
    PakPlayers list;
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    Pak_PlayersList(0, &list);
    TEST_CHECK(list.count == 6 && !strcmp(list.name[1], "ZO\u00CB") && !strcmp(list.name[5], "ZO\u00CB") && !strcmp(list.name[0], "P1"));

    /* A refused name, place or pak changes nothing. */
    file_packet("rename.mpk", 0, before);
    TEST_CHECK(Pak_PlayerRename(0, 0, utf8("")) == MOTECH_ERR_INVALID && Pak_PlayerRename(0, 0, utf8("ABCDEFGH")) == MOTECH_ERR_FULL);
    TEST_CHECK(Pak_PlayerRename(0, 0, utf8("\u00F9")) == MOTECH_ERR_FORMAT && Pak_PlayerRename(0, 7, utf8("A")) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(Pak_PlayerRename(0, 9, utf8("A")) == MOTECH_ERR_NOT_FOUND && Pak_PlayerRename(0, -1, utf8("A")) == MOTECH_ERR_INVALID);
    TEST_CHECK(Pak_PlayerRename(0, PAK_PLAYERS, utf8("A")) == MOTECH_ERR_INVALID && Pak_PlayerRename(IN_PAK_SLOTS, 0, utf8("A")) == MOTECH_ERR_INVALID);
    file_packet("rename.mpk", 0, after);
    TEST_CHECK(!memcmp(before, after, sizeof before));
    plug(0, IN_PAK_UNPLUGGED, nullptr);
    TEST_CHECK(Pak_PlayerRename(0, 0, utf8("A")) == MOTECH_ERR_NOT_FOUND);
}

/** A deleted player leaves a blank place in the sealed card file, which the next new player takes. The others stay. */
static void delete_frees_the_place(void)
{
    uint8_t before[IN_PAKFMT_PLAYER_BYTES], after[IN_PAKFMT_PLAYER_BYTES], record[IN_PAKFMT_PROFILE_BYTES];
    int place = -1;
    six_players("delete.mpk");
    make_progress(1, record);
    make_progress(2, record);
    file_packet("delete.mpk", 0, before);
    TEST_CHECK(Pak_PlayerDelete(0, 1) == MOTECH_OK);
    file_packet("delete.mpk", 0, after);
    in_pakfmt_profile_blank(before + PROFILE_BYTES);
    TEST_CHECK(!memcmp(before, after, IN_PAKFMT_PLAYER_CRC_BYTES + 4));
    TEST_CHECK(Pak_PlayerRead(0, 1, record) == MOTECH_ERR_NOT_FOUND && Pak_PlayerDelete(0, 1) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(Pak_PlayerDelete(0, 5) == MOTECH_OK);

    PakPlayers list;
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    Pak_PlayersList(0, &list);
    TEST_CHECK(list.count == 4 && list.room && list.name[1][0] == '\0' && list.name[5][0] == '\0' && !strcmp(list.name[4], "P5"));
    TEST_CHECK(Pak_PlayerCreate(0, utf8("NEW"), &place) == MOTECH_OK && place == 1);
    TEST_CHECK(Pak_PlayerRead(0, 1, record) == MOTECH_OK && record[11] == 42); /* a new player belongs to the card again */

    TEST_CHECK(Pak_PlayerDelete(0, -1) == MOTECH_ERR_INVALID && Pak_PlayerDelete(0, PAK_PLAYERS) == MOTECH_ERR_INVALID);
    TEST_CHECK(Pak_PlayerDelete(-1, 0) == MOTECH_ERR_INVALID && Pak_PlayerDelete(0, 12) == MOTECH_ERR_NOT_FOUND);
    plug(0, IN_PAK_UNPLUGGED, nullptr);
    TEST_CHECK(Pak_PlayerDelete(0, 0) == MOTECH_ERR_NOT_FOUND);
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
 * a file of the wrong size are no Controller Pak on both.
 */
static void bad_paks_are_refused_alike(void)
{
    static uint8_t noise[IN_CPAK_BYTES], no_id[IN_CPAK_BYTES], no_index[IN_CPAK_BYTES];
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    PakPlayers list;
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
        IN_PakHealth health;
    } slots[] = {{"walk.bin", card, sizeof card, IN_PAK_READY},         {"", nullptr, 0, IN_PAK_ABSENT},
                 {"folder", nullptr, 0, IN_PAK_UNUSABLE},               {"walk.bin", noise, sizeof noise, IN_PAK_UNUSABLE},
                 {"walk.bin", no_id, sizeof no_id, IN_PAK_UNUSABLE},    {"walk.bin", no_index, sizeof no_index, IN_PAK_UNUSABLE},
                 {"walk.bin", card, sizeof card - 1, IN_PAK_UNUSABLE}};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        if (slots[i].bytes)
            put_file(slots[i].path, slots[i].bytes, slots[i].size);
        set_card(1, slots[i].path);
        (void)IN_PakReload(1);
        TEST_CHECK(IN_PakCheck(1) == slots[i].health);
        Pak_PlayersList(1, &list);
        TEST_CHECK((list.condition == PAK_USABLE) == (slots[i].health == IN_PAK_READY));
        TEST_CHECK((list.condition == PAK_UNPLUGGED) == (slots[i].health == IN_PAK_ABSENT));
    }
    TEST_CHECK(IN_PakCheck(-1) == IN_PAK_ABSENT && IN_PakCheck(IN_PAK_SLOTS) == IN_PAK_ABSENT);
    set_card(1, "");
    TEST_CHECK(IN_PakInit(cvars, file_fs) == MOTECH_OK);
}

/**
 * Runs the tests in order.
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
    UI_ScreensPak();
    static const int around[] = {HEADCOUNT_SCREEN, MATCH_SCREEN_MODE};
    for (size_t i = 0; i < sizeof around / sizeof around[0]; ++i)
        TEST_CHECK(UI_ScreenRegister(&(UI_ScreenDef){.owner = around[i], .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                                     .name = "A page around", .type = &UI_SCREEN_MENU, .build = empty_page,
                                                     .text = no_words}) == MOTECH_OK);
    dexdrive_is_byte_exact();
    players_edit_through_the_checksum();
    first_note_takes_any_extension();
    pak_holds_sixteen();
    open_shelf();
    one_player_has_the_list();
    guest_beside_a_working_pak();
    trial_asks_for_a_new_game();
    run_goes_on_with_anyone();
    players_take_turns();
    writes_go_to_their_own_place();
    guests_have_no_pak();
    everyone_reads_the_shared_pak();
    every_count_takes_turns();
    honors_shows_player_1();
    long_list_scrolls();
    eight_names_are_capped_alike();
    accents_go_to_the_pak_and_back();
    file_names_keep_their_letters();
    create_types_a_name();
    keyboard_types_for_the_turn();
    every_count_is_plain_and_apart();
    every_count_fits_odd_windows();
    doors_open_and_shut();
    broken_state_is_refused();
    player_saves_to_its_card();
    rename_keeps_the_record();
    delete_frees_the_place();
    bad_paks_are_refused_alike();
    IN_Shutdown();
    InTest_Destroy();
    printf("player select passed\n");
    return 0;
}
