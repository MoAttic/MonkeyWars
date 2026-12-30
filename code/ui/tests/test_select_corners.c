/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_corners.c
 * @brief Who chooses for whom on character select and how two fighters share a corner, for every split of 1 to 16 fighters.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../screens/select_corners.h"

static SelectFighter s_fighters[COM_SEAT_MAX];
static SelectCrew s_crew;

/**
 * Seats a new match, its people first.
 * @param people How many people fight.
 * @param bots How many bots fight.
 */
static void seat(int people, int bots) {
    memset(s_fighters, 0, sizeof s_fighters);
    memset(&s_crew, 0, sizeof s_crew);
    for (int i = 0; i < people + bots; i++) {
        s_fighters[i] = (SelectFighter){.seated = true, .bot = i >= people};
    }
    SelectCrew_Assign(&s_crew, s_fighters);
}

/**
 * Makes the fighter of a player ready, as an accept does.
 * @param player The player.
 */
static void confirm(int player) {
    const int fighter = s_crew.picks[player];
    Test_Check(fighter != SELECT_NOBODY && SelectCrew_Player(&s_crew, s_fighters, fighter) == player, "the player has somebody to choose for");
    SelectCrew_Confirmed(&s_crew, player, fighter);
    s_fighters[fighter].ready = true;
    SelectCrew_Assign(&s_crew, s_fighters);
}

/**
 * Takes the last choice of a player back, as back does.
 * @param player The player.
 * @return The fighter, SELECT_NOBODY for none.
 */
static int take_back(int player) {
    const int last = SelectCrew_Last(&s_crew, s_fighters, player, 0, COM_SEAT_MAX);
    if (last != SELECT_NOBODY) {
        SelectCrew_Reopened(&s_crew, player, last);
        s_fighters[last].ready = false;
        SelectCrew_Assign(&s_crew, s_fighters);
    }
    return last;
}

/**
 * Counts the fighters who are not ready.
 * @return The count.
 */
static int open_fighters(void) {
    int count = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        count += s_fighters[i].seated && !s_fighters[i].ready;
    }
    return count;
}

/** Checks what holds at every moment: nobody shares a fighter, every pick is on show and one fighter at a time is chosen in a corner. */
static void check_picks(void) {
    const int first = SelectCrew_First(s_fighters);
    bool corner[SELECT_CORNERS] = {false};
    for (int player = 0; player < SELECT_HANDS; player++) {
        const int pick = s_crew.picks[player];
        if (pick == SELECT_NOBODY) {
            continue;
        }
        Test_Check(pick >= first && pick < first + SELECT_SET && s_fighters[pick].seated && !s_fighters[pick].ready, "a pick is on show and open");
        Test_Check(!corner[pick % SELECT_CORNERS], "one fighter at a time is chosen in a corner");
        Test_Check(SelectCrew_Seat(&s_crew, s_fighters, player) == pick - first, "the input of the player moves its seat");
        corner[pick % SELECT_CORNERS] = true;
    }
}

/** Every split of 2 to 16 fighters comes to an end, whichever player presses first, and the sets follow in order. */
static void check_every_match(void) {
    for (int people = 0; people <= SELECT_HANDS; people++) {
        for (int bots = 0; people + bots <= COM_SEAT_MAX; bots++) {
            for (int order = 0; people + bots > 0 && order < SELECT_HANDS; order++) {
                seat(people, bots);
                int last = 0;
                for (int presses = 0; open_fighters() > 0; presses++) {
                    Test_Check(presses < COM_SEAT_MAX, "each press makes one fighter ready");
                    check_picks();
                    Test_Check(SelectCrew_First(s_fighters) >= last, "no set comes back");
                    last = SelectCrew_First(s_fighters);
                    int player = order;
                    while (s_crew.picks[player] == SELECT_NOBODY) {
                        player = (player + 1) % SELECT_HANDS;
                        Test_Check(player != order, "somebody can always choose");
                    }
                    confirm(player);
                }
            }
        }
    }
}

/** A player who is ready moves on to the next open bot while the others still choose, and back leads the same way back. */
static void check_hands(void) {
    seat(2, 6);
    Test_Check(s_crew.picks[0] == 0 && s_crew.picks[1] == 1 && s_crew.picks[2] == SELECT_NOBODY, "each person starts on the own fighter");
    confirm(1);
    Test_Check(s_crew.picks[0] == 0 && s_crew.picks[1] == 2, "the first who is ready takes the first bot");
    confirm(1);
    confirm(1);
    Test_Check(s_crew.picks[1] == 5, "a bot waits for the fighter it shares the corner with");
    confirm(0);
    Test_Check(s_crew.picks[0] == 4 && s_crew.picks[1] == 5, "and comes once that one is ready");
    Test_Check(take_back(0) == 0 && s_crew.picks[0] == 0 && s_crew.picks[1] == 5, "back takes the last choice of the player alone");
    Test_Check(take_back(0) == SELECT_NOBODY, "and then there is none");
    Test_Check(take_back(1) == 3 && take_back(1) == 2 && take_back(1) == 1 && s_crew.picks[1] == 1, "the bots go back before the own fighter");

    seat(1, 0);
    confirm(0);
    Test_Check(s_crew.picks[0] == SELECT_NOBODY && SelectCrew_Seat(&s_crew, s_fighters, 0) == 0, "with nobody left a player stands on the last choice");
    Test_Check(SelectCrew_Seat(&s_crew, s_fighters, 1) == SELECT_NOBODY && SelectCrew_Seat(&s_crew, s_fighters, -1) == SELECT_NOBODY &&
                   SelectCrew_Seat(&s_crew, s_fighters, SELECT_CORNERS) == SELECT_NOBODY,
               "a controller with no player moves nothing");

    seat(0, 16);
    Test_Check(SelectCrew_Hands(s_fighters) == 1 && s_crew.picks[0] == 0 && s_crew.picks[1] == SELECT_NOBODY, "the first player chooses for bots alone");
    for (int i = 0; i < SELECT_SET; i++) {
        confirm(0);
    }
    Test_Check(SelectCrew_First(s_fighters) == SELECT_SET && s_crew.picks[0] == SELECT_SET, "the second eight follow the first");
    Test_Check(take_back(0) == SELECT_SET - 1 && SelectCrew_First(s_fighters) == 0, "and back leads to the first again");
    Test_Check(!SelectCrew_Open(s_fighters, -1) && !SelectCrew_Open(s_fighters, COM_SEAT_MAX) && !SelectCrew_Open(s_fighters, SELECT_SET),
               "a fighter out of the set on show is not open");
}

/** People 5 to 8 wait for the corner of people 1 to 4, choose no bot meanwhile and lose the corner again to one who goes back. */
static void check_eight_people(void) {
    seat(8, 8);
    for (int player = 0; player < SELECT_HANDS; player++) {
        const bool waits = player >= SELECT_CORNERS;
        Test_Check(s_crew.picks[player] == (waits ? SELECT_NOBODY : player), "the first four have the corners");
        Test_Check(SelectCrew_Seat(&s_crew, s_fighters, player) == (waits ? SELECT_NOBODY : player), "and the others move nothing");
    }
    confirm(0);
    Test_Check(s_crew.picks[4] == 4 && s_crew.picks[0] == SELECT_NOBODY, "person 5 takes the corner of person 1");
    Test_Check(take_back(0) == 0 && s_crew.picks[0] == 0 && s_crew.picks[4] == SELECT_NOBODY, "and gives it back");
    confirm(0);
    confirm(4);
    for (int player = 1; player < SELECT_CORNERS; player++) {
        confirm(player);
        confirm(player + SELECT_CORNERS);
    }
    Test_Check(SelectCrew_First(s_fighters) == SELECT_SET && s_crew.picks[0] == SELECT_SET, "the bots follow once every person is ready");

    seat(5, 3);
    confirm(1);
    Test_Check(s_crew.picks[1] == 5 && s_crew.picks[4] == SELECT_NOBODY, "a person who waits takes no bot");
    Test_Check(SelectCorner_Rack(2, true, true) == 2 && SelectCorner_Rack(2, false, true) == 6 && SelectCorner_Rack(2, false, false) == 2,
               "a rack goes over to the second player of its corner alone");
}

/** A corner shows the one who is chosen, and two who are ready side by side. */
static void check_places(void) {
    static const struct {
        SelectPair pair[2];
        SelectPlace first, second;
    } cases[] = {
        {{{0}, {0}}, SELECT_PLACE_NONE, SELECT_PLACE_NONE},
        {{{.seated = true, .chosen = true}, {0}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
        {{{.seated = true, .ready = true}, {0}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
        {{{.seated = true}, {0}}, SELECT_PLACE_NONE, SELECT_PLACE_NONE},
        {{{.seated = true, .leveled = true}, {.seated = true, .leveled = true}}, SELECT_PLACE_NONE, SELECT_PLACE_NONE},
        {{{.seated = true, .chosen = true, .leveled = true}, {0}}, SELECT_PLACE_OUTER, SELECT_PLACE_NONE},
        {{{.seated = true, .ready = true}, {.seated = true, .leveled = true}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
        {{{.seated = true, .ready = true}, {.seated = true, .chosen = true, .leveled = true}}, SELECT_PLACE_NONE, SELECT_PLACE_OUTER},
        {{{.seated = true, .ready = true, .leveled = true}, {.seated = true, .ready = true, .leveled = true}}, SELECT_PLACE_LEFT, SELECT_PLACE_RIGHT},
        {{{.seated = true, .chosen = true}, {.seated = true, .ready = true, .leveled = true}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        SelectPlace places[2];
        SelectCorner_Places(cases[i].pair, places);
        Test_Check(places[0] == cases[i].first && places[1] == cases[i].second, "the corner shows its fighters in their places");
    }
    Test_Check(!SelectPlace_IsRight(SELECT_PLACE_LEFT, true) && SelectPlace_IsRight(SELECT_PLACE_RIGHT, false) &&
                   !SelectPlace_IsRight(SELECT_PLACE_OUTER, false) && SelectPlace_IsRight(SELECT_PLACE_OUTER, true),
               "the outer half lies at the edge of the page");
    const MwuiCells bay = {18, 15, 68, 79}, left = SelectHalf_Cells(bay, false), right = SelectHalf_Cells(bay, true);
    Test_Check(left.x == bay.x && right.x + right.w == bay.x + bay.w && left.w == right.w && right.x - left.x - left.w == SELECT_HALF_GAP,
               "the halves fill the bay but for the strip between them");
    const MwuiGrow grow = {.x = -1.0f, .w = 1.0f}, one = SelectHalf_Grow(grow, false), other = SelectHalf_Grow(grow, true);
    Test_Check(one.x == -1.0f && other.x == -0.5f && one.w == 0.5f && other.w == 0.5f && other.x + other.w == grow.x + grow.w,
               "and widen with it");
}

/** A person chooses a fighter and a team, a bot its level between the two, and a match without teams ends one step earlier. */
static void check_steps(void) {
    static const struct {
        bool leveled, teams;
        SelectStep way[4];
        int steps;
    } cases[] = {{false, false, {SELECT_STEP_FIGHTER, SELECT_STEP_DONE}, 2},
                 {false, true, {SELECT_STEP_FIGHTER, SELECT_STEP_TEAM, SELECT_STEP_DONE}, 3},
                 {true, false, {SELECT_STEP_FIGHTER, SELECT_STEP_LEVEL, SELECT_STEP_DONE}, 3},
                 {true, true, {SELECT_STEP_FIGHTER, SELECT_STEP_LEVEL, SELECT_STEP_TEAM, SELECT_STEP_DONE}, 4}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        for (int step = 0; step + 1 < cases[i].steps; step++) {
            Test_Check(SelectStep_After(cases[i].way[step], cases[i].leveled, cases[i].teams) == cases[i].way[step + 1], "accept goes on in order");
            Test_Check(SelectStep_Before(cases[i].way[step + 1], cases[i].leveled, cases[i].teams) == cases[i].way[step], "and back the same way");
        }
        Test_Check(SelectStep_Before(SELECT_STEP_FIGHTER, cases[i].leveled, cases[i].teams) == SELECT_STEP_FIGHTER, "nothing comes before the fighter");
    }
}

/**
 * Runs the checks of the corners.
 * @return 0 when every check passed.
 */
int main(void) {
    check_every_match();
    check_hands();
    check_eight_people();
    check_places();
    check_steps();
    return 0;
}
