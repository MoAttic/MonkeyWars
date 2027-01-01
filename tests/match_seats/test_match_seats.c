/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sixteen fighters, four humans and a view for each fighter: the seat rules of the match spec and the
 * player settings slot each attract seat takes. Pure data, no game and no disk. */
#include "game/include/PORT/RUNNER_MATCH.H"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

#include <string.h>

/** Every player count takes bots up to the last seat, and none past it. */
static void fighters(void) {
    for (int players = 1; players <= COM_MATCH_HUMANS; ++players) {
        Com_MatchSpec spec;
        Com_MatchSpecDefault(&spec);
        spec.players = players;
        spec.bots = COM_MATCH_SEATS - players;
        Test_Check(Com_MatchSpecValidate(&spec, nullptr, 0), "the humans and their bots fill the seats");
        ++spec.bots;
        Test_Check(!Com_MatchSpecValidate(&spec, nullptr, 0), "no fighter without a seat");
    }
}

/** Every seat is written and read back. A demo that names no cameras has four, and any count up to its bots when asked. */
static void seats(void) {
    Com_MatchSpec spec, back;
    char err[128] = "", text[COM_MATCH_TEXT_BYTES];
    Test_Check(Com_MatchSpecParse(&spec,
                                  "players=1 bots=15 chars=0,3,8,5,1,2,4,6,7,9,10,11,12,13,14,18 "
                                  "weapons=-,-,-,-,6,4,-,-,-,-,-,-,-,-,-,21",
                                  err, sizeof err) &&
                   spec.characters[5] == 2 && spec.characters[15] == 18 && spec.weapons[4] == 6 &&
                   spec.weapons[15] == 21 &&
                   Com_MatchSpecFormat(&spec, text, sizeof text) &&
                   Com_MatchSpecParse(&back, text, err, sizeof err) &&
                   !memcmp(&spec, &back, sizeof spec),
               "the text form holds every seat");
    for (int bots = 31; bots < COM_MATCH_SEATS; bots += 32) {
        Com_MatchSpecDefault(&spec);
        spec.bots = bots;
        spec.characters[bots] = 18;
        spec.weapons[bots] = 21;
        Test_Check(Com_MatchSpecFormat(&spec, text, sizeof text) && Com_MatchSpecParse(&back, text, err, sizeof err) &&
                       !memcmp(&spec, &back, sizeof spec),
                   "and the last seat of a match of 32 and of 64");
    }
    const char *six[] = {"6", "6"};
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecDemoArgs(&spec, 1, six, err, sizeof err) && spec.bots == 6 &&
                   spec.viewports == COM_MATCH_VIEWS_UNASKED,
               "six bots share four cameras");
    Test_Check(Com_MatchSpecDemoArgs(&spec, 2, six, err, sizeof err) && spec.bots == 6 &&
                   spec.viewports == 6,
               "six bots have six cameras when asked");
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

/** The attract seats take different slots, and each seat's weapon pins its own slot alone. */
static void attract_slots(void) {
    int slots[RUNNER_SEATS] = {4, 5, 6, 7, 3, 2, 1, 0};
    RunnerMatch demo = {.start = RUNNER_ATTRACT};
    for (int seat = 8; seat < RUNNER_SEATS; ++seat)
        slots[seat] = seat;
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) {
        Test_Check(Runner_AttractSlot(seat) == slots[seat],
                   "the cartridge's four slots, its other slots downward, then the new ones upward");
        demo.loadouts[seat] = -1;
    }
    Test_Check(Runner_SeatWeapon(&demo, slots[0]) == -1, "a seat with no weapon pins none");
    for (int seat = 0; seat < RUNNER_SEATS; ++seat)
        demo.loadouts[seat] = seat + 10;
    for (int seat = 0; seat < RUNNER_SEATS; ++seat)
        Test_Check(Runner_SeatWeapon(&demo, slots[seat]) == seat + 10,
                   "a seat's weapon pins its slot");
    Test_Check(Runner_SeatWeapon(&demo, -1) == -1 && Runner_SeatWeapon(&demo, RUNNER_SLOTS) == -1,
               "no slot, no weapon");
}

int main(void) {
    fighters();
    seats();
    views();
    attract_slots();
    return 0;
}
