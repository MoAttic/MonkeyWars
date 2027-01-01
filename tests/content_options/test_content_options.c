/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Content Options on the real Input plugin over an in memory file system: the selector turns between the two tabs, and the
 * Controller Pak tab manages the one pak of every player. It plugs a pak for all of them, copies a picked file onto the shelf and never
 * uses the file itself, asks before it writes over a pak of the same name, and renames and deletes the profiles saved on the pak. A
 * seated player follows a new name, and one whose pak left or whose profile was deleted is never saved to another.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "in_life.h"
#include "in_pak.h"
#include "in_pak_shelf.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "ui/name_entry.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pak_card.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/tests/wheel_fonts.h"
#include "ui/ui_screen.h"

struct Profile g_localPlayerProfiles[IN_PLAYERS];
Shared_Game g_gameSettings;

/** Stands in for character select, which this page never opens. */
int G_MenuOpenCharacterSelect(void)
{
    return MOTECH_ERR_UNSUPPORTED;
}

/** Stands in for the page before Player Select, which only that one goes back to. */
int G_PlayerFlowReturn(void)
{
    return MOTECH_ERR_UNSUPPORTED;
}

/** The program around the page, faked. */
static struct {
    const char *picked, *copy_to;
    int pick_status, copy_status, picks, copies, overwrites, saves;
    bool clash;
} s_host;

static int fake_pick(char *path, size_t capacity)
{
    ++s_host.picks;
    Com_Text(path, capacity, "%s", s_host.picked);
    return s_host.pick_status;
}

static bool fake_clashes(const char *picked)
{
    TEST_CHECK(!strcmp(picked, s_host.picked));
    return s_host.clash;
}

/** Copies a file of the in memory file system as the importer does. */
static int fake_copy(const char *picked, bool overwrite, char *path, size_t capacity)
{
    size_t size = 0;
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    ++s_host.copies;
    s_host.overwrites += overwrite;
    if (s_host.copy_status != MOTECH_OK)
        return s_host.copy_status;
    const uint8_t *bytes = InTest_File(picked, &size);
    TEST_CHECK(bytes && fs->write(fs->self, s_host.copy_to, bytes, size) == MOTECH_OK);
    Com_Text(path, capacity, "%s", s_host.copy_to);
    return MOTECH_OK;
}

static int fake_plugged(void)
{
    ++s_host.saves;
    return MOTECH_OK;
}

/** Names the packs of the Content Packs tab, one of them but where a test lists more. */
static size_t s_packs = 1;
static bool one_pack(void *ctx, size_t index, ExpansionsEntry *out)
{
    (void)ctx;
    *out = (ExpansionsEntry){.title = "Arcade", .on = true};
    return index < s_packs;
}

/** Gives the row under the cursor. */
static int focus(void)
{
    return UI_SceneFocus(UI_LAYER_MENU);
}

/** Gives the words of a key as the scene does. */
static const char *words_of(const char *key)
{
    if (!key)
        return "";
    const char *words = key[0] == MWUI_LITERAL_PREFIX ? key + 1 : Content_Words(nullptr, key);
    TEST_CHECK(words);
    return words;
}

/** Tells whether a row under a node reads these words, on its left or as its value. */
static bool reads(const MwuiNode *root, const char *words)
{
    for (int i = 0; i < root->child_count; ++i) {
        const MwuiNode *node = &root->children[i];
        if (!strcmp(words_of(node->text_key), words) || !strcmp(words_of(node->value_key), words) || reads(node, words))
            return true;
    }
    return false;
}

/** Tells whether a row of the page now up reads these words. */
static bool shows(const char *words)
{
    int at = focus();
    const MwuiNode *root = Content_Build(nullptr, &at);
    TEST_CHECK(root && at == focus());
    return reads(root, words);
}

/** Gives the height of the page now up. */
static float page_height(void)
{
    int at = focus();
    float width = 0.0f, height = 0.0f;
    TEST_CHECK(mwui_measure(Content_Build(nullptr, &at), mwui_theme_shared(), 1.0f, &width, &height));
    return height;
}

/** Sends one action to the page as the router does. */
static int act(MwuiActionKind kind, int id, int delta)
{
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuContentAction(&action);
}

static int press(int id)
{
    return act(MWUI_ACT_ACTIVATE, id, 0);
}

/** Turns a row of the page. */
static int turn(int id, int delta)
{
    return act(MWUI_ACT_ADJUST, id, delta);
}

/** Tells whether every player has the pak of this path. */
static bool everyone_has(const char *path)
{
    for (int slot = 0; slot < IN_PAK_SLOTS; ++slot)
        if (strcmp(IN_PakShelfPath(slot), path) != 0 || IN_PakCheck(slot) != IN_PAK_READY)
            return false;
    return true;
}

/** Opens the page at the Controller Pak tab with every slot on the first pak of a new shelf. */
static void open_paks(void)
{
    MoTechEngine *engine = InTest_Engine();
    if (UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER)
        TEST_CHECK(press(CONTENT_ROW_BACK) == MOTECH_OK); /* the page opens at its first tab again */
    UI_ScreenReset();
    for (int slot = 0; slot < IN_PAK_SLOTS; ++slot) {
        char name[16];
        Com_Text(name, sizeof name, "in_pak%d", slot + 1);
        TEST_CHECK(motech_cvar_set(motech_engine_cvars(engine), name, "") == MOTECH_OK);
    }
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "saves") == MOTECH_OK);
    TEST_CHECK(UI_ScreenOpen(CONTENT_SCREEN_OWNER) == MOTECH_OK && focus() == CONTENT_ROW_TAB);
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_TAB, 1) == MOTECH_OK && shows("CONTROLLER PAK"));
}

/** The selector turns both ways between the two tabs, which are as tall as each other. */
static void selector_turns_the_tabs(void)
{
    float heights[2];
    for (int tab = 0; tab < 2; ++tab) {
        UI_ScreenReset();
        TEST_CHECK(UI_ScreenOpen(CONTENT_SCREEN_OWNER) == MOTECH_OK && shows("CONTENT PACKS") && shows("GO BACK"));
        TEST_CHECK(shows("ADD CONTENT"));
        TEST_CHECK(shows("TUROK RAGE WARS") && !shows("REFRESH") && !shows("THE NETHERSCAPE:") && !shows("THE NETHERSCAPE"));
        if (tab)
            TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_TAB, -1) == MOTECH_OK && !shows("TUROK RAGE WARS") && !shows("ADD CONTENT"));
        heights[tab] = page_height();
        TEST_CHECK(focus() == CONTENT_ROW_TAB && press(CONTENT_ROW_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1);
    }
    TEST_CHECK(heights[0] - heights[1] < 0.001f && heights[1] - heights[0] < 0.001f);
}

/** The page shows one pak and no player to choose, and nothing unplugs it. A turn gives the next pak to every player. */
static void one_pak_for_everyone(void)
{
    open_paks();
    for (int player = 1; player <= IN_PAK_SLOTS; ++player) {
        char words[16];
        Com_Text(words, sizeof words, "PLAYER %d", player);
        TEST_CHECK(!shows(words));
    }
    TEST_CHECK(shows("PAK:") && shows("CONTROLLER PAK 1") && shows("IMPORT PAK") && shows("NO SAVED PROFILES") && !shows("UNPLUG"));
    TEST_CHECK(everyone_has("saves/controller-pak-1.mpk"));

    /* Players who were given paks of their own before come to the shared one. */
    s_host = (typeof(s_host)){0};
    TEST_CHECK(IN_PakShelfPlug(5, "saves/own.mpk") == MOTECH_OK && IN_PakShelfPlug(2, "saves/other.mpk") == MOTECH_OK);
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[1].player = 0;
    TEST_CHECK(turn(CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("OTHER") && everyone_has("saves/other.mpk") && s_host.saves == 1);
    TEST_CHECK(g_localPlayerProfiles[0].player == -1 && g_localPlayerProfiles[1].player == -1);
}

/** A picked file is copied onto the shelf and the copy goes in. The file itself is never named by a slot. */
static void import_copies_the_file(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    IN_CpakFormat(blank);
    blank[0x4000] = 77;
    TEST_CHECK(fs->write(fs->self, "usb/My_Friends-Pak.dex", blank, sizeof blank) == MOTECH_OK);
    open_paks();
    s_host = (typeof(s_host)){.picked = "usb/My_Friends-Pak.dex", .copy_to = "saves/My_Friends-Pak.mpk"};
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[1].player = -1;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && s_host.copies == 1 && s_host.overwrites == 0 && s_host.saves == 1);
    TEST_CHECK(shows("MY FRIENDS PAK") && focus() == CONTENT_ROW_IMPORT);
    TEST_CHECK(everyone_has("saves/My_Friends-Pak.mpk") && g_localPlayerProfiles[0].player == -1);

    /* A write goes to the copy and the picked file stays as it was. */
    uint8_t block[IN_PAK_BLOCK_BYTES] = {9};
    size_t size = 0;
    TEST_CHECK(IN_PakWrite(1, 1000, block) == MOTECH_OK && IN_PakFlush(1) == MOTECH_OK);
    const uint8_t *file = InTest_File("usb/My_Friends-Pak.dex", &size);
    TEST_CHECK(file && size == sizeof blank && !memcmp(file, blank, sizeof blank));

    /* No file picked, one that is no pak and one that cannot be opened change nothing. */
    s_host.picked = "";
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && s_host.copies == 1);
    s_host.picked = "usb/My_Friends-Pak.dex";
    s_host.copy_status = MOTECH_ERR_FORMAT;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && shows("THAT FILE IS NO CONTROLLER PAK") && s_host.saves == 1);
    s_host.pick_status = MOTECH_ERR_IO;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && shows("THAT FILE COULD NOT BE OPENED") && shows("MY FRIENDS PAK"));
    s_host.picked = "";
    s_host.pick_status = MOTECH_OK;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && !shows("THAT FILE COULD NOT BE OPENED"));
}

/** A pak whose name is taken asks first. Overwrite reaches every player who has the old one. */
static void taken_name_asks_first(void)
{
    static uint8_t bytes[IN_CPAK_BYTES];
    uint8_t block[IN_PAK_BLOCK_BYTES];
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    IN_CpakFormat(bytes);
    bytes[0x5000] = 42;
    TEST_CHECK(fs->write(fs->self, "usb/controller-pak-1.mpk", bytes, sizeof bytes) == MOTECH_OK);
    open_paks();
    TEST_CHECK(IN_PakRead(0, 0x5000 / IN_PAK_BLOCK_BYTES, block) == MOTECH_OK && block[0] != 42);
    s_host = (typeof(s_host)){.picked = "usb/controller-pak-1.mpk", .copy_to = "saves/controller-pak-1.mpk", .clash = true};
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && s_host.copies == 0 && shows("OVERWRITE CONTROLLER PAK 1?"));
    TEST_CHECK(shows("KEEP BOTH") && focus() == CONTENT_ROW_CANCEL && !shows("GO BACK"));
    TEST_CHECK(press(CONTENT_ROW_CANCEL) == MOTECH_OK && shows("IMPORT PAK") && focus() == CONTENT_ROW_IMPORT && s_host.copies == 0);
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && shows("IMPORT PAK"));

    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[2].player = 0;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && press(CONTENT_ROW_OVERWRITE) == MOTECH_OK && s_host.overwrites == 1);
    for (int player = 0; player < IN_PAK_SLOTS; ++player)
        TEST_CHECK(IN_PakRead(player, 0x5000 / IN_PAK_BLOCK_BYTES, block) == MOTECH_OK && block[0] == 42);
    TEST_CHECK(g_localPlayerProfiles[0].player == -1 && g_localPlayerProfiles[2].player == -1);

    s_host.copy_to = "saves/controller-pak-1-1.mpk";
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && press(CONTENT_ROW_KEEP_BOTH) == MOTECH_OK && s_host.overwrites == 1);
    TEST_CHECK(shows("CONTROLLER PAK 1 1") && everyone_has("saves/controller-pak-1-1.mpk"));
}

/** A machine whose settings name no pak gets one for everyone by a turn, and a file of the shelf that is no pak is passed over. */
static void turn_passes_what_is_no_pak(void)
{
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    open_paks();
    s_host = (typeof(s_host)){0};
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "in_pak1", IN_PAK_UNPLUGGED) == MOTECH_OK);
    TEST_CHECK(shows("UNPLUGGED") && shows("NO SAVED PROFILES"));
    /* The shelf holds three paks by now, in the order of their names: capitals come first. */
    TEST_CHECK(fs->write(fs->self, "saves/broken.mpk", "x", 1) == MOTECH_OK);
    TEST_CHECK(turn(CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("MY FRIENDS PAK") && !shows("THAT PAK CANNOT BE USED"));
    TEST_CHECK(turn(CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("CONTROLLER PAK 1 1"));
    TEST_CHECK(turn(CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("CONTROLLER PAK 1") && everyone_has("saves/controller-pak-1.mpk"));
    TEST_CHECK(turn(CONTENT_ROW_PAK, -1) == MOTECH_OK && shows("CONTROLLER PAK 1 1"));
    TEST_CHECK(press(CONTENT_ROW_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1);
}

/** Plugs a blank pak for everyone with the page at its tab. */
static void open_blank(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    IN_CpakFormat(blank);
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK && fs->write(fs->self, "saves/controller-pak-1.mpk", blank, sizeof blank) == MOTECH_OK);
    open_paks();
    for (int slot = 0; slot < IN_PAK_SLOTS; ++slot)
        TEST_CHECK(IN_PakShelfPlug(slot, "saves/controller-pak-1.mpk") == MOTECH_OK);
    s_host = (typeof(s_host)){0};
}

/** Makes a profile on the pak, which the page then lists. */
static int make_profile(const char *text)
{
    MoTechUtf8 name = {};
    int place = -1;
    TEST_CHECK(motech_utf8_view(text, strlen(text), &name) == MOTECH_OK && Pak_PlayerCreate(PAK_SHARED_SLOT, name, &place) == MOTECH_OK);
    TEST_CHECK(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK);
    return place;
}

/** Seats a profile of the pak as Player Select does. */
static void seat(int player, int place)
{
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Profile *profile = &g_localPlayerProfiles[player];
    TEST_CHECK(Pak_PlayerRead(PAK_SHARED_SLOT, place, record) == MOTECH_OK);
    memcpy(profile, record, sizeof *profile);
    profile->player = PAK_SHARED_SLOT;
    profile->owner = (s8)place;
}

/** The tab lists the saved profiles. One of them opens its three rows, and back leads to it again. */
static void profiles_are_listed(void)
{
    open_blank();
    TEST_CHECK(make_profile("ALPHA") == 0 && make_profile("BETA") == 1);
    TEST_CHECK(shows("SAVED PROFILES") && shows("ALPHA") && shows("BETA") && !shows("RENAME") && !shows("DELETE"));
    TEST_CHECK(press(CONTENT_ROW_PROFILE + 2) == MOTECH_OK && !shows("RENAME")); /* nobody stands there */
    TEST_CHECK(turn(CONTENT_ROW_PROFILE, 1) == MOTECH_OK && !shows("RENAME"));

    TEST_CHECK(press(CONTENT_ROW_PROFILE + 1) == MOTECH_OK && shows("BETA") && shows("RENAME") && shows("DELETE") && shows("GO BACK"));
    TEST_CHECK(!shows("ALPHA") && !shows("IMPORT PAK") && !shows("CANCEL") && focus() == CONTENT_ROW_RENAME);
    TEST_CHECK(press(CONTENT_ROW_BACK) == MOTECH_OK && shows("IMPORT PAK") && focus() == CONTENT_ROW_PROFILE + 1);
    TEST_CHECK(press(CONTENT_ROW_PROFILE) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && focus() == CONTENT_ROW_PROFILE);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER);

    /* The pak leaves while one of its profiles is open. */
    TEST_CHECK(press(CONTENT_ROW_PROFILE) == MOTECH_OK && IN_PakShelfPlug(PAK_SHARED_SLOT, "saves/own.mpk") == MOTECH_OK);
    TEST_CHECK(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK && shows("NO SAVED PROFILES") && focus() == CONTENT_ROW_TAB);
}

/** A name is changed with the rows alone. The record keeps all but its name, and a seated player follows it. */
static void rename_by_the_rows(void)
{
    uint8_t before[IN_PAKFMT_PROFILE_BYTES], after[IN_PAKFMT_PROFILE_BYTES];
    open_blank();
    TEST_CHECK(make_profile("ALPHA") == 0 && make_profile("BETA") == 1);
    TEST_CHECK(Pak_PlayerRead(0, 1, before) == MOTECH_OK);
    before[100] = 77; /* progress */
    TEST_CHECK(Pak_PlayerSave(0, 1, before) == MOTECH_OK);
    seat(0, 0);
    seat(1, 1);
    TEST_CHECK(press(CONTENT_ROW_PROFILE + 1) == MOTECH_OK && press(CONTENT_ROW_RENAME) == MOTECH_OK);
    TEST_CHECK(shows("NAME:") && shows("BETA") && shows("LETTER 5:") && shows("END") && shows("SAVE") && shows("CANCEL"));
    TEST_CHECK(focus() == CONTENT_ROW_LETTER && turn(CONTENT_ROW_NAME, 1) == MOTECH_OK && shows("LETTER 5:"));
    TEST_CHECK(turn(CONTENT_ROW_LETTER, 1) == MOTECH_OK && shows("BETAA") && shows("A"));
    const WheelFont american = wheel_font_bind(false);
    TEST_CHECK(turn(CONTENT_ROW_LETTER, -1) == MOTECH_OK && shows("BETA@")); /* the American font has no accent */
    TEST_CHECK(turn(CONTENT_ROW_LETTER, 1) == MOTECH_OK && shows("BETAA"));
    wheel_font_unbind(american);
    const WheelFont european = wheel_font_bind(true);
    TEST_CHECK(turn(CONTENT_ROW_LETTER, -1) == MOTECH_OK && shows("BETA\u00BF")); /* the last letter of the cartridge stands before A */
    wheel_font_unbind(european);
    TEST_CHECK(press(CONTENT_ROW_ERASE) == MOTECH_OK && shows("BETA") && shows("END"));
    TEST_CHECK(turn(CONTENT_ROW_NAME, -1) == MOTECH_OK && shows("LETTER 4:") && turn(CONTENT_ROW_LETTER, 1) == MOTECH_OK && shows("BETB"));

    /* Cancel leaves the name as it was. */
    TEST_CHECK(press(CONTENT_ROW_CANCEL) == MOTECH_OK && shows("DELETE") && shows("BETA") && focus() == CONTENT_ROW_RENAME);
    TEST_CHECK(Pak_PlayerRead(0, 1, after) == MOTECH_OK && !memcmp(after, before, sizeof after));

    TEST_CHECK(press(CONTENT_ROW_RENAME) == MOTECH_OK && turn(CONTENT_ROW_NAME, -1) == MOTECH_OK);
    TEST_CHECK(turn(CONTENT_ROW_LETTER, 1) == MOTECH_OK && press(CONTENT_ROW_SAVE) == MOTECH_OK);
    TEST_CHECK(shows("BETB") && !shows("BETA") && shows("ALPHA") && focus() == CONTENT_ROW_PROFILE + 1);
    TEST_CHECK(Pak_PlayerRead(0, 1, after) == MOTECH_OK && !memcmp(after, "BETB\0\0\0", 8) && !memcmp(after + 8, before + 8, sizeof after - 8));
    TEST_CHECK(g_localPlayerProfiles[1].player == 0 && !memcmp(g_localPlayerProfiles[1].name, "BETB", 5));
    TEST_CHECK(g_localPlayerProfiles[0].player == 0 && !memcmp(g_localPlayerProfiles[0].name, "ALPHA", 6));
    TEST_CHECK(Pak_PlayerSave(0, 1, (const uint8_t *)&g_localPlayerProfiles[1]) == MOTECH_OK); /* its progress still goes home */
}

/** Applies what the keyboard typed, as the program does each frame. */
static int keys(void)
{
    name_entry_tick(Content_Typist());
    return G_MenuContentKeys();
}

/** The keyboard types a name with an accent. A name with no letter is refused, and ESCAPE leaves it. */
static void rename_by_the_keyboard(void)
{
    static const uint8_t want[COM_PAKNAME_BYTES] = {'Z', 'O', 'h'};
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    open_blank();
    TEST_CHECK(make_profile("ALPHA") == 0);
    name_entry_reset();
    TEST_CHECK(keys() == MOTECH_OK && Content_Typist() == -1 && !name_entry_offer(NAME_KEY_CHAR, 'a'));
    TEST_CHECK(press(CONTENT_ROW_PROFILE) == MOTECH_OK && press(CONTENT_ROW_RENAME) == MOTECH_OK && Content_Typist() == 0);
    TEST_CHECK(keys() == MOTECH_OK && shows("ALPHA"));
    for (int i = 0; i < 5; ++i)
        TEST_CHECK(name_entry_offer(UI_NAME_KEY_BACKSPACE, 0));
    TEST_CHECK(keys() == MOTECH_OK && shows("NO NAME") && name_entry_offer(NAME_KEY_CONFIRM, 0) && keys() == MOTECH_OK);
    TEST_CHECK(shows("A NAME NEEDS A LETTER") && Content_Typist() == 0);
    TEST_CHECK(name_entry_offer(NAME_KEY_CHAR, 'z') && name_entry_offer(NAME_KEY_CHAR, 'o') && name_entry_offer(NAME_KEY_CHAR, 0xEB));
    TEST_CHECK(name_entry_offer(NAME_KEY_CHAR, ' ') && !name_entry_offer(NAME_KEY_CHAR, 0x1F996));
    TEST_CHECK(keys() == MOTECH_OK && shows("ZO\u00CB ") && !shows("A NAME NEEDS A LETTER"));
    TEST_CHECK(turn(CONTENT_ROW_NAME, -1) == MOTECH_OK && shows("SPACE"));
    TEST_CHECK(name_entry_offer(NAME_KEY_CONFIRM, 0) && keys() == MOTECH_OK && Content_Typist() == -1 && shows("ZO\u00CB"));
    TEST_CHECK(Pak_PlayerRead(0, 0, record) == MOTECH_OK && !memcmp(record, want, sizeof want) && focus() == CONTENT_ROW_PROFILE);

    TEST_CHECK(press(CONTENT_ROW_PROFILE) == MOTECH_OK && press(CONTENT_ROW_RENAME) == MOTECH_OK && keys() == MOTECH_OK);
    TEST_CHECK(name_entry_offer(NAME_KEY_CHAR, 'x') && name_entry_offer(UI_NAME_KEY_CANCEL, 0) && keys() == MOTECH_OK);
    TEST_CHECK(Content_Typist() == -1 && shows("RENAME") && shows("ZO\u00CB") && Pak_PlayerRead(0, 0, record) == MOTECH_OK);
    TEST_CHECK(!memcmp(record, want, sizeof want) && press(CONTENT_ROW_BACK) == MOTECH_OK);
    name_entry_reset();
}

/** A profile is deleted after a question alone. Its seated player is saved to no pak, and the others stay. */
static void delete_asks_first(void)
{
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    open_blank();
    TEST_CHECK(make_profile("ALPHA") == 0 && make_profile("BETA") == 1);
    seat(0, 0);
    seat(1, 1);
    TEST_CHECK(press(CONTENT_ROW_PROFILE) == MOTECH_OK && press(CONTENT_ROW_CONFIRM) == MOTECH_OK); /* not asked yet */
    TEST_CHECK(press(CONTENT_ROW_DELETE) == MOTECH_OK && shows("DELETE ALPHA?") && focus() == CONTENT_ROW_CANCEL && !shows("GO BACK"));
    TEST_CHECK(press(CONTENT_ROW_CANCEL) == MOTECH_OK && shows("RENAME") && focus() == CONTENT_ROW_DELETE);
    TEST_CHECK(Pak_PlayerRead(0, 0, record) == MOTECH_OK && g_localPlayerProfiles[0].player == 0);

    TEST_CHECK(press(CONTENT_ROW_DELETE) == MOTECH_OK && press(CONTENT_ROW_CONFIRM) == MOTECH_OK);
    TEST_CHECK(!shows("ALPHA") && shows("BETA") && focus() == CONTENT_ROW_PROFILE + 1);
    TEST_CHECK(Pak_PlayerRead(0, 0, record) == MOTECH_ERR_NOT_FOUND && Pak_PlayerRead(0, 1, record) == MOTECH_OK);
    TEST_CHECK(g_localPlayerProfiles[0].player == -1 && g_localPlayerProfiles[1].player == 0);

    TEST_CHECK(press(CONTENT_ROW_PROFILE + 1) == MOTECH_OK && press(CONTENT_ROW_DELETE) == MOTECH_OK);
    TEST_CHECK(press(CONTENT_ROW_CONFIRM) == MOTECH_OK && shows("NO SAVED PROFILES") && focus() == CONTENT_ROW_IMPORT);
}

/** A full pak lists its sixteen profiles on a page no higher than the longest list of packs, which the frame holds at every size. */
static void full_pak_fits(void)
{
    open_blank();
    for (int i = 0; i < PAK_PLAYERS; ++i) {
        char name[COM_PAKNAME_LETTERS + 1] = "WWWWWWW";
        name[0] = (char)('A' + i);
        TEST_CHECK(make_profile(name) == i);
    }
    s_host = (typeof(s_host)){.picked = "", .pick_status = MOTECH_ERR_IO};
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && shows("THAT FILE COULD NOT BE OPENED"));
    TEST_CHECK(shows("AWWWWWW") && shows("PWWWWWW"));
    const float full = page_height();
    TEST_CHECK(press(CONTENT_ROW_PROFILE + PAK_PLAYERS - 1) == MOTECH_OK && shows("PWWWWWW") && shows("RENAME"));
    TEST_CHECK(press(CONTENT_ROW_BACK) == MOTECH_OK && focus() == CONTENT_ROW_PROFILE + PAK_PLAYERS - 1);
    s_packs = 24;
    TEST_CHECK(turn(CONTENT_ROW_TAB, 1) == MOTECH_OK && shows("TUROK RAGE WARS") && full <= page_height());
    s_packs = 1;
}

/** With no program around it the page greys IMPORT PAK and still turns. */
static void page_stands_alone(void)
{
    Content_PakHostSet(nullptr);
    open_paks();
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && shows("IMPORT PAK"));
    TEST_CHECK(Content_Action(nullptr) == MOTECH_ERR_INVALID && act(MWUI_ACT_NONE, 0, 0) == MOTECH_OK);
    TEST_CHECK(Content_TakeSwapped() == 0 && Content_TakeEdited() == 0);
}

/**
 * Runs the tests in order.
 * @return Zero when every check held.
 */
int main(void)
{
    ui_test_pack_load();
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(IN_Plugin().kind == MOTECH_PLUGIN_INPUT);
    UI_ScreensContent();
    Expansions_Bind(&(ExpansionsHooks){.entry = one_pack});
    Content_PakHostSet(
        &(ContentPakHost){.pick = fake_pick, .clashes = fake_clashes, .copy = fake_copy, .plugged = fake_plugged});
    selector_turns_the_tabs();
    import_copies_the_file();
    taken_name_asks_first();
    turn_passes_what_is_no_pak();
    one_pak_for_everyone();
    profiles_are_listed();
    rename_by_the_rows();
    rename_by_the_keyboard();
    delete_asks_first();
    full_pak_fits();
    page_stands_alone();
    IN_Shutdown();
    InTest_Destroy();
    printf("content options passed\n");
    return 0;
}
