/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The roles of Frag Tag and Capture the Flag on the match of MoTech: who may take one, who holds one and what ends it. */
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MODE_OBJECTS.H"
#include "modes/modes.h"
#include "test_check.h"

enum { SEATS = COM_SEAT_MAX, INDIVIDUAL = 2, TEAMS = 3 };

struct Shared_Game g_gameSettings;

/** Gives the record of a seat. */
static Shared_PlayerSettingsRecord *seat(int place) { return &g_gameSettings.playerSettings[place]; }

/** Starts a match of some seats. */
static void start(int kind, int players) {
    g_gameSettings = (struct Shared_Game){0};
    for (int i = 0; i < players; i++) {
        seat(i)->enabled = 1;
    }
    G_RolesStart(kind);
}

/** Counts the players that the others hunt. */
static int hunted(void) {
    int count = 0;
    for (int i = 0; i < SEATS; i++) {
        count += G_IsHunted(seat(i));
    }
    return count;
}

/** Checks that a match without roles, or no match, answers no to everything and gives no flag. */
static void check_nothing(const char *what) {
    Test_Check(!G_FragTagRuns() && !G_CaptureRuns() && !G_FlagIsCarried() && !G_FlagIsFree() && hunted() == 0, what);
    Test_Check(!G_FlagClaim(seat(0)) && hunted() == 0, "no flag is given where none is");
    G_RolesClear(seat(0));
    G_FlagCapture(seat(0));
    G_MonkeyFree(seat(0));
}

static void check_kinds(void) {
    check_nothing("before the first match nobody has a role");
    for (int kind = -1; kind <= MODES_KIND_FIRST; kind++) {
        start(kind, SEATS);
        Test_Check(G_FragTagRuns() == (kind == MODES_KIND_FRAG_TAG), "Frag Tag runs in its own match type alone");
        Test_Check(G_CaptureRuns() == (kind == MODES_KIND_CAPTURE_THE_FLAG), "and so does Capture the Flag");
        Test_Check(hunted() == 0 && !G_FlagIsCarried(), "a match starts without a role");
    }
    start(INDIVIDUAL, SEATS);
    check_nothing("Blood Lust has no role");
    start(TEAMS, SEATS);
    check_nothing("Team Blood Lust has no role");
    Test_Check(motech_game_mode_check(&g_mode_frag_tag) == MOTECH_OK &&
                   motech_game_mode_check(&g_mode_capture_the_flag) == MOTECH_OK,
               "MoTech takes both tables");
    Test_Check(Modes_KindOf(g_mode_frag_tag.id) == -1 && Modes_KindOf(g_mode_capture_the_flag.id) == -1,
               "the menus of the modes do not list them");
}

/** An item that only a role can use is offered in the match that has the role. */
static void check_items(void) {
    enum { HEALTH = 3012, RETALIATION = 3030, FLAG = 3031, RANDOM_POWER = 3032 };
    for (int kind = -1; kind <= MODES_KIND_FIRST; kind++) {
        start(kind, SEATS);
        Test_Check(G_RolesOfferItem(RETALIATION) == (kind == MODES_KIND_FRAG_TAG), "the Retaliation is offered in Frag Tag alone");
        Test_Check(G_RolesOfferItem(FLAG) == (kind == MODES_KIND_CAPTURE_THE_FLAG), "the flag is offered in Capture the Flag alone");
        Test_Check(G_RolesOfferItem(HEALTH) && G_RolesOfferItem(RANDOM_POWER), "every match offers the other items");
    }
    start(MODES_KIND_CAPTURE_THE_FLAG, SEATS);
    Test_Check(G_FlagClaim(seat(0)) && !G_RolesOfferItem(FLAG), "no second flag is offered while a player carries it");
}

/** Every object of a match type is there in its own type alone, and every other number in all of them. */
static void check_objects(void) {
    static const struct {
        ModeObjectForm form;
        int32_t number;
        int kind; /* -1 for an object of no match type */
    } objects[] = {
        {MODE_OBJECT_ACTOR, 1613, -1}, {MODE_OBJECT_ACTOR, 1614, MODES_KIND_FRAG_TAG}, {MODE_OBJECT_ACTOR, 1615, -1},
        {MODE_OBJECT_ACTOR, 1618, -1}, {MODE_OBJECT_ACTOR, 1619, MODES_KIND_CAPTURE_THE_FLAG},
        {MODE_OBJECT_ACTOR, 1620, MODES_KIND_CAPTURE_THE_FLAG}, {MODE_OBJECT_ACTOR, 1621, MODES_KIND_CAPTURE_THE_FLAG},
        {MODE_OBJECT_ACTOR, 1622, MODES_KIND_CAPTURE_THE_FLAG}, {MODE_OBJECT_ACTOR, 1623, -1}, {MODE_OBJECT_ACTOR, 3030, -1},
        {MODE_OBJECT_ITEM, 3029, -1}, {MODE_OBJECT_ITEM, 3030, MODES_KIND_FRAG_TAG},
        {MODE_OBJECT_ITEM, 3031, MODES_KIND_CAPTURE_THE_FLAG}, {MODE_OBJECT_ITEM, 3032, -1}, {MODE_OBJECT_ITEM, 1614, -1},
        {MODE_OBJECT_ITEM, INT32_MIN, -1}, {MODE_OBJECT_ACTOR, INT32_MAX, -1}};
    for (int kind = -1; kind <= MODES_KIND_FIRST; kind++) {
        start(kind, SEATS);
        for (size_t i = 0; i < sizeof objects / sizeof objects[0]; i++) {
            Test_Check(G_ModeHasObject(objects[i].form, objects[i].number) == (objects[i].kind < 0 || objects[i].kind == kind),
                       "an object of a match type is there in that type alone");
        }
        Test_Check(G_ModeNeedsObjects(kind) == (kind == MODES_KIND_FRAG_TAG || kind == MODES_KIND_CAPTURE_THE_FLAG),
                   "two match types need objects of their own");
    }
}

static void check_monkeys(void) {
    start(MODES_KIND_FRAG_TAG, SEATS);
    for (int i = 0; i < SEATS; i++) {
        G_MonkeyMark(seat(i));
        Test_Check(G_IsMonkey(seat(i)) && !G_HasFlag(seat(i)) && hunted() == i + 1, "any number of players can be monkeys");
    }
    G_MonkeyMark(seat(3));
    Test_Check(hunted() == SEATS, "a monkey stays one");
    G_MonkeyFree(seat(3));
    G_MonkeyFree(seat(3));
    Test_Check(!G_IsMonkey(seat(3)) && hunted() == SEATS - 1, "one monkey is freed alone");
    G_RolesClear(seat(4));
    Test_Check(!G_IsMonkey(seat(4)) && hunted() == SEATS - 2, "a new round frees a monkey");
    Test_Check(!G_FlagClaim(seat(3)) && !G_FlagIsFree(), "Frag Tag has no flag");
    start(MODES_KIND_FRAG_TAG, 2);
    Test_Check(hunted() == 0, "the next match has no monkey of the last one");
}

/** One player carries the flag. Nobody else gets it before a capture, a fall, a new round or a new match frees it. */
static void check_flag(void) {
    start(MODES_KIND_CAPTURE_THE_FLAG, SEATS);
    for (int carrier = 0; carrier < SEATS; carrier++) {
        Test_Check(G_FlagClaim(seat(carrier)), "a free flag is claimed");
        for (int other = 0; other < SEATS; other++) {
            Test_Check(!G_FlagClaim(seat(other)), "a carried flag is claimed by nobody, its carrier included");
            Test_Check(G_HasFlag(seat(other)) == (other == carrier), "the carrier keeps it");
            if (other != carrier) {
                G_FlagCapture(seat(other));
                G_RolesClear(seat(other));
            }
        }
        Test_Check(G_FlagIsCarried() && !G_FlagIsFree() && hunted() == 1 && !G_IsMonkey(seat(carrier)), "what the others do does not free it");
        if (carrier % 2 == 0) {
            G_FlagCapture(seat(carrier));
        } else {
            G_RolesClear(seat(carrier));
        }
        Test_Check(!G_FlagIsCarried() && G_FlagIsFree() && hunted() == 0, "a capture and a fall free it");
    }
    Test_Check(G_FlagClaim(seat(0)), "a player that captured carries it again");
    G_RolesClear(seat(0));
    Test_Check(G_FlagClaim(seat(0)), "and so does one that fell with it");
    start(MODES_KIND_CAPTURE_THE_FLAG, SEATS);
    Test_Check(!G_FlagIsCarried() && hunted() == 0, "a new match has a free flag");
}

static void check_end(void) {
    start(MODES_KIND_CAPTURE_THE_FLAG, SEATS);
    Test_Check(G_FlagClaim(seat(1)), "the flag is claimed");
    G_RolesEnd();
    check_nothing("the end of a match takes the flag");
    start(MODES_KIND_FRAG_TAG, SEATS);
    G_MonkeyMark(seat(1));
    G_RolesEnd();
    check_nothing("the end of a match frees the monkey");
}

/** A player that joins after the start plays along. A record outside the match, as the title screen uses one, never does. */
static void check_seats(void) {
    start(MODES_KIND_CAPTURE_THE_FLAG, 1);
    Test_Check(G_FlagClaim(seat(SEATS - 1)) && G_HasFlag(seat(SEATS - 1)), "a late player claims the flag");
    Test_Check(!G_IsHunted(&g_gameSettings.defaults) && !G_IsHunted(nullptr), "a record without a seat has no role");
    G_RolesClear(&g_gameSettings.defaults);
    Test_Check(G_FlagIsCarried(), "and its round takes none");
    start(MODES_KIND_FRAG_TAG, 1);
    G_MonkeyMark(seat(SEATS - 1));
    Test_Check(G_IsMonkey(seat(SEATS - 1)), "a late player becomes the monkey");
}

int main(void) {
    check_kinds();
    check_items();
    check_objects();
    check_monkeys();
    check_flag();
    check_end();
    check_seats();
    return 0;
}
