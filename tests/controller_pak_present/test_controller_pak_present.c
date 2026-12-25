/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each port reports its own Controller Pak from the status record the pad query filled, and a card that is pulled and put
 * back is noticed on that port only. The cards sit behind a fake file seam that never touches the disk. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "input/in_pak.h"
#include "input/in_script.h"
#include "test_check.h"

#include <string.h>

extern void Control_EnableAllControllerPaks(void);
extern s32 Control_TakePakChange(s32 controllerPort);

static MoTechCvarRegistry *cvars;

/** No card file exists yet, so every named card is a new one. */
static MoTechFsKind no_file(void *self, const char *path)
{
    (void)self, (void)path;
    return MOTECH_FS_MISSING;
}

/** No card file exists, so there is never one to read. */
static int read_nothing(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self, (void)path, (void)max, (void)data, (void)size;
    return MOTECH_ERR_NOT_FOUND;
}

/** Takes every save. */
static int take_save(void *self, const char *path, const void *data, size_t size)
{
    (void)self, (void)path, (void)data, (void)size;
    return MOTECH_OK;
}

static const MoTechFs card_files = {.kind = no_file, .read = read_nothing, .write = take_save};

/** Puts a card in one port, or pulls it. */
static void set_card(int port, bool in)
{
    char name[] = "in_pak1";
    name[6] = (char)('1' + port);
    Test_Check(motech_cvar_set(cvars, name, in ? "card.mpk" : "") == MOTECH_OK, "the slot takes the card file");
}

/** Queries the pads as the game does and checks that the ports of the mask, and no others, have a card. */
static void check_cards(unsigned mask)
{
    IN_PadStatusAll(g_controllerQueryStatus);
    for (int port = 0; port < IN_PLAYERS; port++)
        Test_Check(Control_IsControllerPakPresent(port) == (int)(mask >> port & 1u), "the port reports its own card");
}

int main(void)
{
    /* The query record alone: the error byte and the type of a port never read as a card. */
    for (int with = 0; with < IN_PLAYERS; with++) {
        for (int port = 0; port < IN_PLAYERS; port++)
            g_controllerQueryStatus[port] = (IN_ContStatus){.type = 0xFFFF, .status = IN_CONT_CARD_PULL, .errno_ = 0xFF};
        g_controllerQueryStatus[with].status = IN_CONT_CARD_ON;
        for (int port = 0; port < IN_PLAYERS; port++)
            Test_Check(Control_IsControllerPakPresent(port) == (port == with), "only the status byte of the port counts");
    }

    cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr && IN_PakInit(cvars, &card_files) == MOTECH_OK, "the card slots start");

    /* A port without a controller has no card, even with a card file. Player 1 always has a controller. */
    for (int port = 0; port < IN_PLAYERS; port++)
        set_card(port, true);
    check_cards(1u);
    Test_Check(Control_IsControllerConnected(0) == 1 && Control_IsControllerConnected(1) == 0 &&
                   Control_IsControllerConnected(2) == 0 && Control_IsControllerConnected(3) == 0,
               "only player 1 has a controller");

    for (int port = 0; port < IN_PLAYERS; port++) {
        Test_Check(IN_ScriptPad(port, 0, 0, 0) == MOTECH_OK, "the port gets a controller");
        set_card(port, false);
    }
    check_cards(0u);
    for (int port = 0; port < IN_PLAYERS; port++) {
        Test_Check(Control_IsControllerConnected(port) == 1, "a controller without a card is connected");
        set_card(port, true);
        check_cards(1u << port);
        set_card(port, false);
    }

    /* A card that is pulled and put back raises the change of its own port once. */
    Control_EnableAllControllerPaks();
    for (int port = 0; port < IN_PLAYERS; port++) {
        for (int step = 0; step < 3; step++) {
            set_card(port, step != 1);
            IN_PadStatusAll(g_controllerQueryStatus);
            Control_TrackControllerPakChanges();
        }
        for (int other = 0; other < IN_PLAYERS; other++)
            Test_Check(Control_TakePakChange(other) == (other == port), "only the port of the card changed");
        Test_Check(Control_TakePakChange(port) == 0, "the change is taken once");
        set_card(port, false);
        IN_PadStatusAll(g_controllerQueryStatus);
    }
    motech_cvar_registry_destroy(cvars);
    return 0;
}
