/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Content Options on the real Input plugin over an in memory file system: the selector turns between the two tabs, the
 * Controller Pak tab goes through the eight players, plugs one pak for several of them, copies a picked file onto the shelf and
 * never uses the file itself, asks before it writes over a pak of the same name, and unplugs. A player the game loaded from a
 * pak that left its controller is never saved to the one that came.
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
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pak_card.h"
#include "ui/tests/ui_test_pack.h"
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

/** Names the one pack of the Content Packs tab. */
static bool one_pack(void *ctx, size_t index, ExpansionsEntry *out)
{
    (void)ctx;
    *out = (ExpansionsEntry){.title = "Arcade", .on = true};
    return index == 0;
}

/** Gives the row under the cursor. */
static int focus(void)
{
    return UI_SceneFocus(UI_LAYER_MENU);
}

/** Tells whether a row of the page now up reads these words, on its left or as its value. */
static bool shows(const char *words)
{
    int at = focus();
    const MwuiNode *root = Content_Build(nullptr, &at);
    TEST_CHECK(root && at == focus());
    for (int i = 0; i < root->child_count; ++i) {
        const MwuiNode *node = &root->children[i];
        const char *left = node->text_key ? Content_Words(nullptr, node->text_key) : "";
        const char *right = node->value_key ? Content_Words(nullptr, node->value_key) : "";
        TEST_CHECK(left && right);
        if (!strcmp(left, words) || !strcmp(right, words))
            return true;
    }
    return false;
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
        TEST_CHECK(shows("RAGE WARS") && !shows("REFRESH") && !shows("THE NETHERSCAPE:") && !shows("THE NETHERSCAPE"));
        if (tab)
            TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_TAB, -1) == MOTECH_OK && !shows("RAGE WARS"));
        int at = focus();
        float width = 0.0f;
        TEST_CHECK(mwui_measure(Content_Build(nullptr, &at), mwui_theme_shared(), 1.0f, &width, &heights[tab]));
        TEST_CHECK(focus() == CONTENT_ROW_TAB && press(CONTENT_ROW_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1);
    }
    TEST_CHECK(heights[0] - heights[1] < 0.001f && heights[1] - heights[0] < 0.001f);
}

/** The stepper names all eight players and goes around. Everyone starts on the one pak of a new machine. */
static void stepper_goes_through_eight_players(void)
{
    open_paks();
    for (int player = 1; player <= IN_PAK_SLOTS; ++player) {
        char words[16];
        Com_Text(words, sizeof words, "PLAYER %d", player);
        TEST_CHECK(shows(words) && shows("PAK:") && shows("CONTROLLER PAK 1") && !shows("DEFAULT"));
        TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PLAYER, 1) == MOTECH_OK);
    }
    TEST_CHECK(shows("PLAYER 1") && act(MWUI_ACT_ADJUST, CONTENT_ROW_PLAYER, -1) == MOTECH_OK && shows("PLAYER 8"));
    TEST_CHECK(IN_PakShared(0, 7));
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
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PLAYER, 1) == MOTECH_OK);
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[1].player = 1;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && s_host.copies == 1 && s_host.overwrites == 0 && s_host.saves == 1);
    TEST_CHECK(shows("PLAYER 2") && shows("MY FRIENDS PAK") && focus() == CONTENT_ROW_IMPORT);
    TEST_CHECK(!strcmp(IN_PakShelfPath(1), "saves/My_Friends-Pak.mpk") && !IN_PakShared(0, 1));
    TEST_CHECK(g_localPlayerProfiles[0].player == 0 && g_localPlayerProfiles[1].player == -1);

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
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PLAYER, 1) == MOTECH_OK && !shows("THAT FILE COULD NOT BE OPENED"));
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
    g_localPlayerProfiles[2].player = 2;
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && press(CONTENT_ROW_OVERWRITE) == MOTECH_OK && s_host.overwrites == 1);
    for (int player = 0; player < IN_PAK_SLOTS; ++player)
        TEST_CHECK(IN_PakRead(player, 0x5000 / IN_PAK_BLOCK_BYTES, block) == MOTECH_OK && block[0] == 42);
    TEST_CHECK(g_localPlayerProfiles[0].player == -1 && g_localPlayerProfiles[2].player == -1);

    s_host.copy_to = "saves/controller-pak-1-1.mpk";
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && press(CONTENT_ROW_KEEP_BOTH) == MOTECH_OK && s_host.overwrites == 1);
    TEST_CHECK(shows("CONTROLLER PAK 1 1") && !IN_PakShared(0, 1) && IN_PakShared(1, 2));
}

/** Unplug takes the pak out for one player and stays so at the next start. A turn of the pak puts one in again. */
static void unplug_and_plug_again(void)
{
    MoTechEngine *engine = InTest_Engine();
    open_paks();
    s_host = (typeof(s_host)){0};
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[1].player = 1;
    TEST_CHECK(press(CONTENT_ROW_UNPLUG) == MOTECH_OK && shows("UNPLUGGED") && focus() == CONTENT_ROW_PAK && s_host.saves == 1);
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_ABSENT && IN_PakCheck(1) == IN_PAK_READY && g_localPlayerProfiles[0].player == -1);
    TEST_CHECK(g_localPlayerProfiles[1].player == 1);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "saves") == MOTECH_OK);
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_ABSENT);
    /* The shelf holds three paks by now, in the order of their names, and a file that is no pak is passed over. */
    const MoTechFs *fs = motech_engine_fs(engine);
    TEST_CHECK(fs->write(fs->self, "saves/broken.mpk", "x", 1) == MOTECH_OK);
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("MY FRIENDS PAK") && !shows("THAT PAK CANNOT BE USED"));
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("CONTROLLER PAK 1 1"));
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PAK, 1) == MOTECH_OK && shows("CONTROLLER PAK 1") && IN_PakShared(0, 1));
    TEST_CHECK(act(MWUI_ACT_ADJUST, CONTENT_ROW_PAK, -1) == MOTECH_OK && shows("CONTROLLER PAK 1 1"));
    TEST_CHECK(press(CONTENT_ROW_BACK) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1);
}

/** With no program around it the page greys IMPORT PAK and still turns. */
static void page_stands_alone(void)
{
    Content_PakHostSet(nullptr);
    open_paks();
    TEST_CHECK(press(CONTENT_ROW_IMPORT) == MOTECH_OK && shows("IMPORT PAK"));
    TEST_CHECK(Content_Action(nullptr) == MOTECH_ERR_INVALID && act(MWUI_ACT_NONE, 0, 0) == MOTECH_OK);
    TEST_CHECK(Content_TakeSwapped() == 0);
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
    stepper_goes_through_eight_players();
    import_copies_the_file();
    taken_name_asks_first();
    unplug_and_plug_again();
    page_stands_alone();
    IN_Shutdown();
    InTest_Destroy();
    printf("content options passed\n");
    return 0;
}
