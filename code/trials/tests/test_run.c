/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A run through a map, played whole: the weapons and items it gives, the lives it takes, the pages it turns and its score. */
#include <string.h>

#include "motech/status.h"
#include "test_check.h"
#include "trials/trials_run.h"

enum { ADON = 5, FLOOR_SEVEN = 7, TURNS_MOST = 200 };

static const TrialsKit k_kits[TRIALS_RUN_SEATS] = {{.fighter = "base:5", .melee = 0, .ranged = 3},
                                               {.fighter = "base:0", .melee = 0, .ranged = 1, .bot = true}};
static const TrialsResult k_won = {.won = true, .seconds_left = 40}, k_lost = {.won = false};

/**
 * Starts a climb.
 * @param seats The players.
 * @return The run.
 */
static TrialsRun climb(int seats) {
    TrialsRun run;
    Test_Check(TrialsRun_Start(&run, Trials_Endless(), 42, k_kits, seats) == MOTECH_OK, "a climb starts");
    return run;
}

/**
 * Plays the room under the cursor.
 * @param run The run.
 * @param result How the match ended.
 */
static void play(TrialsRun *run, const TrialsResult *result) {
    Test_Check(TrialsRun_Enter(run) == MOTECH_OK && run->phase == TRIALS_PHASE_MATCH, "the room is entered");
    Test_Check(TrialsRun_Finish(run, result) == MOTECH_OK, "the result is taken");
}

/**
 * Finds the one weapon a seat carries beside its melee weapon.
 * @param run The run.
 * @param seat The seat.
 * @return The weapon.
 */
static int first_weapon(const TrialsRun *run, int seat) {
    int found = TRIALS_NO_WEAPON, count = 0;
    for (int slot = 1; slot < TRIALS_WEAPON_SLOTS; slot++) {
        if (run->seat[seat].weapon[slot] != TRIALS_NO_WEAPON) {
            found = (unsigned char)run->seat[seat].weapon[slot];
            Test_Check(TrialsRun_Fits(slot, found), "the weapon stands in a column that takes it");
            count++;
        }
    }
    Test_Check(count == 1, "a fighter starts with one weapon beside the melee weapon");
    return found;
}

/** The seed of a climb draws the weapon of each fighter. The run owns it, the chooser takes it and the same seed draws it again. */
static void draws_the_start(void) {
    enum { SEEDS = 48, MANY = 10 };
    unsigned seen = 0;
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        TrialsRun run, again;
        Test_Check(TrialsRun_Start(&run, Trials_Endless(), seed, k_kits, 2) == MOTECH_OK &&
                       TrialsRun_Start(&again, Trials_Endless(), seed, k_kits, 2) == MOTECH_OK,
                   "a climb starts");
        const int first = first_weapon(&run, 0), second = first_weapon(&run, 1);
        Test_Check(first != second && run.arsenal == (1U << (unsigned)first | 1U << (unsigned)second), "the arsenal holds both");
        for (int seat = 0; seat < 2; seat++) {
            const TrialsSeat *own = &run.seat[seat];
            Test_Check(memcmp(own->weapon, again.seat[seat].weapon, sizeof own->weapon) == 0, "a seed draws the same start");
            Test_Check(own->weapon[0] == 0 && own->kit.ranged == TRIALS_NO_WEAPON, "the melee weapon stays, the own ranged one goes");
            Test_Check(TrialsRun_Owns(&run, seat, first) && TrialsRun_Owns(&run, seat, second), "either fighter may carry it");
            int8_t rack[TRIALS_WEAPON_SLOTS];
            memcpy(rack, own->weapon, sizeof rack);
            Test_Check(TrialsRun_Arm(&run, seat, rack) == MOTECH_OK, "the chooser takes the start as it stands, empty slots and all");
        }
        seen |= 1U << (unsigned)first;
    }
    Test_Check(__builtin_popcount(seen) >= MANY, "climbs start with many different weapons");
}

/** Fixed weapons and the maps of packs draw nothing. */
static void keeps_the_own_start(void) {
    TrialsKit fixed = k_kits[0];
    fixed.fixed = true;
    TrialsRun run;
    Test_Check(TrialsRun_Start(&run, Trials_Endless(), 42, &fixed, 1) == MOTECH_OK && run.seat[0].weapon[1] == 3 && run.arsenal == 0 &&
                   run.seat[0].kit.ranged == 3,
               "fixed weapons stay in a climb");
    TrialsProvider map = *Trials_Endless();
    map.endless = false;
    Test_Check(TrialsRun_Start(&run, &map, 42, k_kits, 2) == MOTECH_OK && run.arsenal == 0, "a map with an end starts");
    Test_Check(run.seat[0].weapon[0] == 0 && run.seat[0].weapon[1] == 3 && run.seat[0].weapon[2] == TRIALS_NO_WEAPON,
               "the Mag 60 goes to the first column");
    Test_Check(run.seat[1].weapon[3] == 1 && run.seat[1].weapon[1] == TRIALS_NO_WEAPON, "the Boomerang goes to the third");
    Test_Check(TrialsRun_Owns(&run, 0, 3) && !TrialsRun_Owns(&run, 0, 1), "and each keeps the own weapon to itself");
}

/**
 * Counts what the bag holds.
 * @param run The run.
 * @return The items of every kind.
 */
static int held(const TrialsRun *run) {
    int count = 0;
    for (int item = 0; item < TRIALS_ITEMS; item++) {
        count += run->bag[item];
    }
    return count;
}

/** A climb starts with one item of any kind for the run, which its seed draws again. A map with an end gives none. */
static void starts_with_an_item(void) {
    enum { SEEDS = 200 };
    TrialsProvider map = *Trials_Endless();
    map.endless = false;
    unsigned seen = 0;
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        TrialsRun run, again;
        const int seats = 1 + (int)(seed % 2);
        Test_Check(TrialsRun_Start(&run, Trials_Endless(), seed, k_kits, seats) == MOTECH_OK &&
                       TrialsRun_Start(&again, Trials_Endless(), seed, k_kits, seats) == MOTECH_OK,
                   "a climb starts");
        Test_Check(held(&run) == 1, "one item for the run, not one for each seat");
        Test_Check(memcmp(run.bag, again.bag, sizeof run.bag) == 0, "a seed draws the same item");
        for (int item = 0; item < TRIALS_ITEMS; item++) {
            Test_Check(run.brought[item] == 0, "nothing is brought yet");
            seen |= run.bag[item] != 0 ? 1U << (unsigned)item : 0U;
        }
        Test_Check(TrialsRun_Start(&run, &map, seed, k_kits, seats) == MOTECH_OK && held(&run) == 0, "a map with an end gives none");
    }
    Test_Check(seen == (1U << (unsigned)TRIALS_ITEMS) - 1U, "climbs start with every kind of item");
}

/**
 * Checks that taking an item back is refused and changes nothing.
 * @param run The run.
 * @param item The item.
 */
static void keeps_brought(TrialsRun *run, TrialsItem item) {
    TrialsRun before;
    memcpy(&before, run, sizeof before);
    Test_Check(TrialsRun_TakeBack(run, item) == MOTECH_ERR_CONTRACT && memcmp(&before, run, sizeof before) == 0,
               "a refusal changes nothing");
}

/** What is brought can be taken back on the map, until the match starts. A reroll cannot. */
static void takes_back(void) {
    TrialsRun run = climb(1);
    memset(run.bag, 0, sizeof run.bag);
    run.bag[TRIALS_ITEM_SUPPLY] = 1;
    keeps_brought(&run, TRIALS_ITEM_SUPPLY);
    keeps_brought(&run, TRIALS_ITEMS);
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_SUPPLY) == MOTECH_OK && !TrialsRun_CanUse(&run, TRIALS_ITEM_SUPPLY), "it is used");
    Test_Check(TrialsRun_TakeBack(&run, TRIALS_ITEM_SUPPLY) == MOTECH_OK && run.brought[TRIALS_ITEM_SUPPLY] == 0 &&
                   run.bag[TRIALS_ITEM_SUPPLY] == 1 && TrialsRun_CanUse(&run, TRIALS_ITEM_SUPPLY),
               "it is taken back and can be used again");
    run.bag[TRIALS_ITEM_BULLETS] = 2;
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK && TrialsRun_Use(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK &&
                   TrialsRun_TakeBack(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK && run.brought[TRIALS_ITEM_BULLETS] == 1,
               "one pack at a time");
    Test_Check(TrialsRun_Enter(&run) == MOTECH_OK, "the room is entered");
    keeps_brought(&run, TRIALS_ITEM_BULLETS);

    run = climb(1);
    memset(run.bag, 0, sizeof run.bag);
    run.bag[TRIALS_ITEM_REROLL] = 1;
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_REROLL) == MOTECH_OK, "a reroll works at once");
    keeps_brought(&run, TRIALS_ITEM_REROLL);
}

/**
 * Checks that picking an item up is refused and changes nothing.
 * @param run The run.
 * @param item The item.
 */
static void leaves_lying(TrialsRun *run, TrialsItem item) {
    TrialsRun before;
    memcpy(&before, run, sizeof before);
    Test_Check(!TrialsRun_CanPick(run, item) && TrialsRun_Pick(run, item) == MOTECH_ERR_CONTRACT &&
                   memcmp(&before, run, sizeof before) == 0,
               "an item that is not picked up changes nothing");
}

/** An item of the arena goes into one of four places during a match alone. What the match uses has left its place. */
static void picks_up(void) {
    TrialsRun run = climb(2);
    memset(run.bag, 0, sizeof run.bag);
    leaves_lying(&run, TRIALS_ITEM_BULLETS);
    run.bag[TRIALS_ITEM_BULLETS] = TRIALS_BAG_PLACES;
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK && TrialsRun_Places(&run) == 0,
               "on the map an item can be taken back, so it keeps its place");
    Test_Check(TrialsRun_Enter(&run) == MOTECH_OK && TrialsRun_Places(&run) == 1, "the match frees the place of what it uses");
    leaves_lying(&run, TRIALS_NO_ITEM);
    leaves_lying(&run, TRIALS_ITEMS);
    Test_Check(TrialsRun_Pick(&run, TRIALS_ITEM_ALLY) == MOTECH_OK && TrialsRun_Places(&run) == 0, "an item takes it");
    leaves_lying(&run, TRIALS_ITEM_ENERGY);
    Test_Check(TrialsRun_DrawDrop(&run, 0) == TRIALS_NO_ITEM, "a full bag meets no item");
    Test_Check(TrialsRun_Finish(&run, &k_lost) == MOTECH_OK && run.bag[TRIALS_ITEM_ALLY] == 1 &&
                   run.bag[TRIALS_ITEM_BULLETS] == TRIALS_BAG_PLACES - 1,
               "a loss keeps what was found");

    run = climb(1);
    memset(run.bag, 0, sizeof run.bag);
    run.bag[TRIALS_ITEM_SUPPLY] = TRIALS_LIFELINES_MOST;
    Test_Check(TrialsRun_Enter(&run) == MOTECH_OK && TrialsRun_CanPick(&run, TRIALS_ITEM_ULTRA_HEALTH), "health has a place");
    leaves_lying(&run, TRIALS_ITEM_ALLY);
}

/** One of four drops of a climb is an item, the same ones in the same match. A map with an end has none. */
static void draws_drops(void) {
    enum { DROPS = 800, FEWEST = 150, MOST = 250 };
    TrialsProvider map = *Trials_Endless();
    map.endless = false;
    TrialsRun run = climb(1), other;
    memset(run.bag, 0, sizeof run.bag);
    Test_Check(TrialsRun_DrawDrop(&run, 0) == TRIALS_NO_ITEM, "a map has no drops");
    Test_Check(TrialsRun_Enter(&run) == MOTECH_OK, "the room is entered");
    Test_Check(TrialsRun_Start(&other, &map, 42, k_kits, 1) == MOTECH_OK && TrialsRun_Enter(&other) == MOTECH_OK, "a map with an end");
    int items = 0;
    unsigned seen = 0;
    for (uint32_t number = 0; number < DROPS; number++) {
        const TrialsItem item = TrialsRun_DrawDrop(&run, number);
        Test_Check(TrialsRun_DrawDrop(&run, number) == item, "a drop is drawn the same again");
        Test_Check(TrialsRun_DrawDrop(&other, number) == TRIALS_NO_ITEM, "a map with an end keeps its drops");
        items += item != TRIALS_NO_ITEM;
        seen |= item != TRIALS_NO_ITEM ? 1U << (unsigned)item : 0U;
    }
    Test_Check(items >= FEWEST && items <= MOST, "about one of four");
    Test_Check(seen == (1U << (unsigned)TRIALS_ITEMS) - 1U, "of every kind");
}

/** A won room gives nothing that the bag has no place for, and says so. The reward goes in before the ammunition. */
static void a_full_bag_loses_a_reward(void) {
    for (int places = 0; places < 2; places++) {
        TrialsRun run = climb(1);
        memset(run.bag, 0, sizeof run.bag);
        run.bag[TRIALS_ITEM_ULTRA_HEALTH] = (uint8_t)(TRIALS_BAG_PLACES - places);
        for (int i = 0; i < run.page.rooms; i++) {
            run.page.room[i].reward = TRIALS_REWARD_LIFELINE;
        }
        play(&run, &k_won);
        Test_Check(held(&run) == TRIALS_BAG_PLACES && run.spoils.ammunition == TRIALS_NO_ITEM, "four items at most");
        Test_Check(run.spoils.reward == (places == 0 ? TRIALS_REWARD_NONE : TRIALS_REWARD_LIFELINE), "the page names what went in");
    }
}

/** Every climb stands on its start node, the one room that is open. A win there opens its one to three branches and nothing else. */
static void starts_at_one_node(void) {
    enum { SEEDS = 200 };
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        TrialsRun run;
        Test_Check(TrialsRun_Start(&run, Trials_Endless(), seed, k_kits, 1) == MOTECH_OK, "a climb starts");
        const TrialsRoom start = *TrialsPage_Room(&run.page, run.at);
        Test_Check(TrialsRoom_Floor(start.id) == 1 && TrialsRun_Choices(&run) == UINT64_C(1) << (unsigned)TrialsRoom_Cell(start.id),
                   "the start node alone is open");
        Test_Check(TrialsRun_Sight(&run, start.id) == TRIALS_SIGHT_OPEN, "and it shows so with nothing won");
        uint64_t branches = 0;
        for (int i = 0; i < start.opens; i++) {
            Test_Check(TrialsRun_Sight(&run, start.open[i]) == TRIALS_SIGHT_DIM, "its branches are seen ahead");
            branches |= UINT64_C(1) << (unsigned)TrialsRoom_Cell(start.open[i]);
        }
        play(&run, &k_won);
        const int open = __builtin_popcountll(TrialsRun_Choices(&run));
        Test_Check(TrialsRun_Choices(&run) == branches && open >= 1 && open <= 3, "a win opens one, two or three branches");
    }
}

/** A start opens the first floor alone. */
static void starts(void) {
    TrialsRun run = climb(2);
    Test_Check(run.phase == TRIALS_PHASE_MAP && run.lives == 3 && run.page.number == 0, "the climb stands on its map");
    Test_Check((TrialsRun_Choices(&run) & ~UINT64_C(0x7F)) == 0 && TrialsRun_Choices(&run) != 0, "the first floor is open alone");
    Test_Check(TrialsRun_Focus(&run, run.page.room[run.page.rooms - 1].id) == MOTECH_ERR_INVALID, "the gate is shut");
    Test_Check(TrialsRun_Finish(&run, &k_won) == MOTECH_ERR_CONTRACT, "a map has no result");
    Test_Check(TrialsRun_Start(&run, Trials_Endless(), 1, k_kits, 3) == MOTECH_ERR_INVALID && run.phase == TRIALS_PHASE_NONE,
               "three players are refused");
    Test_Check(TrialsRun_Start(&run, Trials_Endless(), 1, &k_kits[1], 1) == MOTECH_ERR_INVALID, "a bot does not play alone");
}

/** The first win: the points, a weapon in the arsenal of both seats, a pack of ammunition, and the room above. */
static void wins(void) {
    TrialsRun run = climb(2);
    const TrialsRoom room = *TrialsPage_Room(&run.page, run.at);
    const unsigned start = run.arsenal;
    uint8_t bag[TRIALS_ITEMS];
    memcpy(bag, run.bag, sizeof bag);
    play(&run, &k_won);
    bool leads = false;
    for (int i = 0; i < room.opens; i++) {
        leads = leads || run.at == room.open[i];
    }
    Test_Check(leads, "the cursor goes to a room the win opened");
    Test_Check(run.score == 140 && run.wins == 1 && run.floor == 1 && run.lives == 3, "a match and forty seconds");
    const int weapon = (unsigned char)run.spoils.weapon;
    const unsigned won = 1U << (unsigned)weapon;
    Test_Check(run.spoils.reward == TRIALS_REWARD_WEAPON && weapon > 0 && (start & won) == 0 && run.arsenal == (start | won),
               "a weapon nobody had");
    Test_Check(TrialsRun_Owns(&run, 0, weapon) && TrialsRun_Owns(&run, 1, weapon), "both may carry it");
    int carried = 0;
    for (int slot = 0; slot < TRIALS_WEAPON_SLOTS; slot++) {
        carried += run.seat[0].weapon[slot] == weapon;
    }
    Test_Check(carried == 1, "it stands in a free slot");
    Test_Check(run.spoils.ammunition >= TRIALS_ITEM_BULLETS && run.spoils.ammunition <= TRIALS_ITEM_EXPLOSIVES &&
                   run.bag[run.spoils.ammunition] == bag[run.spoils.ammunition] + 1,
               "a win gives ammunition");
    Test_Check(TrialsRun_Focus(&run, room.id) == MOTECH_ERR_INVALID && TrialsRun_Focus(&run, room.open[0]) == MOTECH_OK,
               "the won room is over and the next one is open");
}

/** The start node of a climb gives the same weapon each time. */
static void draws_the_same_weapon(void) {
    TrialsRun run = climb(1);
    const TrialsRoomId at = run.at;
    play(&run, &k_won);
    const int weapon = (unsigned char)run.spoils.weapon;
    run = climb(1);
    play(&run, &k_won);
    Test_Check(at < TRIALS_COLUMNS && weapon > 0 && run.spoils.weapon == weapon, "the same climb gives the same weapon");
}

/** The chooser: a weapon that is owned, once, in a column that takes it. */
static void arms(void) {
    TrialsRun run = climb(1);
    run.arsenal = 1U << 3U | 1U << 4U | 1U << 7U | 1U << 10U;
    const int8_t good[TRIALS_WEAPON_SLOTS] = {0, 4, 3, 7, TRIALS_NO_WEAPON, 10};
    Test_Check(TrialsRun_Arm(&run, 0, good) == MOTECH_OK && memcmp(run.seat[0].weapon, good, sizeof good) == 0, "a full rack");
    static const int8_t bad[][TRIALS_WEAPON_SLOTS] = {
        {0, 4, 4, 7, -1, 10}, {0, 7, 3, -1, -1, 10}, {0, 5, 3, 7, -1, 10}, {3, 4, 3, 7, -1, 10}, {0, 4, 3, 7, 0, 10}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Test_Check(TrialsRun_Arm(&run, 0, bad[i]) == MOTECH_ERR_INVALID && memcmp(run.seat[0].weapon, good, sizeof good) == 0,
                   "a rack that is refused changes nothing");
    }
    Test_Check(TrialsRun_Arm(&run, 1, good) == MOTECH_ERR_INVALID, "a seat with no player");
    run.seat[0].kit.fixed = true;
    Test_Check(TrialsRun_Arm(&run, 0, good) == MOTECH_ERR_INVALID && !TrialsRun_Owns(&run, 0, 7), "fixed weapons stay");
}

/** Items: brought ones are used up by the match, an ally needs a seat and a side, and a reroll changes the open rooms at once. */
static void uses_items(void) {
    TrialsRun run = climb(1);
    memset(run.bag, 0, sizeof run.bag);
    Test_Check(!TrialsRun_CanUse(&run, TRIALS_ITEM_ALLY) && TrialsRun_Use(&run, TRIALS_ITEM_ALLY) == MOTECH_ERR_CONTRACT,
               "an empty bag gives nothing");
    run.bag[TRIALS_ITEM_ALLY] = 2;
    run.bag[TRIALS_ITEM_BULLETS] = 2;
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_ALLY) == MOTECH_OK && !TrialsRun_CanUse(&run, TRIALS_ITEM_ALLY), "one ally a match");
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK && TrialsRun_Use(&run, TRIALS_ITEM_BULLETS) == MOTECH_OK &&
                   !TrialsRun_CanUse(&run, TRIALS_ITEM_BULLETS),
               "two packs of bullets");
    Test_Check(TrialsRun_Brings(&run, TRIALS_ITEM_ALLY) == 1 && TrialsRun_Brings(&run, TRIALS_ITEM_BULLETS) == 2, "both come along");
    play(&run, &k_lost);
    Test_Check(run.bag[TRIALS_ITEM_ALLY] == 1 && run.bag[TRIALS_ITEM_BULLETS] == 0 && run.brought[TRIALS_ITEM_ALLY] == 0,
               "the match used them");

    /* A room of Frag Tag has no sides, so the ally stays in the bag. */
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_ALLY) == MOTECH_OK, "the last ally");
    for (int i = 0; i < run.page.rooms; i++) {
        if (run.page.room[i].id == run.at) {
            run.page.room[i].mode = TRIALS_FRAG_TAG;
        }
    }
    Test_Check(TrialsRun_Brings(&run, TRIALS_ITEM_ALLY) == 0, "nobody helps in Frag Tag");
    play(&run, &k_lost);
    Test_Check(run.bag[TRIALS_ITEM_ALLY] == 1, "and the ally is kept");

    run = climb(1);
    run.bag[TRIALS_ITEM_REROLL] = 1;
    const TrialsPage before = run.page;
    const uint64_t open = run.opened;
    Test_Check(TrialsRun_Use(&run, TRIALS_ITEM_REROLL) == MOTECH_OK && run.bag[TRIALS_ITEM_REROLL] == 0 && run.opened == open,
               "a reroll works at once");
    int changed = 0;
    for (int i = 0; i < run.page.rooms; i++) {
        const bool other = run.page.room[i].level != before.room[i].level;
        Test_Check(!other || (open >> (unsigned)TrialsRoom_Cell(before.room[i].id) & 1U) != 0, "a shut room stays as it is");
        changed += other;
    }
    Test_Check(changed > 0, "the open rooms change");
}

/** Three losses end the climb, and the room stays open until then. */
static void loses(void) {
    TrialsRun run = climb(1);
    const TrialsRoomId at = run.at;
    play(&run, &k_lost);
    play(&run, &k_lost);
    Test_Check(run.lives == 1 && run.phase == TRIALS_PHASE_MAP && run.at == at && run.spoils.reward == TRIALS_REWARD_NONE,
               "the room is tried again");
    play(&run, &k_lost);
    Test_Check(run.lives == 0 && run.phase == TRIALS_PHASE_OVER && TrialsRun_Enter(&run) == MOTECH_ERR_CONTRACT, "the climb is over");
    run = climb(1);
    Test_Check(TrialsRun_GiveUp(&run) == MOTECH_OK && run.phase == TRIALS_PHASE_OVER, "a climb is given up");
}

/** A climb that always wins turns its page behind the boss, never holds more than two lifelines and never runs out of rooms. */
static void climbs(void) {
    TrialsRun run = climb(2);
    int turns = 0;
    while (run.floor < 2 * FLOOR_SEVEN && turns++ < TURNS_MOST) {
        /* The highest open room leads up soonest. */
        for (int i = run.page.rooms; i-- > 0;) {
            if (TrialsRun_Focus(&run, run.page.room[i].id) == MOTECH_OK) {
                break;
            }
        }
        const int page = run.page.number;
        const bool gate = TrialsRoom_Floor(run.at) % TRIALS_FLOORS == 0;
        play(&run, &k_won);
        Test_Check((run.page.number == page + 1) == gate, "the boss of the sixth floor turns the page, and nothing else");
        Test_Check(run.bag[TRIALS_ITEM_ALLY] + run.bag[TRIALS_ITEM_SUPPLY] + run.bag[TRIALS_ITEM_REROLL] <= TRIALS_LIFELINES_MOST,
                   "two lifelines at most");
        Test_Check(held(&run) <= TRIALS_BAG_PLACES, "and four items");
        Test_Check(TrialsRun_Choices(&run) != 0 && run.lives <= TRIALS_LIVES_MOST, "a room is always open");
    }
    Test_Check(run.floor >= 2 * FLOOR_SEVEN && run.page.number == 2, "the climb reaches the third page");
}

/** The fog: what is open shows whole, two floors over the highest open room show dim and the rest is hidden, also on the next page. A room a
 * page turn leaves behind unwon is lost, and the floor the run counts never sinks. */
static void fog_lifts(void) {
    TrialsRun run = climb(1);
    int turns = 0;
    while (run.page.number < 2 && turns++ < TURNS_MOST) {
        const int frontier = TrialsRun_Frontier(&run);
        for (int i = 0; i < run.page.rooms; i++) {
            const TrialsRoomId id = run.page.room[i].id;
            const uint64_t bit = UINT64_C(1) << (unsigned)TrialsRoom_Cell(id);
            TrialsSight sight = TrialsRoom_Floor(id) > frontier + TRIALS_SIGHT_FLOORS ? TRIALS_SIGHT_FOG : TRIALS_SIGHT_DIM;
            if ((run.opened & bit) != 0) {
                sight = (run.cleared & bit) != 0 ? TRIALS_SIGHT_CLEARED : TRIALS_SIGHT_OPEN;
            }
            Test_Check(TrialsRun_Sight(&run, id) == sight, "the tier of a room");
        }
        const TrialsRoomId next = (run.page.number + 1) * TRIALS_PAGE_STRIDE;
        const bool near = TrialsRoom_Floor(next) <= frontier + TRIALS_SIGHT_FLOORS;
        Test_Check(TrialsRun_Sight(&run, next) == (near ? TRIALS_SIGHT_DIM : TRIALS_SIGHT_FOG), "the next page comes out of the fog");
        for (int i = run.page.rooms; i-- > 0;) {
            if (TrialsRun_Focus(&run, run.page.room[i].id) == MOTECH_OK) {
                break;
            }
        }
        const TrialsRoomId won = run.at;
        const TrialsPage before = run.page;
        const uint64_t cleared = run.cleared;
        const int counted = TrialsRun_Counter(&run);
        play(&run, &k_won);
        Test_Check(TrialsRun_Counter(&run) >= counted && TrialsRun_Counter(&run) >= TrialsRoom_Floor(won), "the counter only rises");
        for (int i = 0; run.page.number != before.number && i < before.rooms; i++) {
            const TrialsRoomId id = before.room[i].id;
            const bool beaten = id == won || (cleared >> (unsigned)TrialsRoom_Cell(id) & 1U) != 0;
            Test_Check(TrialsRun_Sight(&run, id) == (beaten ? TRIALS_SIGHT_CLEARED : TRIALS_SIGHT_LOST), "a room left behind is won or lost");
        }
        Test_Check(TrialsRun_Sight(&run, won) == TRIALS_SIGHT_CLEARED, "a won room stays in sight, also below a page turn");
        Test_Check(TrialsRun_Frontier(&run) >= frontier, "the frontier never sinks on the way up");
    }
    Test_Check(run.page.number == 2, "two pages were climbed");
}

/** The points and the medals. */
static void scores(void) {
    TrialsRun run = climb(1);
    const TrialsRoom *gate = &run.page.room[run.page.rooms - 1];
    TrialsRoom side = *gate;
    side.opens = 0;
    TrialsRoom mini = side;
    mini.kind = TRIALS_MINI_BOSS;
    Test_Check(TrialsRun_Points(&run, &mini, 0) == 400 && TrialsRun_Points(&run, gate, 1000) == 1300 && TrialsRun_Points(&run, &side, -5) == 500, "a gate is worth two bosses");
    Test_Check(TrialsRun_Medal(5, false) == TRIALS_NO_MEDAL && TrialsRun_Medal(6, false) == TRIALS_BRONZE &&
                   TrialsRun_Medal(12, false) == TRIALS_SILVER && TrialsRun_Medal(24, false) == TRIALS_GOLD &&
                   TrialsRun_Medal(48, true) == TRIALS_PLATINUM && TrialsRun_Medal(3, true) == TRIALS_GOLD,
               "the medals by floor");
    const uint64_t seed = TrialsRun_MatchSeed(&run);
    Test_Check(TrialsRun_Enter(&run) == MOTECH_OK && TrialsRun_MatchSeed(&run) != seed && TrialsRun_MatchSeed(&run) != 0,
               "each match has a seed of its own");
}

/**
 * Runs the tests of a run.
 * @return 0 when every test passes.
 */
int main(void) {
    starts();
    starts_at_one_node();
    draws_the_start();
    keeps_the_own_start();
    starts_with_an_item();
    takes_back();
    picks_up();
    draws_drops();
    a_full_bag_loses_a_reward();
    wins();
    draws_the_same_weapon();
    fog_lifts();
    arms();
    uses_items();
    loses();
    climbs();
    scores();
    return 0;
}
