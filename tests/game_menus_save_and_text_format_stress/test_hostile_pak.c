/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Controller Pak units against ports, card states and sizes no card holds. */
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/player_select.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern void *g_controllerPakNoteLists;

extern s32 Note_RefreshNotes(s32 ch);
extern s32 Note_UpdateStatus(s32 ch);
extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no,
                                   u8 *ext_name, u8 *company, u8 *code);
extern void Note_ProbeStatus(s32 kind);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
enum { PORTS = 4, CARD_BYTES = 123 * 256 };

static const s32 k_bad_ports[] = {INT_MIN, -1000, -1, PORTS, PORTS + 1, 1337, INT_MAX};
static const s32 k_bad_sizes[] = {INT_MIN, -1, 0, CARD_BYTES + 1, 0x10000, INT_MAX - 0xFF, INT_MAX};

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static void *block(size_t bytes, int fill) {
    void *memory = malloc(bytes);
    Test_Check(memory != NULL, "the test has memory");
    memset(memory, fill, bytes);
    return memory;
}

static void set_ports(int state, int status) {
    for (int port = 0; port < PORTS; ++port) {
        g_controllerPakChannelStates[port] = state;
        g_controllerPakChannelStatuses[port] = status;
    }
}

/** Every entry point refuses a port that does not exist and writes nothing. */
static void check_bad_ports(PakDirectory *directories) {
    set_ports(3, 0);
    g_controllerPakNoteLists = directories;
    for (size_t i = 0; i < COUNT_OF(k_bad_ports); ++i) {
        const s32 port = k_bad_ports[i];
        s32 file = 79;
        u8 bytes[32] = {0};

        Test_Check(Note_RefreshNotes(port) == -2, "refresh: no such port");
        Test_Check(Note_UpdateStatus(port) == 0, "status update: no such port");
        Test_Check(Note_CreateAndWriteNote(port, 16, bytes, bytes, &file, bytes, bytes, bytes) ==
                       -2,
                   "create: no such port");
        Note_ProbeStatus(port);
        Test_Check(Note_GetStatus(port) == -2, "status: no such port");
        Test_Check(Note_IsChannelReady(port) == 0, "ready: no such port");
        Test_Check(file == 79 && bytes[0] == 0, "a refused port writes nothing");
    }
}

/** A card that is not ready, sizes no card holds and a directory that was never claimed. */
static void check_bad_states(PakDirectory *directories) {
    for (int state = -1; state <= 4; ++state) {
        if (state == 3)
            continue;
        set_ports(state, 0);
        Test_Check(Note_GetStatus(0) == -2, "status: card not ready");
        Test_Check(Note_IsChannelReady(0) == (state == 2), "only state two waits for its setup");
    }
    set_ports(3, 0);
    for (size_t i = 0; i < COUNT_OF(k_bad_sizes); ++i) {
        s32 file = 9;
        Test_Check(
            Note_CreateAndWriteNote(0, k_bad_sizes[i], NULL, NULL, &file, NULL, NULL, NULL) == -1 &&
                file == 9,
            "create: no card holds the size");
    }
    g_controllerPakNoteLists = NULL;
    Test_Check(Note_RefreshNotes(0) == -2, "refresh: no directory");
    g_controllerPakNoteLists = directories;
}

/** The router of the card pages refuses a missing action, another owner and a kind it has no row
 * for. */
static void check_pak_router(void) {
    static const int owners[] = {INT_MIN, -1, 0, 18, 20, 29, 30, INT_MAX};
    MwuiAction action = {0};

    Test_Check(G_MenuPakAction(PLAYER_SELECT_OWNER, NULL) == MOTECH_ERR_INVALID, "no action");
    for (size_t i = 0; i < COUNT_OF(owners); ++i)
        Test_Check(G_MenuPakAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND,
                   "no card page of that owner");
    action.kind = MWUI_ACT_NONE;
    action.id = INT_MIN;
    Test_Check(G_MenuPakAction(PLAYER_SELECT_OWNER, &action) == MOTECH_OK, "nothing to do");
    action.kind = MWUI_ACT_LEVEL;
    Test_Check(G_MenuPakAction(PLAYER_SELECT_OWNER, &action) == MOTECH_ERR_INVALID,
               "no row of the page has a level");
    action.kind = 1337;
    Test_Check(G_MenuPakAction(PLAYER_SELECT_OWNER, &action) == MOTECH_ERR_INVALID, "no such kind");
}

int main(void) {
    PakDirectory *directories = block(PORTS * sizeof *directories, 0);

    check_bad_ports(directories);
    check_bad_states(directories);
    check_pak_router();
    g_controllerPakNoteLists = NULL;
    free(directories);
    return 0;
}
