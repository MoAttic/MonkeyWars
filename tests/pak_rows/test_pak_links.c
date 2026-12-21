/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The linked profile modules of the pak interface on the 64 bit build: the panel count, the local profile loaders, the
   join of a chosen profile, the save packet build and the start of a linked profile transfer. Each is checked against
   the byte offsets the cartridge records use. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern s32 PAKInterface_CountActivePlayerPanels(void);
extern void PAKInterface_LoadAllLinkedProfiles(void);
extern void PAKInterface_LoadLinkedPlayerProfile(s32 linkIndex);
extern s32 PAKInterface_JoinChosenProfile(s32 player);
extern void PAKInterface_BuildSavePacket(s32 index);
extern void PAKInterface_BeginLinkedProfileTransfer(s32 player);
extern void PAKInterface_ReassignLocalProfiles(void);

enum { PLAYERS = 4, LINKS = 4, SLOT_BYTES = 400, PANEL_BYTES = 2920, SAVED_PROFILE_OFFSET = 3004, PROFILE_ARRAY_BYTES = 1600 };

static struct {
    struct PakMenuController menu;
    unsigned char transfer_tail[sizeof(StatePAKInterfaceBeginLinkedProfileTransfer)];
    char root_token;
} arena;

__typeof__(g_pakProfileScreenState) g_pakProfileScreenState;
unsigned char g_localPlayerProfiles[PROFILE_ARRAY_BYTES];

static int next_link;
static s32 relabel_player;
static int relabel_calls;
static int crc_calls;
static void *crc_data;
static s32 crc_length, crc_seed;
static int sequence;
static int set_slot_at, refresh_at, control_rows_at;
static void *set_slot_root;
static s32 set_slot_player, set_slot_value, refresh_player, control_rows_player;

int PAKInterface_FindEmptyPlayerLink(void) { return next_link; }
void PAKInterface_RelabelSlotRows(s32 player) {
    relabel_player = player;
    ++relabel_calls;
}
void *XPlus_CopyBytes(void *destination, const void *source, s32 bytes) { return memcpy(destination, source, (size_t)bytes); }
s32 Note_Crc32(void *data, s32 length, s32 seed) {
    ++crc_calls;
    crc_data = data;
    crc_length = length;
    crc_seed = seed;
    return 0x5AA5;
}
void SmpOverlay_SetSlotValue(void *root, s32 player, s32 value) {
    set_slot_at = ++sequence;
    set_slot_root = root;
    set_slot_player = player;
    set_slot_value = value;
}
void PAKInterface_RefreshPlayerPanel(s32 player) {
    refresh_at = ++sequence;
    refresh_player = player;
}
void PAKInterface_UpdatePlayerControlRows(s32 player) {
    control_rows_at = ++sequence;
    control_rows_player = player;
}

static int initialized_profiles;

/* A reset profile is empty and has no owner. */
void Player_InitializeProfile(struct RecordPAKInterfaceReassignLocalProfiles *record) {
    memset(record, 0, SLOT_BYTES);
    record->owner = -1;
    ++initialized_profiles;
}

static struct PakMenuController *menu(void) { return &arena.menu; }

static void fill_slot(int player, int entry, unsigned char base) {
    int byte;
    for (byte = 0; byte < SLOT_BYTES; ++byte) menu()->players[player].slots[entry][byte] = (char)(base + byte);
}

static void set_up(void) {
    int link;
    memset(&arena, 0, sizeof arena);
    memset(g_localPlayerProfiles, 0xEE, sizeof g_localPlayerProfiles);
    test_guest_arena(&arena, sizeof arena);
    g_pakProfileScreenState.gword = test_guest_word(&arena.menu);
    arena.menu.root = (s32)test_guest_word(&arena.root_token);
    for (link = 0; link < LINKS; ++link) menu()->links[link].player = -1;
    next_link = -1;
    relabel_calls = 0;
    relabel_player = 0;
    crc_calls = 0;
    sequence = 0;
}

static unsigned char *profile(int index) { return &g_localPlayerProfiles[index * (long)SLOT_BYTES]; }

static void test_active_panel_count(void) {
    set_up();
    assert(PAKInterface_CountActivePlayerPanels() == 0);
    menu()->players[1].state = 3;
    menu()->players[3].state = 5;
    assert(PAKInterface_CountActivePlayerPanels() == 2);
    menu()->players[0].state = -1;
    menu()->players[2].state = 1;
    assert(PAKInterface_CountActivePlayerPanels() == 4);
}

static void test_load_all_linked_profiles(void) {
    int link;
    set_up();
    fill_slot(1, 2, 10);
    fill_slot(0, 3, 40);
    menu()->links[0].player = 1;
    menu()->links[0].entry = 2;
    menu()->links[2].player = 0;
    menu()->links[2].entry = 3;
    PAKInterface_LoadAllLinkedProfiles();
    for (link = 0; link < LINKS; ++link) {
        const int claimed = link == 0 || link == 2;
        const unsigned char base = link == 0 ? 10 : 40;
        int byte;
        for (byte = 0; byte < SLOT_BYTES; ++byte) {
            unsigned char want = claimed ? (unsigned char)(base + byte) : 0xEE;
            if (byte == 12 && claimed) want = (unsigned char)menu()->links[link].entry; /* the entry mark */
            if (byte == 13 && !claimed) want = 0xFF; /* the free link stamps -1 */
            assert(profile(link)[byte] == want);
        }
    }
}

static void test_load_linked_player_profile(void) {
    int byte;
    set_up();
    fill_slot(2, 1, 90);
    menu()->links[3].player = 2;
    menu()->links[3].entry = 1;
    PAKInterface_LoadLinkedPlayerProfile(3);
    for (byte = 0; byte < SLOT_BYTES; ++byte) {
        unsigned char want = (unsigned char)(90 + byte);
        if (byte == 12) want = 1; /* the slot mark */
        if (byte == 13) want = 2; /* the place mark */
        assert(profile(3)[byte] == want);
    }
    assert(profile(2)[0] == 0xEE && profile(2)[13] == 0xEE);
    PAKInterface_LoadLinkedPlayerProfile(1); /* a free link only stamps its place byte */
    assert(profile(1)[13] == 0xFF && profile(1)[12] == 0xEE && profile(1)[0] == 0xEE);
}

static void test_join_chosen_profile(void) {
    int byte;
    set_up();
    fill_slot(1, 2, 7);
    menu()->players[1].chosen = 2;
    /* A slot that is not in use joins nothing. */
    menu()->players[1].used[2] = 0;
    assert(PAKInterface_JoinChosenProfile(1) == 0 && relabel_calls == 0 && profile(0)[0] == 0xEE);
    /* With every place taken nothing joins either. */
    menu()->players[1].used[2] = 1;
    for (byte = 0; byte < LINKS; ++byte) menu()->links[byte].player = 3;
    assert(PAKInterface_JoinChosenProfile(1) == 0 && relabel_calls == 0);
    /* The first free place takes the profile, the empty link entry records it, and the rows relabel for no player. */
    menu()->links[0].player = 3;
    menu()->links[1].player = -1;
    menu()->links[2].player = -1;
    menu()->players[1].sub = 9;
    next_link = 3;
    assert(PAKInterface_JoinChosenProfile(1) == 1);
    assert(menu()->links[3].player == 0 && menu()->links[3].entry == 1 && menu()->links[3].state == 1);
    for (byte = 0; byte < SLOT_BYTES; ++byte) {
        unsigned char want = (unsigned char)(7 + byte);
        if (byte == 13) want = 1; /* the owner */
        assert(profile(1)[byte] == want);
    }
    assert(menu()->players[1].sub == 0 && relabel_calls == 1 && relabel_player == -1);
    /* No empty link entry still places the profile. */
    set_up();
    fill_slot(0, 0, 3);
    menu()->players[0].used[0] = 1;
    menu()->links[2].player = 1;
    next_link = -1;
    assert(PAKInterface_JoinChosenProfile(0) == 1 && profile(0)[0] == 3 && profile(0)[13] == 0);
    assert(menu()->links[0].state == 0 && menu()->links[0].player == -1);
}

static void test_build_save_packet(void) {
    int panel;
    for (panel = 0; panel < PLAYERS; ++panel) {
        int slot;
        set_up();
        for (slot = 0; slot < 4; ++slot) fill_slot(panel, slot, (unsigned char)(slot * 50 + panel));
        menu()->players[panel].profile = 1234 + panel;
        PAKInterface_BuildSavePacket(panel);
        assert(memcmp(&menu()->packet, menu()->players[panel].slots, PROFILE_ARRAY_BYTES) == 0);
        assert(menu()->packet.savedProfile == 1234 + panel);
        assert(menu()->packet.checksum == 0x5AA5u);
        assert(crc_calls == 1 && crc_data == (void *)&menu()->packet && crc_length == 1600 && crc_seed == 7);
        /* The profile word sits where the cartridge keeps it, 3004 bytes into the panel's 2920 byte stride. */
        assert(*(s32 *)((char *)menu() + panel * (long)PANEL_BYTES + SAVED_PROFILE_OFFSET) == 1234 + panel);
    }
}

static void test_begin_linked_profile_transfer(void) {
    set_up();
    menu()->links[0].player = 3;
    {
        StatePAKInterfaceBeginLinkedProfileTransfer *starter =
            (StatePAKInterfaceBeginLinkedProfileTransfer *)((char *)menu() + 1 * (long)PANEL_BYTES);
        StatePAKInterfaceBeginLinkedProfileTransfer *target =
            (StatePAKInterfaceBeginLinkedProfileTransfer *)((char *)menu() + 3 * (long)PANEL_BYTES);
        starter->reset = 5;
        target->step = 9;
        PAKInterface_BeginLinkedProfileTransfer(1);
        assert(starter->state == 17 && starter->reset == 0);
        assert(target->display == 2 && target->state == 2 && target->next == 13 && target->step == 3);
    }
    assert(set_slot_root == &arena.root_token && set_slot_player == 3 && set_slot_value == 0);
    assert(refresh_player == 3 && control_rows_player == -1);
    assert(set_slot_at == 1 && refresh_at == 2 && control_rows_at == 3); /* the slot is set first, the rows refresh last */
}

/* Profile 0 to 3 start with the first byte 10, 20, 30 and 40 and owners 5, 1, -1 and 3. Players 0 and 2 chose profiles
   2 and 0, so those swap. Profiles 1 and 3 were chosen by nobody and have owners, so they fill the first places that
   are still ownerless, 0 and then 1. Place 3 stays reset. */
static void test_reassign_local_profiles(void) {
    static const signed char owners[4] = {5, 1, -1, 3};
    int profile_index;
    set_up();
    initialized_profiles = 0;
    for (profile_index = 0; profile_index < 4; ++profile_index) {
        memset(profile(profile_index), 10 * (profile_index + 1), SLOT_BYTES);
        profile(profile_index)[13] = (unsigned char)owners[profile_index];
    }
    menu()->players[0].port = 2;
    menu()->players[1].port = -1;
    menu()->players[2].port = 0;
    menu()->players[3].port = -1;
    PAKInterface_ReassignLocalProfiles();
    assert(initialized_profiles == 4);
    assert(profile(0)[0] == 20 && profile(0)[13] == 1);
    assert(profile(1)[0] == 40 && profile(1)[13] == 3);
    assert(profile(2)[0] == 10 && profile(2)[13] == 5);
    assert(profile(3)[0] == 0 && profile(3)[13] == 0xFF);
    /* The packet holds the profiles as they were before the reset. */
    assert(menu()->packet.saved[2].player == -1 && ((unsigned char *)menu()->packet.saved)[2L * SLOT_BYTES] == 30);

    /* With everyone choosing and no ownerless place left, nothing else moves. */
    set_up();
    for (profile_index = 0; profile_index < 4; ++profile_index) {
        memset(profile(profile_index), 10 * (profile_index + 1), SLOT_BYTES);
        profile(profile_index)[13] = (unsigned char)profile_index;
        menu()->players[profile_index].port = 3 - profile_index;
    }
    PAKInterface_ReassignLocalProfiles();
    for (profile_index = 0; profile_index < 4; ++profile_index) assert(profile(profile_index)[0] == 10 * (4 - profile_index));
}

int main(void) {
    test_reassign_local_profiles();
    test_active_panel_count();
    test_load_all_linked_profiles();
    test_load_linked_player_profile();
    test_join_chosen_profile();
    test_build_save_packet();
    test_begin_linked_profile_transfer();
    puts("pak_links: ok");
    return 0;
}
