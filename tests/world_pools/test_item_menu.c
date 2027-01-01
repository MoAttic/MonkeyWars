/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The item menu of a player: what ItemMenu_SetEntry stores is what the menu update reads back, a failing entry
 * switches itself off, and the cursor stops on a menu with nothing in it. The real unit runs. */
#include "TYPES.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "ITEMMENU/ITEMMENU.H"
#include "test_check.h"

extern void ItemMenu_UpdateToggleMenu(ToggleMenu *menu, SharedPlayer *input);

double g_tickSeconds = 1.0 / 30.0; /* each frame of the test is one step of the menu */

static SharedPlayer player;
static int selects, updates, failing;
static CItem *selected_item;

static s32 on_select(void *input, CItem *item)
{
    Test_Check(input == &player, "a callback gets its player");
    selected_item = item;
    selects++;
    return 1;
}

static s32 on_update(void *input, CItem *item)
{
    (void)input;
    (void)item;
    updates++;
    return 1;
}

static s32 on_failed_update(void *input, CItem *item)
{
    (void)input;
    (void)item;
    failing++;
    return 0;
}

static ToggleMenu *menu(void)
{
    return (ToggleMenu *)&player.toggleMenu;
}

static s32 add(s32 key, void *select, void *update)
{
    return ItemMenu_SetEntry((char *)&player.toggleMenu, 1, key, 2045, 0, 0.0f, 0, select, update);
}

static void frame(int held, int pressed)
{
    player.inputFlags = held;
    player.actionFlags = pressed;
    ItemMenu_UpdateToggleMenu(menu(), &player);
}

int main(void)
{
    CItemMenu *items = &player.toggleMenu;
    int i;

    ItemMenu_ResetEntries(items);
    Test_Check(ItemMenu_AdvanceSelection(menu(), 0) >= 0 && ItemMenu_AdvanceSelection(menu(), 1) >= 0,
               "a menu with no entry does not spin");

    ItemMenu_ResetEntries(items);
    Test_Check(add(0, (void *)on_select, (void *)on_update) == 1, "an entry is stored");
    for (i = 0; i < 5; i++) {
        frame(0x20, 0);
    }
    Test_Check(items->active == 2, "holding the button opens the menu");
    frame(0, 0);
    Test_Check(selects == 1 && selected_item == &items->entries[0], "release runs the select callback of the entry");
    Test_Check(items->entries[0].state == 1 && updates == 1, "the entry is on and its update callback runs");

    ItemMenu_ResetEntries(items);
    add(0, 0, (void *)on_update);
    add(1, 0, (void *)on_failed_update);
    items->m_LastItemPos = 0;
    items->entries[1].state = 1;
    frame(0, 0);
    Test_Check(failing == 1 && items->entries[1].state == 0, "a failing entry switches itself off");
    Test_Check(items->entries[0].state == 0, "the selected entry is left alone");
    Test_Check(ItemMenu_AdvanceSelection(menu(), 0) == 1 && ItemMenu_AdvanceSelection(menu(), 0) == 0 &&
                   ItemMenu_AdvanceSelection(menu(), 1) == 1,
               "the cursor wraps over the empty entries both ways");

    ItemMenu_ResetEntries(items);
    add(0x101, 0, 0);
    add(0x101, 0, 0);
    Test_Check(items->entries[1].active == 0, "a key past one byte finds its own entry again");
    puts("item_menu: ok");
    return 0;
}
