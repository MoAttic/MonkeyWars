/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: the card
 * loads and saves byte for byte, every page wears the steel frame of the cartridge archive with nothing in the corners and
 * draws only the words of its two menu fonts at one scale and the icons of its Controller Pak, the
 * menu loads and creates players, the pak tools import and export a pak and delete players, the notes of a full pak are
 * managed, a damaged pak is repaired after a question, and the boot probe and the pages say the same of a slot with no usable
 * card.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "in_cpak.h"
#include "in_life.h"
#include "motech/engine.h"
#include "in_pak.h"
#include "in_pak_shelf.h"
#include "in_pakfmt.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/archive_art.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

enum { PLAYER_NOTE_FIRST_PAGE = 5, PROFILE_BYTES = 400 };

/* The profiles of the game, which a trial loads the chosen player into. */
struct Profile g_localPlayerProfiles[4];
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

/** The window the pages are solved in, and the design scale of a page at that size. */
static const MwuiRect window_1080 = {0.0f, 0.0f, 1920.0f, 1080.0f};
#define SCALE_1080 4.5f

static MwuiBox boxes[UI_SCENE_MAX_BOXES];

/**
 * Builds and solves the page now up in a 1920 by 1080 window.
 * @param focus Receives the focused row.
 * @return The box count.
 */
static int solve(int *focus)
{
    const MwuiNode *root = Pak_PageBuild(nullptr, focus);
    TEST_CHECK(root && root->kind == MWUI_PAGE && root->square);
    const int count = mwui_layout(root, mwui_theme_shared(), window_1080, SCALE_1080, boxes, UI_SCENE_MAX_BOXES);
    TEST_CHECK(count > 0);
    return count;
}

/**
 * Tells whether a line of the page now up reads these words.
 * @param words The words.
 * @return True when a node of the page holds them.
 */
static bool shows(const char *words)
{
    int focus = 0;
    const int count = solve(&focus);
    for (int i = 0; i < count; ++i) {
        const char *key = boxes[i].node->kind == MWUI_IMAGE ? nullptr : boxes[i].node->text_key;
        if (key && key[0] == MWUI_LITERAL_PREFIX && !strcmp(key + 1, words))
            return true;
    }
    return false;
}

/**
 * Gives the row the page now up stands on.
 * @return The row.
 */
static int focused(void)
{
    int focus = 0;
    (void)solve(&focus);
    return focus;
}

/**
 * Sends one action of a seat to the page now up.
 * @return The status of G_MenuPakAction.
 */
static int act(MwuiActionKind kind, int id, int delta, int seat)
{
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta, .seat = seat};
    return G_MenuPakAction(Pak_PageOwner(Pak_State()->page), &action);
}

/**
 * Clicks the row with an id on the page now up, as UI_ScreenInput does after the pointer solved it.
 * @param id The row id.
 * @return The status of G_MenuPakAction.
 */
static int click(int id)
{
    int focus = 0;
    const int count = solve(&focus);
    for (int i = 0; i < count; ++i) {
        if (boxes[i].node->id != id || !boxes[i].focusable || boxes[i].node->disabled)
            continue;
        const float x = (boxes[i].rect.x0 + boxes[i].rect.x1) * 0.5f;
        const float y = (boxes[i].rect.y0 + boxes[i].rect.y1) * 0.5f;
        TEST_CHECK(mwui_hit(boxes, count, x, y) == id);
        return act(MWUI_ACT_ACTIVATE, id, 0, 0);
    }
    TEST_CHECK(!"the row is not on the page");
    return MOTECH_ERR_NOT_FOUND;
}

/** Moves the cursor of the page now up to a row. */
static void stand_on(int id)
{
    TEST_CHECK(act(MWUI_ACT_FOCUS, id, 0, 0) == MOTECH_OK);
}

/**
 * Puts a card file in a slot and loads it.
 * @param slot Zero based slot.
 * @param path File name.
 * @param bytes The card, or nullptr for the file as it is.
 */
static void seat_card(int slot, const char *path, const uint8_t *bytes)
{
    if (bytes)
        put_file(path, bytes, IN_CPAK_BYTES);
    set_card(slot, path);
    (void)IN_PakReload(slot);
}

/**
 * Opens the pages at the menu, as the game does.
 * @param trial_seat The seat of a one player trial, or -1 for the pages of the main menu.
 */
static void open_pages(int trial_seat)
{
    UI_ScreenReset();
    if (trial_seat < 0)
        Pak_Begin();
    else
        Pak_BeginTrials(trial_seat);
    TEST_CHECK(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK);
}

/**
 * Gives the box of a half of the frame, which stands while the contents come and go.
 * @return The box, or nullptr.
 */
static const MwuiRect *half(int count, const char *key)
{
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        if (node->kind == MWUI_IMAGE && node->stays && node->part.h == 114.0f && !strcmp(node->text_key, key))
            return &boxes[i].rect;
    }
    return nullptr;
}

/** Tells whether two pixel positions are within a pixel. */
static bool near_px(float a, float b)
{
    return a - b <= 1.0f && b - a <= 1.0f;
}

/**
 * Every page wears the frame: the bar over the full width, the square in the middle, the boxed icon outside above it and no
 * word, row or icon beside the square.
 */
static void every_page_wears_the_frame(void)
{
    PakState *state = Pak_State();
    seat_card(0, "walk.bin", card);
    open_pages(-1);
    for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
        int focus = 0;
        state->page = (PakPage)page;
        state->focus = 0;
        (void)snprintf(state->message, sizeof state->message, "A MESSAGE");
        const int count = solve(&focus);
        TEST_CHECK(focus != 0 && mwui_focus_first(boxes, count) != 0);
        /* The two halves meet in the middle, and their steel square is 59 pixels of the picture wide on each side. */
        const MwuiRect *left = half(count, UI_ART_PAK_FRAME_LEFT), *right = half(count, UI_ART_PAK_FRAME_RIGHT);
        TEST_CHECK(left && right && near_px(left->x1, 960.0f) && near_px(right->x0, 960.0f));
        TEST_CHECK(left->x0 <= 0.0f && right->x1 >= 1920.0f && near_px(left->x0 + right->x1, 1920.0f));
        TEST_CHECK(near_px(left->y0, 176.0f) && near_px(left->y1, 1024.0f) && near_px(right->y1, 1024.0f));
        const float steel = 59.0f * (right->y1 - right->y0) / 114.0f;
        const MwuiRect frame = {960.0f - steel, left->y0, 960.0f + steel, left->y1};
        static const char *const icons[] = {UI_ART_PAK_CARD, UI_ART_PAK_LOAD,   UI_ART_PAK_CREATE,
                                            UI_ART_PAK_DELETE, UI_ART_PAK_MANAGE};
        int emblems = 0;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            const MwuiRect r = boxes[i].rect;
            for (size_t k = 0; node->kind == MWUI_IMAGE && k < sizeof icons / sizeof icons[0]; ++k)
                emblems += !strcmp(node->text_key, icons[k]) && near_px(r.y0, 30.0f) && r.y1 < frame.y0 &&
                           near_px(r.x0 + r.x1, 1920.0f);
            const bool words = (node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON) && node->text_key;
            TEST_CHECK(!words || (r.x0 >= frame.x0 && r.x1 <= frame.x1 && r.y0 >= frame.y0 && r.y1 <= frame.y1));
        }
        TEST_CHECK(emblems == 1);
    }
}

/** The pixels of a 1080 line window in one pixel of the archive, and the lines of a glyph box of its menu font. */
#define ARCHIVE_PX (4.5f * 320.0f / 284.0f)
#define MENU_FONT_LINES 10.0f

/** Tells whether a picture is one the Controller Pak pages of the cartridge draw, by its record. */
static bool is_pak_art(const char *key)
{
    static const char *const art[] = {UI_ART_PAK_FRAME_LEFT, UI_ART_PAK_FRAME_RIGHT, UI_ART_PAK_GLOW_LEFT, UI_ART_PAK_GLOW_RIGHT,
                                      UI_ART_SCANLINE,       UI_ART_PAK_CARD,        UI_ART_PAK_LOAD,      UI_ART_PAK_CREATE,
                                      UI_ART_PAK_DELETE,     UI_ART_PAK_MANAGE,      UI_ART_BUTTON_A,
                                      UI_ART_ARROWS_UPRIGHT, UI_ART_ARROW_LEFT,      UI_ART_ARROW_RIGHT};
    for (size_t i = 0; i < sizeof art / sizeof art[0]; ++i)
        if (!strcmp(key, art[i]))
            return true;
    return false;
}

/** Checks one box of a page: words at the scale of the archive in one of its menu fonts, a picture of the cartridge or the
 * shade over the rock, and no line, box or light of its own. */
static void check_plain(const MwuiBox *box)
{
    const MwuiNode *node = box->node;
    TEST_CHECK(node->kind != MWUI_FILL || (node->stays && node->fade_down && !node->gold && !node->rgb));
    TEST_CHECK(node->kind != MWUI_IMAGE || is_pak_art(node->text_key));
    if (node->kind == MWUI_IMAGE || !node->text_key)
        return;
    TEST_CHECK(node->bare && node->letters == 0.0f && !node->bold && !node->plain);
    TEST_CHECK(node->bank == (node->thin ? UI_FONT_STYLE_THIN_GOLD : UI_FONT_STYLE_NORMAL));
    /* A box lower than the glyph box would shrink the words. */
    TEST_CHECK(box->rect.y1 - box->rect.y0 >= MENU_FONT_LINES * ARCHIVE_PX);
}

/** Every page of every use draws only what the cartridge draws there: its fonts at one scale, its icons and its steel. */
static void every_page_is_plain(void)
{
    PakState *state = Pak_State();
    for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
        for (int use = 0; use <= PAK_ASK_REPAIR; ++use) {
            int focus = 0;
            state->page = (PakPage)page;
            state->focus = 0;
            state->ask = (PakAsk)use;
            state->notice = (PakNotice)(use % (PAK_NOTICE_FULL + 1));
            const int count = solve(&focus);
            for (int i = 1; i < count; ++i)
                check_plain(&boxes[i]);
        }
    }
}

/** Every picture of every page is a record of the cartridge archive, which the importer names by four digits. */
static void every_picture_is_a_record(void)
{
    PakState *state = Pak_State();
    for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
        int focus = 0;
        state->page = (PakPage)page;
        state->focus = 0;
        const int count = solve(&focus);
        for (int i = 0; i < count; ++i) {
            const char *key = boxes[i].node->text_key;
            TEST_CHECK(boxes[i].node->kind != MWUI_IMAGE || (strlen(key) == 4 && strspn(key, "0123456789") == 4));
        }
    }
}

/** Every focusable row stays in an odd window shape. */
static void every_page_fits_odd_windows(void)
{
    static const float windows[][2] = {{2000, 1098}, {1337, 777}, {419, 1999}, {1440, 1080}};
    PakState *state = Pak_State();
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
        const float width = windows[w][0], height = windows[w][1];
        for (int page = 0; page < PAK_PAGE_COUNT; ++page) {
            int focus = 0;
            state->page = (PakPage)page;
            state->focus = 0;
            const MwuiNode *root = Pak_PageBuild(nullptr, &focus);
            const int count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, width, height},
                                          SCALE_1080 * height / 1080.0f, boxes, UI_SCENE_MAX_BOXES);
            TEST_CHECK(count > 0);
            for (int i = 0; i < count; ++i) {
                const MwuiRect r = boxes[i].rect;
                const bool sized = r.x1 > r.x0 && r.y1 > r.y0;
                TEST_CHECK(!boxes[i].focusable || !sized || (r.x0 >= 0 && r.y0 >= 0 && r.x1 <= width && r.y1 <= height));
            }
        }
    }
}

/** Opens the pak tools from the menu. */
static void open_tools(void)
{
    TEST_CHECK(click(PAK_ID_TOOLS) == MOTECH_OK && Pak_State()->page == PAK_PAGE_TOOLS);
}

/** Checks that up and down walk these rows of the page now up in this order. */
static void walks(const int *order, size_t rows)
{
    int focus = 0;
    const int count = solve(&focus);
    TEST_CHECK(focus == order[0]);
    for (size_t i = 0; i + 1 < rows; ++i) {
        TEST_CHECK(mwui_focus_step(boxes, count, order[i], MWUI_DIR_DOWN) == order[i + 1]);
        TEST_CHECK(mwui_focus_step(boxes, count, order[i + 1], MWUI_DIR_UP) == order[i]);
    }
}

/** The menu shows the players of the pak and Create Player over Back and Pak Tools, and nothing of the tools. */
static void menu_is_player_loading(void)
{
    seat_card(0, "walk.bin", card);
    open_pages(-1);
    static const char *const words[] = {"LOAD PLAYERS", "ALPHA", "BETA", "CREATE PLAYER", "BACK", "PAK TOOLS"};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        TEST_CHECK(shows(words[i]));
    static const char *const gone[] = {"<EMPTY>",  "PLAYER 1",   "CONTINUE",   "IMPORT PAK",     "EXPORT PAK",
                                       "MANAGE",   "CREATE PAK", "COPY PLAYERS", "DELETE PLAYERS"};
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; ++i)
        TEST_CHECK(!shows(gone[i]));
    static const int order[] = {PAK_ID_ROW, PAK_ID_ROW + 1, PAK_ID_CREATE, PAK_ID_BACK};
    walks(order, sizeof order / sizeof order[0]);
    int focus = 0;
    const int count = solve(&focus);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_BACK, MWUI_DIR_RIGHT) == PAK_ID_TOOLS);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_TOOLS, MWUI_DIR_LEFT) == PAK_ID_BACK);
    const MwuiAction stranger = {.kind = MWUI_ACT_ACTIVATE, .id = 999};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &stranger) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(G_MenuPakAction(7, &stranger) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && Pak_State()->finished);
}

/** Pak Tools opens over the menu with import, export and delete, and Back returns to the row it was opened from. */
static void tools_open_and_leave(void)
{
    PakState *state = Pak_State();
    seat_card(0, "walk.bin", card);
    open_pages(-1);
    open_tools();
    TEST_CHECK(shows("PAK TOOLS") && shows("IMPORT PAK") && shows("EXPORT PAK") && shows("DELETE PLAYERS") && shows("BACK"));
    TEST_CHECK(!shows("ALPHA") && !Pak_Can(PAK_ID_EXPORT)); /* no program is bound to write a file */
    static const int order[] = {PAK_ID_IMPORT, PAK_ID_DELETE, PAK_ID_BACK};
    walks(order, sizeof order / sizeof order[0]);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && state->page == PAK_PAGE_MENU && focused() == PAK_ID_TOOLS);
    open_tools();
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK && state->page == PAK_PAGE_MENU && !state->finished);
}

static uint8_t exported[IN_CPAK_BYTES];
static int export_status, exports;

/** Stands in for the save dialog of the program. */
static int fake_export(const uint8_t *image, size_t bytes)
{
    TEST_CHECK(bytes == sizeof exported);
    memcpy(exported, image, sizeof exported);
    ++exports;
    return export_status;
}

/** Export hands the card of the controller to the program byte for byte, and says when it could not be written. */
static void export_writes_the_pak(void)
{
    PakState *state = Pak_State();
    seat_card(0, "walk.bin", card);
    Pak_HostSet(&(PakHost){.export_card = fake_export});
    open_pages(-1);
    open_tools();
    export_status = MOTECH_OK;
    TEST_CHECK(click(PAK_ID_EXPORT) == MOTECH_OK && exports == 1 && state->page == PAK_PAGE_TOOLS);
    TEST_CHECK(!memcmp(exported, card, sizeof card));
    export_status = MOTECH_ERR_IO;
    TEST_CHECK(click(PAK_ID_EXPORT) == MOTECH_ERR_IO && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(shows("THE CONTROLLER PAK COULD") && shows("NOT BE EXPORTED"));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_TOOLS);
    Pak_HostSet(nullptr);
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

/** A press on a player of the menu seats it on its controller and closes the pages. */
static void load_seats_a_player(void)
{
    seat_card(0, "walk.bin", card);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    open_pages(-1);
    TEST_CHECK(!Pak_Can(PAK_ID_ROW + 2) && focused() == PAK_ID_ROW);
    TEST_CHECK(click(PAK_ID_ROW + 1) == MOTECH_OK && Pak_State()->finished);
    TEST_CHECK(!memcmp(g_localPlayerProfiles[0].name, "BETA", 5) && g_localPlayerProfiles[0].owner == 1);
}

/** Stands in for the page of the players of a Trial, whose words the game gives. */
static const MwuiNode *players_page(void *page, int *focus_id)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "=BACK"}};
    static const MwuiNode root = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    (void)page;
    *focus_id = 1;
    return &root;
}

/** Gives that page no words of its own. */
static const char *players_words(void *page, const char *key)
{
    (void)page;
    return key;
}

/** Back from the pages of a trial, on the pad or on the row, opens the players of the Trial again. */
static void trials_go_back(void)
{
    const UI_ScreenDef players = {.owner = TRIALS_OWNER_PLAYERS, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                  .name = "Trial players", .build = players_page, .text = players_words,
                                  .type = &UI_SCREEN_MENU};
    TEST_CHECK(UI_ScreenRegister(&players) == MOTECH_OK);
    open_pages(0);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_PLAYERS);
    open_pages(0);
    const MwuiAction back = {.kind = MWUI_ACT_BACK};
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &back) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_PLAYERS);
    open_pages(-1);
    TEST_CHECK(G_MenuPakAction(PAK_OWNER_PAGES, &back) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1);
}

/** A trial offers Continue, and a loaded player goes on to the new game page. */
static void trials_go_on(void)
{
    PakState *state = Pak_State();
    selection_status = MOTECH_ERR_NOT_FOUND;
    selections = 0;
    seat_card(1, "walk.bin", card);
    open_pages(1);
    TEST_CHECK(shows("CONTINUE") && !shows("PAK TOOLS") && !Pak_Can(PAK_ID_TOOLS) && state->slot == 1);
    TEST_CHECK(click(PAK_ID_CONTINUE) == MOTECH_ERR_NOT_FOUND && selections == 1 && state->trials);
    selection_status = MOTECH_OK;
    TEST_CHECK(click(PAK_ID_CONTINUE) == MOTECH_OK && selections == 2 && !state->trials);

    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    open_pages(1);
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW, 0, 1) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_MENU);
    UI_ScreensTitle();
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW, 0, 1) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_NEW_GAME);
    TEST_CHECK(!memcmp(g_localPlayerProfiles[0].name, "ALPHA", 6) && g_localPlayerProfiles[0].player == 1);

    /* The card goes away while its players are listed. */
    open_pages(1);
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW, 0, 1) == MOTECH_ERR_NOT_FOUND && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(shows("THE PLAYER COULD NOT BE") && shows("LOADED"));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_MENU && state->unusable);
}

/** The pages show one seat with no Continue. A player loaded there takes the seat of the trial: the one player of a one player
 * trial whichever controller holds the pak, and the player of that controller in a two player trial. */
static void trials_change_player(void)
{
    static const struct {
        int mode, seat;
    } cases[] = {{1, 0}, {2, 1}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
        memset(&g_gameSettings, 0, sizeof g_gameSettings);
        g_gameSettings.controllerMode = (u8)cases[i].mode;
        for (int seat = 0; seat < cases[i].mode; ++seat)
            g_gameSettings.playerSettings[seat].enabled = 1;
        seat_card(1, "walk.bin", card);
        open_pages(-1);
        TEST_CHECK(Pak_SeatShow(1) == MOTECH_OK && !shows("CONTINUE"));
        TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW, 0, 1) == MOTECH_OK && Pak_State()->finished);
        const struct Profile *seated = &g_localPlayerProfiles[cases[i].seat];
        TEST_CHECK(!memcmp(seated->name, "ALPHA", 6) && seated->player == 1 && seated->owner == 0);
        TEST_CHECK(g_localPlayerProfiles[1 - cases[i].seat].name[0] == 0);
    }
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
}

/** The order of the name entry runs through all 59 characters and back. */
static void name_order_has_59_letters(void)
{
    char letter = 'A';
    int steps = 0;
    do {
        const char next = Pak_LetterStep(letter, 1);
        TEST_CHECK(Pak_LetterStep(next, -1) == letter);
        letter = next;
        ++steps;
    } while (letter != 'A' && steps < 100);
    TEST_CHECK(steps == 59);
    TEST_CHECK(Pak_LetterStep('Z', 1) == ' ' && Pak_LetterStep('/', 1) == '0' && Pak_LetterStep('@', 1) == 'A');
}

/**
 * Create types a name of seven letters with the four directions, asks, and writes a new player of the cartridge.
 */
static void create_types_and_asks(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Profile player;
    PakState *state = Pak_State();
    IN_CpakFormat(blank);
    seat_card(0, "walk.bin", blank);
    open_pages(-1);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && shows("NEW PLAYER") && shows("A"));
    TEST_CHECK(focused() == PAK_ID_NAME_SLOT && shows("- LETTERS") && shows("- NEXT SLOT") && shows("- DONE"));
    TEST_CHECK(shows("_") && !shows("59 CHARACTERS, THEN A AGAIN"));
    int focus = 0;
    const int count = solve(&focus);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_NAME_SLOT, MWUI_DIR_UP) == PAK_ID_NAME_UP);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_NAME_SLOT, MWUI_DIR_DOWN) == PAK_ID_NAME_DOWN);
    stand_on(PAK_ID_NAME_UP);
    TEST_CHECK(!strcmp(state->name, "B") && focused() == PAK_ID_NAME_SLOT);
    stand_on(PAK_ID_NAME_DOWN);
    stand_on(PAK_ID_NAME_DOWN);
    TEST_CHECK(!strcmp(state->name, "@"));
    TEST_CHECK(click(PAK_ID_NAME_ARROW_UP) == MOTECH_OK && !strcmp(state->name, "A"));
    for (int i = 0; i < 10; ++i)
        TEST_CHECK(act(MWUI_ACT_ADJUST, PAK_ID_NAME_SLOT, 1, 0) == MOTECH_OK);
    TEST_CHECK(state->cursor == 6 && !strcmp(state->name, "AAAAAAA"));
    TEST_CHECK(click(PAK_ID_NAME_ARROW_LEFT) == MOTECH_OK && state->cursor == 5 && focused() == PAK_ID_NAME_SLOT);
    TEST_CHECK(click(PAK_ID_NAME_ARROW_RIGHT) == MOTECH_OK && state->cursor == 6);
    TEST_CHECK(act(MWUI_ACT_ADJUST, PAK_ID_NAME_SLOT, -1, 0) == MOTECH_OK && state->cursor == 5);
    stand_on(PAK_ID_NAME_UP);
    TEST_CHECK(!strcmp(state->name, "AAAAABA"));

    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_ASK && state->ask == PAK_ASK_CREATE);
    TEST_CHECK(shows("CREATE NEW PLAYER") && shows("AAAAABA") && !shows("ALPHA") && focused() == PAK_ID_NO);
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && state->page == PAK_PAGE_NAME && !strcmp(state->name, "AAAAABA"));
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_NAME_SLOT, 0, 0) == MOTECH_OK && click(PAK_ID_YES) == MOTECH_OK);
    TEST_CHECK(state->ask == PAK_ASK_ANOTHER && shows("CREATE ANOTHER PLAYER?") && shows("DONE") && focused() == PAK_ID_NO);
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && state->page == PAK_PAGE_MENU && state->players == 1 && shows("AAAAABA"));
    TEST_CHECK(!strcmp(state->profile_names[0], "AAAAABA") && Pak_ProfileRead(0, record) == MOTECH_OK);
    memcpy(&player, record, sizeof player);
    TEST_CHECK(player.player == -1 && player.fresh == 0 && player.levelFlags[0][0] == 0);
    TEST_CHECK(player.achievementFlags[7] == 0xA1 && player.unlockFlags[0] == 0x1D);
    for (size_t level = 0; level < sizeof player.levelProgress; ++level)
        TEST_CHECK(player.levelProgress[level] == 2);
    static const uint8_t settings[5] = {0, 1, 134, 132, 0};
    TEST_CHECK(!memcmp(player.setting, settings, sizeof settings));

    /* A name of spaces alone is no name. */
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && state->profile == 1);
    state->name[0] = ' ';
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_ERR_INVALID && state->page == PAK_PAGE_RESULT);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NAME);
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK && state->page == PAK_PAGE_MENU);
}

/** A pak with no player shows Create Player alone and has none to delete. Four players grey Create Player. */
static void create_follows_the_room(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    PakState *state = Pak_State();
    IN_CpakFormat(blank);
    seat_card(0, "walk.bin", blank);
    open_pages(-1);
    TEST_CHECK(focused() == PAK_ID_CREATE && !Pak_Can(PAK_ID_ROW));
    open_tools();
    TEST_CHECK(!Pak_Can(PAK_ID_DELETE) && act(MWUI_ACT_ACTIVATE, PAK_ID_DELETE, 0, 0) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK);
    for (int i = 0; i < PAK_PROFILES; ++i) {
        TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME);
        TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && click(PAK_ID_YES) == MOTECH_OK);
        if (i + 1 < PAK_PROFILES)
            TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK);
    }
    TEST_CHECK(state->page == PAK_PAGE_MENU && state->players == PAK_PROFILES && !Pak_Can(PAK_ID_CREATE));
    open_tools();
    TEST_CHECK(Pak_Can(PAK_ID_DELETE));
}

/** A delete asks first, takes that player alone, and no other controller answers the question. */
static void delete_asks_first(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES], before[IN_PAKFMT_PLAYER_BYTES];
    PakState *state = Pak_State();
    seat_card(0, "walk.bin", card);
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK && Pak_PlayersRead(image, 0, before) == MOTECH_OK);
    open_pages(-1);
    open_tools();
    TEST_CHECK(click(PAK_ID_DELETE) == MOTECH_OK && state->page == PAK_PAGE_LIST && shows("DELETE PLAYERS"));
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW + 1, 0, 2) == MOTECH_OK && state->ask == PAK_ASK_DELETE);
    TEST_CHECK(shows("BETA") && shows("FROM YOUR CONTROLLER PAK?"));
    TEST_CHECK(click(PAK_ID_YES) == MOTECH_OK && state->page == PAK_PAGE_ASK);
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 2) == MOTECH_OK && state->page == PAK_PAGE_LIST && state->players == 2);
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW + 1, 0, 2) == MOTECH_OK && act(MWUI_ACT_ACTIVATE, PAK_ID_YES, 0, 2) == MOTECH_OK);
    TEST_CHECK(state->page == PAK_PAGE_LIST && state->players == 1 && state->profile_names[1][0] == 0);
    TEST_CHECK(Pak_CardRead(0, image) == MOTECH_OK && Pak_PlayersRead(image, 0, packet) == MOTECH_OK);
    TEST_CHECK(!memcmp(packet, before, PROFILE_BYTES) &&
               !memcmp(packet + (size_t)2 * PROFILE_BYTES, before + (size_t)2 * PROFILE_BYTES, (size_t)2 * PROFILE_BYTES));
    TEST_CHECK(click(PAK_ID_DONE) == MOTECH_OK && state->page == PAK_PAGE_TOOLS);
    TEST_CHECK(click(PAK_ID_BACK) == MOTECH_OK && !shows("BETA"));
}

/** Takes the way of a full pak to its notes. */
static void open_notes(void)
{
    PakState *state = Pak_State();
    state->page = PAK_PAGE_NOTICE;
    state->notice = PAK_NOTICE_FULL;
    state->focus = 0;
    TEST_CHECK(click(PAK_ID_OPEN_MANAGE) == MOTECH_OK);
}

/** Manage lists the notes with their pages, scrolls to the last one in use and deletes the chosen one. */
static void manage_deletes_a_note(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    PakState *state = Pak_State();
    seat_card(0, "walk.bin", card);
    open_pages(-1);
    open_notes();
    TEST_CHECK(state->page == PAK_PAGE_MANAGE && focused() == PAK_ID_DONE);
    TEST_CHECK(shows("1.RAGE WARS") && shows("2.A") && shows("3.<EMPTY>"));
    TEST_CHECK(shows("SELECTED") && shows("7") && shows("NEEDED") && shows("FREE") && shows("115"));
    TEST_CHECK(state->note_pages[1] == 1 && state->free_pages == 115);
    TEST_CHECK(click(PAK_ID_NOTE + 1) == MOTECH_OK && state->note == 1 && focused() == PAK_ID_NOTE_DELETE);
    TEST_CHECK(click(PAK_ID_NOTE_DELETE) == MOTECH_OK && state->ask == PAK_ASK_NOTE && shows("2.A") && focused() == PAK_ID_NO);
    TEST_CHECK(click(PAK_ID_YES) == MOTECH_OK && state->page == PAK_PAGE_MANAGE && state->free_pages == 116);
    TEST_CHECK(!state->note_names[1][0] && state->players == 2 && Pak_CardRead(0, image) == MOTECH_OK);
    TEST_CHECK(Pak_PlayersFind(image) == 0 && IN_CpakIndexOk(image + IN_CPAK_PAGE));

    memcpy(image, card, sizeof image);
    memcpy(image + 0x300 + (size_t)5 * 32, image + 0x320, 32); /* a note in the sixth place */
    memset(image + 0x320, 0, 32);
    seat_card(0, "walk.bin", image);
    open_pages(-1);
    open_notes();
    TEST_CHECK(!shows("6.A"));
    for (int i = 0; i < 3; ++i)
        stand_on(PAK_ID_NOTE_DOWN);
    TEST_CHECK(state->note_top == 3 && state->note == 5 && shows("6.A") && focused() == PAK_ID_NOTE + 2);
    int focus = 0;
    const int count = solve(&focus);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_NOTE + 2, MWUI_DIR_DOWN) == PAK_ID_DONE);
    stand_on(PAK_ID_NOTE_UP);
    TEST_CHECK(state->note_top == 2 && state->note == 2);
}

/** A damaged pak says so, and a repair asks first and leaves a blank card. A folder is never written. */
static void damaged_pak_is_repaired(void)
{
    static uint8_t noise[IN_CPAK_BYTES];
    PakState *state = Pak_State();
    memset(noise, 0x5A, sizeof noise);
    seat_card(0, "walk.bin", noise);
    open_pages(-1);
    open_tools();
    TEST_CHECK(click(PAK_ID_DELETE) == MOTECH_OK && state->page == PAK_PAGE_NOTICE);
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NOTICE && state->notice == PAK_NOTICE_DAMAGED);
    TEST_CHECK(shows("DAMAGED CONTROLLER PAK") && shows("GAME CANNOT BE SAVED") && shows("CONTINUE WITHOUT SAVING"));
    TEST_CHECK(focused() == PAK_ID_REPAIR && click(PAK_ID_RETRY) == MOTECH_OK && state->page == PAK_PAGE_NOTICE);
    TEST_CHECK(click(PAK_ID_REPAIR) == MOTECH_OK && state->ask == PAK_ASK_REPAIR && focused() == PAK_ID_NO);
    TEST_CHECK(shows("SAVED DATA TO BE LOST") && shows("CANCEL"));
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && state->page == PAK_PAGE_NOTICE && IN_PakCheck(0) == IN_PAK_UNUSABLE);
    TEST_CHECK(click(PAK_ID_REPAIR) == MOTECH_OK && click(PAK_ID_YES) == MOTECH_OK);
    TEST_CHECK(state->page == PAK_PAGE_MANAGE && IN_PakCheck(0) == IN_PAK_READY && state->free_pages == 123);

    put_file("walk.bin", noise, sizeof noise - 1); /* a file of the wrong size is no card at all */
    seat_card(0, "walk.bin", nullptr);
    open_pages(-1);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && click(PAK_ID_REPAIR) == MOTECH_OK);
    TEST_CHECK(click(PAK_ID_YES) < 0 && state->page == PAK_PAGE_RESULT);
    size_t size = 0;
    TEST_CHECK(InTest_File("walk.bin", &size) && size == sizeof noise - 1);
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_NOTICE);
    TEST_CHECK(click(PAK_ID_UNSAVED) == MOTECH_OK && state->page == PAK_PAGE_MENU);
}

/** A full pak says so on the action that needs room, and leads to its notes. */
static void full_pak_says_so(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    PakState *state = Pak_State();
    IN_CpakFormat(image);
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
        image[0x100 + page * 2 + 1] = 1;
    IN_CpakIndexSeal(image);
    seat_card(0, "walk.bin", image);
    open_pages(-1);
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->notice == PAK_NOTICE_FULL);
    TEST_CHECK(shows("CONTROLLER PAK 1 FULL") && focused() == PAK_ID_OPEN_MANAGE);
    TEST_CHECK(click(PAK_ID_OPEN_MANAGE) == MOTECH_OK && state->page == PAK_PAGE_MANAGE && state->free_pages == 0);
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
    seat_card(1, "walk.bin", nullptr);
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
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK && Pak_Load(1) == MOTECH_OK && !strcmp(Pak_State()->profile_names[1], "BETA"));

    TEST_CHECK(Pak_CardRead(1, before) == MOTECH_OK);
    Profile other = player;
    other.name[0] = 'Z';
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    other = player;
    other.time = 99; /* the number of another card */
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&other) == MOTECH_ERR_CONTRACT);
    TEST_CHECK(Pak_CardRead(1, image) == MOTECH_OK && !memcmp(image, before, sizeof image));
    TEST_CHECK(Pak_PlayerSave(4, 1, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, 4, (const uint8_t *)&player) == MOTECH_ERR_INVALID &&
               Pak_PlayerSave(1, 1, nullptr) == MOTECH_ERR_INVALID);
    IN_CpakFormat(blank);
    seat_card(1, "walk.bin", blank);
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
    set_card(1, "");
    (void)IN_PakReload(1);
    TEST_CHECK(Pak_PlayerSave(1, 1, (const uint8_t *)&player) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(Pak_ProfileRead(0, nullptr) == MOTECH_ERR_INVALID);
}

/** A press of another controller on the menu shows the pak of that controller, and loads no player of the pak it left. */
static void menu_follows_the_controller(void)
{
    PakState *state = Pak_State();
    static uint8_t blank[IN_CPAK_BYTES];
    IN_CpakFormat(blank);
    seat_card(0, "walk.bin", card);
    seat_card(1, "slot1.mpk", blank);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    open_pages(-1);
    TEST_CHECK(Pak_SeatShow(PAK_SLOTS) == MOTECH_ERR_NOT_FOUND && state->slot == 0);
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_ROW, 0, 1) == MOTECH_OK && state->slot == 1 && state->players == 0);
    TEST_CHECK(!state->finished && g_localPlayerProfiles[1].name[0] == 0 && !shows("ALPHA"));
    TEST_CHECK(act(MWUI_ACT_ACTIVATE, PAK_ID_TOOLS, 0, 0) == MOTECH_OK && state->slot == 0 && state->page == PAK_PAGE_TOOLS);
}

static const char *import_path;
static int import_status, settings_saves;

/** Stands in for the file picker of the program. */
static int fake_import(char *path, size_t capacity)
{
    (void)snprintf(path, capacity, "%s", import_path);
    return import_status;
}

/** Counts the times the program is told to save its settings. */
static int fake_plugged(void)
{
    ++settings_saves;
    return MOTECH_OK;
}

/**
 * Every controller has a pak from the start. Import Pak lists the shelf with the number of the controller beside the pak it
 * has, and the player loaded from the pak that left is never saved to the one that came.
 */
static void paks_are_changed(void)
{
    MoTechEngine *engine = InTest_Engine();
    PakState *state = Pak_State();
    for (int slot = 0; slot < PAK_SLOTS; ++slot)
        set_card(slot, "");
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "saves") == MOTECH_OK);
    for (int slot = 0; slot < PAK_SLOTS; ++slot)
        TEST_CHECK(IN_PakCheck(slot) == IN_PAK_READY);
    put_file("saves/friend_pak.mpk", card, sizeof card);
    open_pages(-1);
    open_tools();
    TEST_CHECK(!state->unusable && click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_SHELF);
    TEST_CHECK(state->shelf_count == 5 && shows("CONTROLLER PAK 1") && shows("FRIEND PAK") && !Pak_Can(PAK_ID_FILE));
    TEST_CHECK(shows("1P") && shows("4P"));
    TEST_CHECK(Pak_ShelfHolder(0) == 0 && Pak_ShelfHolder(4) == -1 && Pak_ShelfHolder(5) == -1);
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK && state->page == PAK_PAGE_TOOLS);
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->page == PAK_PAGE_SHELF);

    TEST_CHECK(click(PAK_ID_SHELF + 1) == MOTECH_ERR_CONTRACT && state->page == PAK_PAGE_RESULT && shows("ANOTHER CONTROLLER HAS"));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->page == PAK_PAGE_SHELF);
    TEST_CHECK(click(PAK_ID_SHELF) == MOTECH_OK && state->page == PAK_PAGE_MENU && state->plugs == 0);

    /* The player loaded from the pak that leaves lets go of it. */
    settings_saves = 0;
    Pak_HostSet(&(PakHost){.import = fake_import, .plugged = fake_plugged});
    g_localPlayerProfiles[0] = (struct Profile){.player = 0};
    open_tools();
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && click(PAK_ID_SHELF + 4) == MOTECH_OK && state->page == PAK_PAGE_MENU);
    TEST_CHECK(state->players == 2 && settings_saves == 1 && state->plugs == 1 && g_localPlayerProfiles[0].player == -1);

    put_file("saves/later.mpk", card, sizeof card);
    open_tools();
    TEST_CHECK(click(PAK_ID_IMPORT) == MOTECH_OK && state->shelf_count == 6);
    /* The shelf scrolls to its sixth pak, and a file from anywhere goes in through the picker. */
    int focus = 0;
    const int count = solve(&focus);
    TEST_CHECK(mwui_focus_step(boxes, count, PAK_ID_SHELF + PAK_SHELF_ROWS - 1, MWUI_DIR_DOWN) == PAK_ID_SHELF_DOWN);
    stand_on(PAK_ID_SHELF_DOWN);
    TEST_CHECK(state->shelf_top == 1 && focused() == PAK_ID_SHELF + PAK_SHELF_ROWS - 1 && shows("FRIEND PAK"));
    stand_on(PAK_ID_SHELF_UP);
    TEST_CHECK(state->shelf_top == 0 && focused() == PAK_ID_SHELF);
    import_path = "";
    import_status = MOTECH_OK;
    TEST_CHECK(click(PAK_ID_FILE) == MOTECH_OK && state->page == PAK_PAGE_SHELF && settings_saves == 1);
    import_status = MOTECH_ERR_FORMAT;
    TEST_CHECK(click(PAK_ID_FILE) == MOTECH_ERR_FORMAT && state->page == PAK_PAGE_RESULT && shows("THAT FILE IS NO CONTROLLER"));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK);
    import_path = "saves/friend_pak.mpk";
    import_status = MOTECH_OK;
    TEST_CHECK(click(PAK_ID_FILE) == MOTECH_OK && state->page == PAK_PAGE_MENU && state->players == 2);
    Pak_HostSet(nullptr);
    for (int slot = 0; slot < PAK_SLOTS; ++slot)
        set_card(slot, "");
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
        (void)IN_PakReload(1);
        TEST_CHECK(PakBoot_Look(1) == slots[i].boot);
        Pak_BeginTrials(1);
        TEST_CHECK(state->unusable == (slots[i].boot != PAK_BOOT_READY));
    }
    TEST_CHECK(PakBoot_Look(-1) == PAK_BOOT_ABSENT && PakBoot_Look(PAK_BOOT_PORTS) == PAK_BOOT_ABSENT);
    set_card(1, "");
    TEST_CHECK(IN_PakInit(cvars, file_fs) == MOTECH_OK);
}

/** The cues that sounded since the last change, in order. */
static uint32_t cues[8];
static int cue_count;

/** Notes a cue. */
static int hear(uint32_t cue)
{
    TEST_CHECK(cue_count < (int)(sizeof cues / sizeof cues[0]));
    cues[cue_count++] = cue;
    return MOTECH_OK;
}

/**
 * Ticks the menus until a page change is over.
 * @param expected The cues it must sound, in order, ended by 0.
 * @return True when these cues sounded and the page stands.
 */
static bool sounds(const uint32_t expected[4])
{
    cue_count = 0;
    for (int tick = 0; tick < 2 * (MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS); ++tick)
        TEST_CHECK(UI_ScreenTick(hear) == MOTECH_OK);
    int count = 0;
    while (count < 4 && expected[count])
        ++count;
    return cue_count == count && !memcmp(cues, expected, (size_t)count * sizeof cues[0]) && UI_SceneSettled(UI_LAYER_MENU);
}

/** Each page folds away and the next unfolds with the cues of the menus, a question as any other page, and a refusal is heard. */
static void pages_fold_and_sound(void)
{
    static const uint32_t opens[4] = {3703}, changes[4] = {3702, 3703}, refuses[4] = {3702, 3708, 3703}, closes[4] = {3702};
    static const uint32_t moves[4] = {3700};
    PakState *state = Pak_State();
    UI_ScreenReset();
    UI_SceneClearAll();
    seat_card(0, "walk.bin", card);
    open_pages(-1);
    TEST_CHECK(!UI_SceneSettled(UI_LAYER_MENU) && sounds(opens));
    (void)UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f);
    TEST_CHECK(sounds(moves));
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && state->page == PAK_PAGE_NAME && !UI_SceneSettled(UI_LAYER_MENU));
    TEST_CHECK(sounds(changes));
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK && state->page == PAK_PAGE_MENU && sounds(changes));

    /* The letters of a name change in place. */
    TEST_CHECK(click(PAK_ID_CREATE) == MOTECH_OK && sounds(changes));
    stand_on(PAK_ID_NAME_UP);
    TEST_CHECK(UI_SceneSettled(UI_LAYER_MENU));
    state->name[0] = ' ';
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_ERR_INVALID && UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_DIALOG && sounds(refuses));
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES && sounds(changes));

    /* One question follows another. The one that folds away keeps its own words while it does. */
    TEST_CHECK(click(PAK_ID_OK) == MOTECH_OK && state->ask == PAK_ASK_CREATE && sounds(changes));
    int focus = 0;
    const MwuiNode *asked = Pak_PageBuild(nullptr, &focus);
    TEST_CHECK(click(PAK_ID_YES) == MOTECH_OK && state->ask == PAK_ASK_ANOTHER && Pak_PageBuild(nullptr, &focus) != asked);
    TEST_CHECK(sounds(changes));
    TEST_CHECK(click(PAK_ID_NO) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES && sounds(changes));
    TEST_CHECK(act(MWUI_ACT_BACK, 0, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1 && sounds(closes));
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
    UI_ScreensPak();
    every_page_wears_the_frame();
    every_page_is_plain();
    every_picture_is_a_record();
    every_page_fits_odd_windows();
    menu_is_player_loading();
    tools_open_and_leave();
    export_writes_the_pak();
    load_seats_a_player();
    trials_go_back();
    trials_go_on();
    trials_change_player();
    name_order_has_59_letters();
    create_types_and_asks();
    create_follows_the_room();
    delete_asks_first();
    manage_deletes_a_note();
    damaged_pak_is_repaired();
    full_pak_says_so();
    player_saves_to_its_card();
    menu_follows_the_controller();
    paks_are_changed();
    bad_paks_are_refused_alike();
    pages_fold_and_sound();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak pages passed\n");
    return 0;
}
