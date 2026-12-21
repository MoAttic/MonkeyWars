/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pak interface row modules on the 64 bit build: the slot rows, the control rows and the roster rows. Every row id,
   flag and label text is checked, with the label texts as 4 byte guest words. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern void PAKInterface_RelabelSlotRows(s32 player);
extern void PAKInterface_UpdatePlayerControlRows(s32 player);
extern void PAKInterface_LabelActiveProfileRows(s32 player);

enum { ROWS = 4 };
#define RECORD_BYTES 400L

/* The profile texts come first, so g_localPlayerProfiles can alias the start of the arena. */
struct {
    unsigned char profiles[ROWS * RECORD_BYTES];
    struct PakMenuController menu;
    struct Shared_Item items[ROWS];
    struct WidgetLabelTextView labels[ROWS];
    struct Label roster[ROWS];
    char item_window, roster_window, item_list;
} arena;
extern unsigned char g_localPlayerProfiles[ROWS * RECORD_BYTES] __attribute__((alias("arena")));

struct MatchSetupGlobals match_block;
struct Shared_Game;
extern struct Shared_Game g_gameSettings __attribute__((alias("match_block")));

__typeof__(g_pakProfileScreenState) g_pakProfileScreenState;
s8 g_profileSlotIndices[ROWS * RECORD_BYTES];
s8 g_profileSlotEnabledFlags[ROWS * RECORD_BYTES];

static int item_base;
static int focus_item;
static int connected[ROWS];
static int flag_value[ROWS];
static int flag_calls[ROWS];
static int lookups;
static int lookup_id[16];

static unsigned int word_of(const void *host) { return test_guest_word(host); }

void *Node_FindWidgetByResourceId(void *root, s32 id) {
    assert(lookups < 16);
    lookup_id[lookups++] = id;
    if (root == &arena.roster_window) {
        const int row = id == 698 ? 0 : id == 741 ? 1 : id == 742 ? 2 : id == 743 ? 3 : -1;
        assert(row >= 0);
        return &arena.roster[row];
    }
    assert(root == &arena.item_window);
    assert(id >= item_base && id < item_base + 2 * ROWS && (id - item_base) % 2 == 0);
    return &arena.items[(id - item_base) / 2];
}

void *SmpOverlay_GetSlotValue(void *list, s32 player) {
    assert(list == &arena.item_list && player >= 0 && player < ROWS);
    return focus_item < 0 ? 0 : &arena.items[focus_item];
}

void Widget_SetWidgetFlag100(MenuWidget *record, int enable) {
    int row;
    for (row = 0; row < ROWS; ++row)
        if ((void *)record == (void *)&arena.items[row]) {
            flag_value[row] = enable;
            ++flag_calls[row];
            return;
        }
    assert(!"flag set on an unknown item");
}

s32 Control_IsControllerConnected(s32 port) {
    assert(port >= 0 && port < ROWS);
    return connected[port];
}

static void set_up(int base) {
    int row;
    memset(&arena, 0, sizeof arena);
    memset(&match_block, 0, sizeof match_block);
    memset(g_profileSlotIndices, 0, sizeof g_profileSlotIndices);
    memset(g_profileSlotEnabledFlags, 0, sizeof g_profileSlotEnabledFlags);
    memset(connected, 0, sizeof connected);
    memset(flag_value, -1, sizeof flag_value);
    memset(flag_calls, 0, sizeof flag_calls);
    test_guest_arena(&arena, sizeof arena);
    item_base = base;
    focus_item = -1;
    lookups = 0;
    g_pakProfileScreenState.gword = word_of(&arena.menu);
    arena.menu.window.gword = word_of(&arena.item_window);
    arena.menu.list.gword = word_of(&arena.item_list);
    for (row = 0; row < ROWS; ++row) {
        arena.items[row].label.gword = word_of(&arena.labels[row]);
        arena.labels[row].text.gword = word_of(&arena.profiles[1]); /* a stale text every row must replace or clear */
        arena.menu.players[row].menuWidget.gword = word_of(&arena.roster_window);
    }
}

static unsigned int text_of(int row) { return arena.labels[row].text.gword; }

static void test_slot_rows(void) {
    int row;
    set_up(651);
    arena.menu.players[1].chosen = 2;
    g_profileSlotIndices[0 * RECORD_BYTES] = -1;
    g_profileSlotIndices[1 * RECORD_BYTES] = 0;
    g_profileSlotIndices[2 * RECORD_BYTES] = 3;
    g_profileSlotIndices[3 * RECORD_BYTES] = 0;
    focus_item = 2;
    PAKInterface_RelabelSlotRows(1);
    assert(lookups == 4 && lookup_id[0] == 651 && lookup_id[1] == 653 && lookup_id[2] == 655 && lookup_id[3] == 657);
    for (row = 0; row < ROWS; ++row) assert(flag_calls[row] == 1 && flag_value[row] == 0);
    assert(text_of(0) == 0);
    assert(text_of(1) == word_of(&arena.profiles[1 * RECORD_BYTES]));
    assert(text_of(2) == word_of(arena.menu.players[1].slots[2])); /* the focus row takes the chosen slot */
    assert(text_of(3) == word_of(&arena.profiles[3 * RECORD_BYTES]));

    set_up(651);
    g_profileSlotIndices[2 * RECORD_BYTES] = -1;
    focus_item = 2;
    PAKInterface_RelabelSlotRows(-1); /* no player: the focus is ignored */
    assert(text_of(2) == 0 && text_of(0) == word_of(&arena.profiles[0]));
}

static void test_control_rows(void) {
    int row;
    set_up(665);
    connected[0] = 1;
    connected[2] = 1;
    arena.menu.players[2].chosen = 1;
    focus_item = 3;
    PAKInterface_UpdatePlayerControlRows(2);
    assert(lookups == 4 && lookup_id[0] == 665 && lookup_id[1] == 667 && lookup_id[2] == 669 && lookup_id[3] == 671);
    for (row = 0; row < ROWS; ++row) {
        assert(flag_calls[row] == 1);
        assert(flag_value[row] == (connected[row] == 1 ? 0 : 1)); /* a row shows only without a controller */
        assert(text_of(row) == (row == 3 ? word_of(arena.menu.players[2].slots[1]) : 0));
    }

    set_up(665);
    focus_item = 1;
    PAKInterface_UpdatePlayerControlRows(-1);
    for (row = 0; row < ROWS; ++row) assert(text_of(row) == 0 && flag_value[row] == 1);
}

static void test_roster_rows(void) {
    set_up(0);
    /* Records 0 and 2 belong to player 1 and are live humans, 1 is disabled, 3 is a bot of player 1... */
    g_profileSlotIndices[0 * RECORD_BYTES] = 1;
    g_profileSlotIndices[1 * RECORD_BYTES] = 1;
    g_profileSlotIndices[2 * RECORD_BYTES] = 1;
    g_profileSlotIndices[3 * RECORD_BYTES] = 1;
    g_profileSlotEnabledFlags[1 * RECORD_BYTES] = 1;
    match_block.status[0].active = 1;
    match_block.status[1].active = 1;
    match_block.status[2].active = 1;
    match_block.status[3].active = 1;
    match_block.status[3].m_IsBot = 1;
    PAKInterface_LabelActiveProfileRows(1);
    assert(lookups == 2 && lookup_id[0] == 698 && lookup_id[1] == 741);
    assert(arena.roster[0].text.gword == word_of(&arena.profiles[0 * RECORD_BYTES]));
    assert(arena.roster[1].text.gword == word_of(&arena.profiles[2 * RECORD_BYTES]));
    assert(arena.roster[2].text.gword == 0 && arena.roster[3].text.gword == 0);

    /* Four live records take the four ids in order, and an inactive one is skipped. */
    set_up(0);
    {
        int record;
        for (record = 0; record < ROWS; ++record) {
            g_profileSlotIndices[record * RECORD_BYTES] = 2;
            match_block.status[record].active = 1;
        }
        match_block.status[0].active = 0;
    }
    PAKInterface_LabelActiveProfileRows(2);
    assert(lookups == 3 && lookup_id[0] == 698 && lookup_id[1] == 741 && lookup_id[2] == 742);
    assert(arena.roster[2].text.gword == word_of(&arena.profiles[3 * RECORD_BYTES]));

    /* Another player's records label nothing. */
    set_up(0);
    g_profileSlotIndices[0] = 3;
    match_block.status[0].active = 1;
    PAKInterface_LabelActiveProfileRows(0);
    assert(lookups == 0);
}

int main(void) {
    test_slot_rows();
    test_control_rows();
    test_roster_rows();
    puts("pak_rows: ok");
    return 0;
}
