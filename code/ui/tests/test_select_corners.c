/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_corners.c
 * @brief Who chooses for whom on character select and how two fighters share a corner, for the splits of people and bots.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../corner_split.h"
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
        Test_Check(player < SelectCrew_Hands(s_fighters) || pick == SELECT_NOBODY, "a controller with no player has no pick");
        if (pick == SELECT_NOBODY) {
            continue;
        }
        Test_Check(pick >= first && pick < first + SELECT_SET && s_fighters[pick].seated && !s_fighters[pick].ready, "a pick is on show and open");
        Test_Check(!corner[pick % SELECT_CORNERS], "one fighter at a time is chosen in a corner");
        Test_Check(SelectCrew_Seat(&s_crew, s_fighters, player) == pick - first, "the input of the player moves its seat");
        corner[pick % SELECT_CORNERS] = true;
    }
}

/**
 * Tells whether a match of so many fighters is played to its end: every size of the first three sets, the first one with a
 * fighter in the last set, and the two largest.
 * @param total The fighters.
 * @return True for such a match.
 */
static bool is_played(int total) {
    return total <= 3 * SELECT_SET || total == COM_SEAT_MAX - SELECT_SET + 1 || total >= COM_SEAT_MAX - 1;
}

/** Every split of these matches comes to an end, whichever player presses first, and the sets follow in order. */
static void check_every_match(void) {
    for (int people = 0; people <= SELECT_HANDS; people++) {
        /* A controller with no player picks nobody (check_picks), so to start there is to start at the first player. */
        const int hands = people > 0 ? people : 1;
        for (int total = people > 0 ? people : 1; total <= COM_SEAT_MAX; total++) {
            for (int order = 0; is_played(total) && order < hands; order++) {
                seat(people, total - people);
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
        {{{.seated = true}, {.seated = true}}, SELECT_PLACE_NONE, SELECT_PLACE_NONE},
        {{{.seated = true, .ready = true}, {.seated = true}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
        {{{.seated = true, .ready = true}, {.seated = true, .chosen = true}}, SELECT_PLACE_NONE, SELECT_PLACE_WHOLE},
        {{{.seated = true, .ready = true}, {.seated = true, .ready = true}}, SELECT_PLACE_LEFT, SELECT_PLACE_RIGHT},
        {{{.seated = true, .chosen = true}, {.seated = true, .ready = true}}, SELECT_PLACE_WHOLE, SELECT_PLACE_NONE},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        SelectPlace places[2];
        SelectCorner_Places(cases[i].pair, places);
        Test_Check(places[0] == cases[i].first && places[1] == cases[i].second, "the corner shows its fighters in their places");
    }
    const MwuiCells bay = {18, 15, 68, 79};
    const MwuiGrow grow = {.x = -1.0f, .w = 1.0f};
    for (int i = 0; i <= 20; i++) {
        const float split = 0.05f * (float)i, gap = i > 0 && i < 20 ? SELECT_HALF_GAP : 0.0f;
        const MwuiCells left = SelectShare_Cells(bay, split, false), right = SelectShare_Cells(bay, split, true);
        const MwuiGrow one = SelectShare_Grow(grow, split, false), other = SelectShare_Grow(grow, split, true);
        Test_Check(left.x == bay.x && fabsf(right.x + right.w - bay.x - bay.w) < 1e-3f && fabsf(left.w + right.w + gap - bay.w) < 1e-3f,
                   "the two windows fill the bay but for the strip between them, at every share");
        Test_Check(one.x == grow.x && fabsf(one.x + one.w - other.x) < 1e-5f && fabsf(other.x + other.w - grow.x - grow.w) < 1e-5f, "and widen with it");
    }
    Test_Check(SelectShare_Cells(bay, 1.0f, false).w == bay.w && SelectShare_Cells(bay, 1.0f, true).w == 0.0f &&
                   SelectShare_Cells(bay, 0.0f, true).w == bay.w && SelectShare_Cells(bay, 0.0f, false).w == 0.0f,
               "one who has it alone has all of it");
}

/** Every fighter goes through the steps it has in one order: skin, team and level. */
static void check_steps(void) {
    for (unsigned mask = 0; mask < 8u; mask++) {
        const SelectNeeds needs = {.skin = (mask & 1u) != 0, .team = (mask & 2u) != 0, .level = (mask & 4u) != 0};
        SelectStep way[SELECT_STEP_DONE + 1] = {SELECT_STEP_FIGHTER};
        int steps = 1;
        for (int step = SELECT_STEP_SKIN; step <= SELECT_STEP_DONE; step++) {
            if (step == SELECT_STEP_DONE || (mask & 1u << (unsigned)(step - 1)) != 0) {
                way[steps++] = (SelectStep)step;
            }
        }
        for (int i = 0; i + 1 < steps; i++) {
            Test_Check(SelectStep_After(way[i], needs) == way[i + 1], "accept goes on past the steps it does not have");
        }
        Test_Check(SelectStep_Last(needs) == way[steps - 2] && SelectStep_After(SELECT_STEP_DONE, needs) == SELECT_STEP_DONE,
                   "one who is taken back stands on its last step, and nothing comes after the end");
        Test_Check(!needs.level || SelectStep_Last(needs) == SELECT_STEP_LEVEL, "the level of a bot is the last one");
    }
}

/** The one who chooses has the corner, shrinks to nothing for the next one and to half beside one who is ready, and turns back on the way. */
static void check_split(void) {
    CornerSplit split = {0};
    corner_split_aim(&split, 1.0f, false);
    Test_Check(corner_split_at(&split) == 1.0f && !corner_split_step(&split, 0.01), "the first one stands there at once");
    corner_split_aim(&split, 0.0f, false);
    float last = 1.0f;
    int steps = 0;
    while (corner_split_step(&split, 1.0 / 60.0)) {
        const float at = corner_split_at(&split);
        Test_Check(at <= last && at >= 0.0f, "its window shrinks without a jump back");
        last = at;
        Test_Check(++steps < 60, "and comes to an end");
    }
    Test_Check(corner_split_at(&split) == 0.0f && steps >= 20, "as long as the flash lasts");
    corner_split_aim(&split, 0.5f, false);
    (void)corner_split_step(&split, 0.1);
    const float half_way = corner_split_at(&split);
    corner_split_aim(&split, 0.0f, false);
    Test_Check(fabsf(corner_split_at(&split) - half_way) < 1e-6f, "a choice taken back turns it where it is");
    corner_split_aim(&split, 1.0f, true);
    Test_Check(corner_split_at(&split) == 1.0f, "the next set of fighters stands at once");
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
    check_split();
    return 0;
}
