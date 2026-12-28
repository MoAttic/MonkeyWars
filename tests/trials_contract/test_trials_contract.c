/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The four headers of the Trials contract stand together in one unit, and the numbers they share with the cartridge, the packs
 * and the menus agree. */
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "test_check.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trials_screens.h"

static_assert((int)TRIAL_MAP_ROOMS == 3 * (int)TRIALS_PAGE_ROOMS && (int)TRIAL_MAP_LINKS == 3 * (int)TRIALS_PAGE_LINKS,
              "the map draws every room and link of three pages");
static_assert((int)TRIALS_PAGE_STRIDE > (int)TRIALS_CELLS, "a cell never runs into the next page");
static_assert((int)TRIALS_CELLS <= 64, "one 64 bit word holds the open rooms of a page");
static_assert((int)UI_SELECT_BAG_ITEMS == (int)TRIALS_ITEMS, "the page of the items has a square for each kind");
/* One seat for the player and one for the ally beside the fighters of a room. */
static_assert((int)TRIALS_ROOM_BOTS + 2 == 8, "a room leaves a seat for the player and one for the ally");
static_assert((int)TRIALS_ROOM_BOTS <= (int)(sizeof((Preset *)nullptr)->opponents / sizeof((Preset *)nullptr)->opponents[0]),
              "a preset holds every fighter of a room");

static_assert((int)PARTNER_MODE_RUN == (int)PLAY_MODE_TRIALS_GRAPH, "a partner joins a run too");

/** The numbers of rooms. */
static void numbers_hold(void) {
    const TrialsRoomId gate = TRIALS_PAGE_STRIDE + 5 * TRIALS_COLUMNS + 3;

    Test_Check(TrialsRoom_Page(gate) == 1 && TrialsRoom_Column(gate) == 3 && TrialsRoom_Floor(gate) == 12,
               "the gate of the second page stands on floor 12 in the middle");
    Test_Check(TrialsRoom_Floor(0) == 1, "the first room stands on floor 1");
}

int main(void) {
    numbers_hold();
    return 0;
}
