/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Six fighters, four humans and four views: the seat rules of the match spec and the player
 * settings slot each attract seat takes. Pure data, no game and no disk. */
#include "game/include/PORT/RUNNER_MATCH.H"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

#include <string.h>

/** Every player count takes up to six fighters, and no seventh. */
static void fighters(void) {
    for (int players = 1; players <= COM_MATCH_HUMANS; ++players) {
        Com_MatchSpec spec;
        Com_MatchSpecDefault(&spec);
        spec.players = players;
        spec.bots = COM_MATCH_SEATS - players;
        Test_Check(Com_MatchSpecValidate(&spec, nullptr, 0), "the humans and their bots make six");
        ++spec.bots;
        Test_Check(!Com_MatchSpecValidate(&spec, nullptr, 0), "no seventh fighter");
    }
}

/** Six seats are written and read back, and a demo of six bots has four cameras. */
static void seats(void) {
    Com_MatchSpec spec, back;
    char err[128] = "", text[256];
    Test_Check(Com_MatchSpecParse(&spec, "players=1 bots=5 chars=0,3,8,5,1,2 weapons=-,-,-,-,6,4",
                                  err, sizeof err) &&
                   spec.characters[5] == 2 && spec.weapons[4] == 6 &&
                   Com_MatchSpecFormat(&spec, text, sizeof text) &&
                   Com_MatchSpecParse(&back, text, err, sizeof err) &&
                   !memcmp(&spec, &back, sizeof spec),
               "the text form holds six seats");
    const char *six[] = {"6"};
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecDemoArgs(&spec, 1, six, err, sizeof err) && spec.bots == 6 &&
                   spec.viewports == COM_MATCH_VIEWS,
               "six bots share four cameras");
}

/** A view past the humans needs a bot to watch. */
static void views(void) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    spec.viewports = 2;
    Test_Check(Com_MatchSpecValidate(&spec, nullptr, 0), "one human and a watched bot");
    spec.bots = 0;
    Test_Check(!Com_MatchSpecValidate(&spec, nullptr, 0), "no bot to watch");
}

/** The six attract seats take six different slots, and each seat's weapon pins its own slot alone.
 */
static void attract_slots(void) {
    static const int slots[RUNNER_SEATS] = {4, 5, 6, 7, 3, 2};
    RunnerMatch demo = {.start = RUNNER_ATTRACT};
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) {
        Test_Check(Runner_AttractSlot(seat) == slots[seat],
                   "the cartridge's four slots, then the highest free");
        demo.loadouts[seat] = seat + 10;
    }
    for (int seat = 0; seat < RUNNER_SEATS; ++seat)
        Test_Check(Runner_SeatWeapon(&demo, slots[seat]) == seat + 10,
                   "a seat's weapon pins its slot");
    Test_Check(Runner_SeatWeapon(&demo, 0) == -1 && Runner_SeatWeapon(&demo, 1) == -1 &&
                   Runner_SeatWeapon(&demo, RUNNER_SLOTS) == -1,
               "no seat, no weapon");
}

int main(void) {
    fighters();
    seats();
    views();
    attract_slots();
    return 0;
}
