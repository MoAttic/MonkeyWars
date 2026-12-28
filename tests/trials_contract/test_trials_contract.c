/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The four headers of the Trials contract stand together in one unit, and the numbers they share with the cartridge, the packs
 * and the menus agree. */
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_unlock.h"
#include "test_check.h"
#include "ui/screens/climb_screens.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"

static_assert((int)TRIALS_STAGES_MOST == (int)TRIALS_PAGE_ROOMS, "the map draws every room of a page");
static_assert((int)TRIALS_PAGE_STRIDE > (int)TRIALS_CELLS, "a cell never runs into the next page");
static_assert((int)TRIALS_CELLS <= 64, "one 64 bit word holds the open rooms of a page");
static_assert((int)CLIMB_SLOTS == (int)TRIALS_WEAPON_SLOTS && (int)CLIMB_CHOICES == (int)TRIALS_OFFERS,
              "the pages show every slot and every offer");
static_assert((int)CONSOLE_CLIMB_WEAPONS == (int)TRIALS_WEAPON_SLOTS, "the upper rack shows every weapon slot");
static_assert((int)CONSOLE_CLIMB_LIFELINES == (int)TRIALS_LIFELINE_SLOTS, "the lower rack shows every lifeline");
static_assert(sizeof((TrialsClimb *)nullptr)->weapon / sizeof(int) == TRIALS_WEAPON_SLOTS &&
                  sizeof((TrialsClimb *)nullptr)->lifeline / sizeof(int) == TRIALS_LIFELINE_SLOTS,
              "the map record holds every slot");
/* One seat for the player and one for the ally beside the fighters of a room. */
static_assert((int)TRIALS_ROOM_BOTS + 2 == 8, "a room leaves a seat for the player and one for the ally");
static_assert((int)TRIALS_ROOM_BOTS <= (int)(sizeof((Preset *)nullptr)->opponents / sizeof((Preset *)nullptr)->opponents[0]),
              "a preset holds every fighter of a room");

static_assert((int)PARTNER_MODE_RUN == (int)PLAY_MODE_TRIALS_GRAPH, "a partner joins a run too");

static_assert(_Generic(&TrialsStore_StepDone, Pack_StepDoneFn: true, default: false),
              "the progress of the packs takes the finished steps of the Trials as they are");

/** The numbers of rooms and the wheel places of the weapon slots. */
static void numbers_hold(void) {
    const TrialsRoomId gate = TRIALS_PAGE_STRIDE + 5 * TRIALS_COLUMNS + 3;

    Test_Check(TrialsRoom_Page(gate) == 1 && TrialsRoom_Column(gate) == 3 && TrialsRoom_Floor(gate) == 12,
               "the gate of the second page stands on floor 12 in the middle");
    Test_Check(TrialsRoom_Floor(0) == 1, "the first room stands on floor 1");
    int before = -1;
    for (int slot = 0; slot < TRIALS_WEAPON_SLOTS; slot++) {
        const int place = TrialsRun_WheelPlace(slot);
        Test_Check(place > before && place < 8, "each slot has its own place on the weapon wheel");
        before = place;
    }
}

int main(void) {
    numbers_hold();
    return 0;
}
