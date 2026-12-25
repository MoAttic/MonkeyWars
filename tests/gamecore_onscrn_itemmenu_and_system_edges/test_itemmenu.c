/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The four entry item menu: empty lists, full lists, wrap, hostile cursors and long runs of ticks.
 */
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "ITEMMENU/ITEMMENU.H"
#include "test_edges.h"
#include "test_onscrn_data.h"

extern s32 g_screenImageResourcesEnabled;
void ItemMenu_UpdateToggleMenu(ToggleMenu *menu, SharedPlayer *input);
void ItemMenu_DrawEntries(ToggleMenu *menu, SharedPlayer *player);
s32 ItemMenu_IsRestorableAddress(u32 address);
void ItemMenu_RestoreBootMemoryNoOp(void);
void ItemMenu_IsRestorableAddressNoOp(void);

char g_systemBootMarker;
s32 g_systemBootMarkerComparison;
Snapshot g_controllerActorSnapshot;
u64 g_worldSnapshotNoteData[22528 / 8];
u64 g_sceneCollisionStorage[0x5000 / 8];
static int s_sessions;

void StartSessionThreads(void) {
    ++s_sessions;
}

static int s_selected, s_updated, s_selectResult, s_updateResult;

static s32 onSelect(void *input, CItem *item) {
    (void)input;
    (void)item;
    ++s_selected;
    return s_selectResult;
}

static s32 onUpdate(void *input, CItem *item) {
    (void)input;
    (void)item;
    ++s_updated;
    return s_updateResult;
}

static s32 add(CItemMenu *menu, s32 key, void *select, void *update) {
    return ItemMenu_SetEntry((char *)menu, key, key, 1, 0, 1.5f, 7, select, update);
}

static void entries(void) {
    CItemMenu menu;
    ToggleMenu *toggle = (ToggleMenu *)&menu;
    memset(&menu, 0xAB, sizeof menu);
    ItemMenu_ResetEntries(&menu);
    Test_Check(menu.active == 0 && menu.m_LastItemPos == 0 && menu.m_ItemAlphaFade == -5 &&
                   menu.m_FrameCount == 0,
               "a reset menu is closed");
    Test_Check(!ItemMenu_IsSelectedEntryActive(toggle), "an empty menu has no active selection");
    Test_Check(ItemMenu_AdvanceSelection(toggle, 0) == 0 &&
                   ItemMenu_AdvanceSelection(toggle, INT_MIN) == 0,
               "an empty menu ends a full turn where it started");

    static const short cursors[] = {-1, SHRT_MIN, SHRT_MAX, 4, 984};
    for (size_t i = 0; i < sizeof cursors / sizeof cursors[0]; ++i) {
        menu.m_LastItemPos = cursors[i];
        Test_Check(!ItemMenu_IsSelectedEntryActive(toggle),
                   "a hostile cursor stays inside the entries");
        const s32 at = ItemMenu_AdvanceSelection(toggle, 1);
        Test_Check(at >= 0 && at < 4 && menu.m_LastItemPos == at,
                   "a hostile cursor wraps into the entries");
    }

    for (int i = 0; i < 4; ++i) {
        menu.entries[i].generation = 0;
    }
    Test_Check(add(&menu, 1, NULL, NULL) && add(&menu, 2, NULL, NULL) &&
                   add(&menu, 3, NULL, NULL) && add(&menu, 4, NULL, NULL),
               "four entries fit");
    Test_Check(!add(&menu, 5, NULL, NULL) && !add(&menu, INT_MAX, NULL, NULL),
               "a fifth entry is refused");
    Test_Check(add(&menu, 0x101, NULL, NULL) && menu.m_LastItemPos == 0 &&
                   menu.entries[0].generation == 2,
               "a key is found by its low byte");
    Test_Check(add(&menu, -255, NULL, NULL) && menu.m_LastItemPos == 0,
               "a negative key is found by its low byte");
    for (int i = 0; i < 254; ++i) {
        add(&menu, 1, NULL, NULL);
    }
    Test_Check(menu.entries[0].generation == 1, "the generation wraps at a byte");

    menu.m_LastItemPos = 3;
    Test_Check(ItemMenu_AdvanceSelection(toggle, 0) == 0, "forward wraps to the first entry");
    Test_Check(ItemMenu_AdvanceSelection(toggle, 1) == 3, "backward wraps to the last entry");
    ItemMenu_ClearEntry(&menu.entries[0]);
    ItemMenu_ClearEntry(&menu.entries[1]);
    ItemMenu_ClearEntry(&menu.entries[3]);
    menu.m_LastItemPos = 2;
    Test_Check(ItemMenu_AdvanceSelection(toggle, 0) == 2 &&
                   ItemMenu_AdvanceSelection(toggle, 1) == 2,
               "a single entry keeps the selection");

    menu.m_FrameCount = INT_MIN;
    ItemMenu_ToggleEntry(&menu.entries[2], &menu);
    Test_Check(menu.entries[2].state == 1 && menu.entries[2].transitionStep == 5 &&
                   menu.entries[2].transitionFrame == INT_MIN && menu.entries[2].value == 1.5f &&
                   menu.entries[2].extra == 7,
               "switching on records the frame and the restore values");
    ItemMenu_ToggleEntry(&menu.entries[2], &menu);
    Test_Check(menu.entries[2].state == 0 && menu.entries[2].transitionStep == -5,
               "switching off bounces back");
}

static void update(void) {
    CItemMenu menu;
    ToggleMenu *toggle = (ToggleMenu *)&menu;
    SharedPlayer *player = calloc(1, sizeof *player);
    Test_Check(player != NULL, "player");
    ItemMenu_ResetEntries(&menu);
    player->inputFlags = 0x20;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.m_FrameCount == 1 && menu.active == 0, "an empty menu only counts frames");

    add(&menu, 1, (void *)onSelect, (void *)onUpdate);
    add(&menu, 2, NULL, NULL);
    menu.m_LastItemPos = 0;
    for (int tick = 0; tick < 5; ++tick) {
        ItemMenu_UpdateToggleMenu(toggle, player);
    }
    Test_Check(menu.active == 2 && menu.m_ModePos == 5,
               "a held button opens the menu in five ticks");

    player->actionFlags = 0x100;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.m_LastItemPos == 1, "the next button moves forward");
    player->actionFlags = 0x200;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.m_LastItemPos == 0, "the previous button moves backward");
    player->actionFlags = 0x300;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.m_LastItemPos == 1, "both buttons move forward");
    player->actionFlags = 0x200;
    ItemMenu_UpdateToggleMenu(toggle, player);
    player->actionFlags = 0;

    s_selected = 0;
    s_selectResult = 2;
    player->inputFlags = 0;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(s_selected == 1 && menu.entries[0].state == 0 && menu.active == 3,
               "only a select callback result of one toggles");
    for (int tick = 0; tick < 4; ++tick) {
        ItemMenu_UpdateToggleMenu(toggle, player);
    }
    Test_Check(menu.active == 0 && menu.m_ModePos == 0 && s_selected == 1,
               "a released button closes the menu");

    s_selectResult = 1;
    s_updateResult = 1;
    s_updated = 0;
    player->inputFlags = 0xFFFFFFFF;
    for (int tick = 0; tick < 5; ++tick) {
        ItemMenu_UpdateToggleMenu(toggle, player);
    }
    player->inputFlags = 0;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.entries[0].state == 1 && s_updated == 1,
               "a selected entry switches on and updates");
    s_updateResult = 0;
    ItemMenu_UpdateToggleMenu(toggle, player);
    Test_Check(menu.entries[0].state == 0 && menu.entries[0].transitionStep == -5,
               "a failing update switches its entry off");

    static const int rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const int before = menu.m_FrameCount;
        for (int tick = 0; tick < rates[i]; ++tick) {
            ItemMenu_UpdateToggleMenu(toggle, player);
            Test_Check(menu.m_ItemAlphaFade >= -5 && menu.m_ItemAlphaFade < 5,
                       "the blink stays in its range");
        }
        Test_Check(menu.m_FrameCount == before + rates[i], "every tick counts one frame");
    }
    Test_Check(menu.entries[0].transitionStep == 0 && menu.active == 0,
               "the bounce settles at rest");
    free(player);
}

static void draw(void) {
    CItemMenu menu;
    ToggleMenu *toggle = (ToggleMenu *)&menu;
    SharedPlayer *player = calloc(1, sizeof *player);
    GameplayCamera camera;
    TestImage *image = TestImage_Intensity(1, 1);
    Test_Check(player != NULL, "player");
    memset(&camera, 0, sizeof camera);
    camera.viewWidth = 480;
    camera.viewHeight = 360;
    ItemMenu_ResetEntries(&menu);
    for (int i = 1; i <= 4; ++i) {
        add(&menu, i, NULL, NULL);
    }
    g_screenImageResourcesEnabled = 1;
    g_resourceTable = image->table;
    Test_Frame(1337, 777);

    menu.active = 2;
    menu.m_ModePos = 5;
    ItemMenu_DrawEntries(toggle, player);
    Test_Check(g_record.images == 0, "a player with no view draws nothing");
    player->view = (void *)&camera;
    ItemMenu_DrawEntries(toggle, player);
    Test_Check(g_record.images == 4, "an open menu draws its four entries");
    for (int i = 0; i < 4; ++i) {
        menu.entries[i].state = 1;
        menu.entries[i].transitionFrame = 4 - i;
    }
    Test_Reset();
    menu.m_LastItemPos = SHRT_MIN;
    menu.m_ItemAlphaFade = SHRT_MIN;
    menu.m_ModePos = UCHAR_MAX;
    ItemMenu_DrawEntries(toggle, player);
    Test_Check(g_record.images == 8,
               "active items and the open menu both draw with a hostile cursor");

    ItemMenu_ResetEntries(&menu);
    Test_Reset();
    ItemMenu_DrawEntries(toggle, player);
    Test_Check(g_record.images == 0, "an empty closed menu draws nothing");
    Test_FrameEnd();
    g_resourceTable = NULL;
    g_screenImageResourcesEnabled = 0;
    TestImage_Free(image);
    free(player);
}

static void boot_memory(void) {
    g_systemBootMarker = 0;
    Test_Check(ItemMenu_RestoreBootMemory() == 0 && g_systemBootMarker == 1 &&
                   g_systemBootMarkerComparison == 1,
               "a first boot is cold");
    Test_Check(ItemMenu_RestoreBootMemory() == 0 && g_systemBootMarkerComparison == 0 &&
                   s_sessions == 2,
               "a second boot is warm");
    g_systemBootMarkerComparison = 1;
    const u32 addresses[] = {0, 1, 0x7FFFFFFF, 0x80000000, UINT32_MAX};
    for (size_t i = 0; i < sizeof addresses / sizeof addresses[0]; ++i) {
        const s32 restorable = ItemMenu_IsRestorableAddress(addresses[i]);
        Test_Check(restorable == 0 || restorable == 1, "any address answers yes or no");
    }
    ItemMenu_RestoreBootMemoryNoOp();
    ItemMenu_IsRestorableAddressNoOp();
}

void Test_ItemMenu(void) {
    entries();
    update();
    draw();
    boot_memory();
}
