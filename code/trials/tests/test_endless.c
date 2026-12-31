/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Netherscape with no pack installed: every page of the golden document comes out field by field, a reroll changes its own room
 * alone, and the pages of many seeds keep every rule with each room in reach. Run with "write" it prints a new golden document. */
#include <stdlib.h>

#include "golden_pages.h"
#include "motech/status.h"
#include "test_check.h"
#include "trials/trials_boss.h"
#include "trials/trials_graph.h"

/** The seeds and the pages of the sweep, and the pages of the golden document. */
enum { SEEDS = 200, PAGES = 6, GOLDEN = 9 };

/**
 * Gives a page of the climb.
 * @param seed The seed of the climb.
 * @param number The number of the page.
 * @param rerolls How often each of its rooms was rerolled, or nullptr.
 * @return The page.
 */
static TrialsPage climb_page(uint64_t seed, int number, const TrialsRerolls *rerolls) {
    const TrialsProvider *climb = Trials_Endless();
    TrialsPage page;
    Test_Check(climb->page(climb->self, seed, number, rerolls, &page) == MOTECH_OK, "the climb has every page");
    return page;
}

/**
 * Reads the seed of a golden page, which stands as text.
 * @param item The golden page.
 * @return The seed.
 */
static uint64_t seed_of(const Com_Json *item) {
    const char *text = Com_JsonGetString(Com_JsonMember(item, "seed"), nullptr);
    char *end = nullptr;
    Test_Check(text != nullptr, "a golden page has a seed");
    const uint64_t seed = strtoull(text, &end, 10);
    Test_Check(end != text && *end == '\0', "the seed is a number");
    return seed;
}

/**
 * Compares two rooms member by member.
 * @param a One room.
 * @param b The other room.
 */
static void same_room(const TrialsRoom *a, const TrialsRoom *b) {
    Test_Check(a->id == b->id && a->kind == b->kind, "the rooms stand where they should");
    Test_Check(a->level == b->level && a->mode == b->mode, "the arena and the mode");
    Test_Check(strcmp(a->boss, b->boss) == 0 && a->tier == b->tier && a->respawns == b->respawns, "the boss");
    Test_Check(a->reward == b->reward && a->goal == b->goal && a->minutes == b->minutes, "the goal and the reward");
    Test_Check(a->bots == b->bots && a->opens == b->opens && !a->finish && a->step[0] == '\0', "the counts");
    for (int i = 0; i < a->bots; i++) {
        Test_Check(a->bot[i].character == b->bot[i].character && a->bot[i].tier == b->bot[i].tier, "the bots");
    }
    for (int i = 0; i < a->opens; i++) {
        Test_Check(a->open[i] == b->open[i], "the links");
    }
}

/** The nine golden pages. */
static void golden_pages_come_out(void) {
    Com_Json *root = Com_JsonParse(vectors, sizeof vectors - 1);
    const Com_Json *pages = Com_JsonMember(root, "pages");

    Test_Check(Com_JsonSize(pages) == GOLDEN, "the document holds nine pages");
    for (size_t i = 0; i < Com_JsonSize(pages); i++) {
        const Com_Json *item = Com_JsonAt(pages, i);
        TrialsPage golden;
        read_page(item, &golden);
        TrialsRerolls rerolls = {0};
        const Com_Json *cell = Com_JsonMember(item, "rerolled");
        if (cell != nullptr) {
            rerolls.count[number(item, "rerolled")] = 1;
        }
        const TrialsPage page = climb_page(seed_of(item), golden.number, &rerolls);
        Test_Check(page.rooms == golden.rooms && page.starts == golden.starts, "the page has the rooms and the doors");
        for (int r = 0; r < page.rooms; r++) {
            same_room(&page.room[r], &golden.room[r]);
        }
        for (int s = 0; s < page.starts; s++) {
            Test_Check(page.start[s] == golden.start[s], "the doors");
        }
    }
    Com_JsonFree(root);
}

/**
 * Counts the rooms of a page that its doors lead to.
 * @param page The page.
 * @param doors The rooms its first floor opens, one bit each.
 * @return How many.
 */
static int in_reach(const TrialsPage *page, uint64_t doors) {
    uint64_t seen = doors;
    int count = 0;
    /* A link goes to the side or up, so a second look at the page finds what a step to the left opened. */
    for (int pass = 0; pass < page->rooms; pass++) {
        for (int i = 0; i < page->rooms; i++) {
            const TrialsRoom *room = &page->room[i];
            for (int k = 0; (seen >> (unsigned)TrialsRoom_Cell(room->id) & 1U) != 0 && k < room->opens; k++) {
                if (TrialsRoom_Page(room->open[k]) == page->number) {
                    seen |= UINT64_C(1) << (unsigned)TrialsRoom_Cell(room->open[k]);
                }
            }
        }
    }
    for (int i = 0; i < page->rooms; i++) {
        count += (int)(seen >> (unsigned)TrialsRoom_Cell(page->room[i].id) & 1U);
    }
    return count;
}

/** Every climb starts at one node, which leads to all the rooms of the second floor: one, two or three. No later page has a start. */
static void a_climb_starts_at_one_node(void) {
    enum { CLIMBS = 2000, BRANCHES_MOST = 3 };
    int seen[BRANCHES_MOST + 1] = {0};
    for (uint64_t seed = 1; seed <= CLIMBS; seed++) {
        const TrialsPage page = climb_page(seed, 0, nullptr);
        int floor[3] = {0};
        for (int i = 0; i < page.rooms; i++) {
            const int at = TrialsRoom_Floor(page.room[i].id);
            floor[at < 3 ? at : 0]++;
        }
        Test_Check(page.starts == 1 && floor[1] == 1 && page.start[0] == page.room[0].id, "one start node stands alone on the first floor");
        const TrialsRoom *start = &page.room[0];
        Test_Check(start->kind == TRIALS_MATCH && start->mode == TRIALS_BLOODLUST, "the start node is a plain match");
        Test_Check(start->opens >= 1 && start->opens <= BRANCHES_MOST, "it leads to one, two or three rooms");
        Test_Check(floor[2] == start->opens, "and nothing else stands on the second floor");
        for (int i = 0; i < start->opens; i++) {
            Test_Check(TrialsRoom_Floor(start->open[i]) == 2, "each of them stands on the second floor");
        }
        seen[start->opens]++;
        Test_Check(climb_page(seed, 1, nullptr).starts == 0, "a later page has no start of its own");
    }
    for (int i = 1; i <= BRANCHES_MOST; i++) {
        Test_Check(seen[i] * 4 > CLIMBS, "each count of branches comes about as often");
    }
}

/** A reroll changes what its own room holds and leaves every other room and every link as they are. */
static void a_reroll_stays_in_its_room(void) {
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        const int page_number = (int)(seed % PAGES);
        const TrialsPage before = climb_page(seed, page_number, nullptr);
        const int at = (int)seed % before.rooms;
        TrialsRerolls rerolls = {0};
        rerolls.count[TrialsRoom_Cell(before.room[at].id)] = 1;
        const TrialsPage after = climb_page(seed, page_number, &rerolls);
        for (int i = 0; i < before.rooms; i++) {
            if (i != at) {
                same_room(&after.room[i], &before.room[i]);
            }
        }
        const TrialsRoom *was = &before.room[at], *is = &after.room[at];
        Test_Check(is->id == was->id && is->kind == was->kind && is->opens == was->opens, "a reroll moves nothing");
        const bool gate = was->kind == TRIALS_BOSS && TrialsRoom_Floor(was->id) % TRIALS_FLOORS == 0;
        const bool boss = TrialsKind_HasBoss(was->kind);
        Test_Check(boss ? (strcmp(is->boss, was->boss) == 0) == gate : is->level != was->level, "a new boss or a new arena, but at a gate");
    }
}

/** What many pages have between them. */
typedef struct Tally {
    int links, slants, steps, jumps; /* up on a slant, to the side and across a floor */
    int minis, wardens;              /* bosses between the doors and the gates */
    int twins;                       /* pages with two gates */
    unsigned gates, bosses;          /* one bit for each column of a gate, and for each story boss */
} Tally;

/**
 * Tells on which side of a line a cell lies.
 * @param a The start of the line.
 * @param b The end of the line.
 * @param c The cell.
 * @return Below 0, above 0, or 0 on the line.
 */
static int side(TrialsRoomId a, TrialsRoomId b, TrialsRoomId c) {
    const int across = TrialsRoom_Column(b) - TrialsRoom_Column(a), up = TrialsRoom_Floor(b) - TrialsRoom_Floor(a);
    return across * (TrialsRoom_Floor(c) - TrialsRoom_Floor(a)) - up * (TrialsRoom_Column(c) - TrialsRoom_Column(a));
}

/**
 * Checks that no two links inside a page cross, and counts how they lean.
 * @param page The page.
 * @param tally The counts, which grow.
 */
static void count_links(const TrialsPage *page, Tally *tally) {
    TrialsRoomId from[TRIALS_PAGE_LINKS], to[TRIALS_PAGE_LINKS];
    int count = 0;
    for (int i = 0; i < page->rooms; i++) {
        for (int k = 0; k < page->room[i].opens; k++) {
            if (TrialsRoom_Page(page->room[i].open[k]) == page->number) {
                from[count] = page->room[i].id;
                to[count++] = page->room[i].open[k];
            }
        }
    }
    for (int i = 0; i < count; i++) {
        const int up = TrialsRoom_Floor(to[i]) - TrialsRoom_Floor(from[i]);
        tally->links++;
        tally->slants += up > 0 && TrialsRoom_Column(to[i]) != TrialsRoom_Column(from[i]);
        tally->steps += up == 0;
        tally->jumps += up == 2;
        for (int k = 0; k < i; k++) {
            if (from[i] != from[k] && from[i] != to[k] && to[i] != from[k] && to[i] != to[k]) {
                Test_Check(side(from[i], to[i], from[k]) * side(from[i], to[i], to[k]) >= 0 ||
                               side(from[k], to[k], from[i]) * side(from[k], to[k], to[i]) >= 0,
                           "no two links cross");
            }
        }
    }
}

/**
 * Counts the bosses of a page and the doors its gates open.
 * @param page The page.
 * @param tally The counts, which grow.
 * @return The doors, one bit each.
 */
static uint64_t count_bosses(const TrialsPage *page, Tally *tally) {
    uint64_t doors = 0;
    int gates = 0;
    for (int i = 0; i < page->rooms; i++) {
        const TrialsRoom *room = &page->room[i];
        const bool top = TrialsRoom_Floor(room->id) == TRIALS_FLOORS * (page->number + 1);
        Test_Check(room->theme[0] == '\0', "with no pack every floor is one of the cartridge");
        Test_Check(!top || room->kind == TRIALS_BOSS, "bosses alone stand on every sixth floor");
        for (int k = 0; k < 4 && room->kind == TRIALS_BOSS; k++) {
            tally->bosses |= strcmp(room->boss, TrialsBoss_At(k)) == 0 ? 1U << (unsigned)k : 0U;
        }
        tally->minis += room->kind == TRIALS_MINI_BOSS;
        tally->wardens += room->kind == TRIALS_BOSS && !top;
        Test_Check(room->kind != TRIALS_MINI_BOSS || TrialsBoss_Champion(room->boss) >= 0, "a mini-boss is a champion of the cartridge");
        if (!top) {
            continue;
        }
        gates++;
        tally->gates |= 1U << (unsigned)TrialsRoom_Column(room->id);
        Test_Check(room->opens > 0, "a gate leads on");
        for (int k = 0; k < room->opens; k++) {
            Test_Check(TrialsRoom_Page(room->open[k]) == page->number + 1, "a gate opens the next page");
            doors |= UINT64_C(1) << (unsigned)TrialsRoom_Cell(room->open[k]);
        }
    }
    Test_Check(gates == 1 || gates == 2, "one gate or two");
    Test_Check(gates == 1 || strcmp(page->room[page->rooms - 1].boss, page->room[page->rooms - 2].boss) != 0, "two gates have two bosses");
    tally->twins += gates == 2;
    return doors;
}

/** The pages of many seeds keep the rules, bosses stand on every sixth floor and lead on, and no room is out of reach. */
static void many_climbs_keep_the_rules(void) {
    char why[128] = "";
    Tally tally = {0};
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        uint64_t doors = 0;
        for (int number = 0; number < PAGES; number++) {
            const TrialsPage page = climb_page(seed, number, nullptr);
            Test_Check(TrialsPage_Check(&page, why, sizeof why) == MOTECH_OK, why);
            for (int i = 0; i < page.starts; i++) {
                doors |= UINT64_C(1) << (unsigned)TrialsRoom_Cell(page.start[i]);
            }
            Test_Check(in_reach(&page, doors) == page.rooms, "every room is in reach");
            count_links(&page, &tally);
            doors = count_bosses(&page, &tally);
        }
    }
    char counts[192];
    Com_Text(counts, sizeof counts, "links %d slants %d steps %d jumps %d, gates %x twins %d, minis %d wardens %d bosses %x", tally.links,
                   tally.slants, tally.steps, tally.jumps, tally.gates, tally.twins, tally.minis, tally.wardens, tally.bosses);
    /* The web is uneven: most links lean, some cross a floor or go aside, and the bosses have no fixed place. */
    Test_Check(tally.slants * 2 > tally.links && tally.jumps * 50 > tally.links && tally.steps * 20 > tally.links, counts);
    Test_Check(tally.gates == 0x7F && tally.twins * 10 > SEEDS * PAGES && tally.twins * 2 < SEEDS * PAGES, counts);
    Test_Check(tally.minis > SEEDS * PAGES && tally.wardens * 4 > SEEDS * PAGES && tally.bosses == 0xF, counts);
    const TrialsProvider *climb = Trials_Endless();
    TrialsPage page;
    Test_Check(climb->page(climb->self, 1, -1, nullptr, &page) == MOTECH_ERR_NOT_FOUND, "no page stands below the first");
    Test_Check(climb->lives == 3 && climb->rerolls && climb->endless, "three lives and the map rerolls");
}

/* ---- the golden document ------------------------------------------------------------------------------------------- */

/**
 * Prints a room.
 * @param room The room.
 */
static void write_room(const TrialsRoom *room) {
    static const char *const kinds[] = {"match", "bonus", "challenge", "boss", "mini-boss"};
    static const char *const modes[] = {"", "frag-tag", "bloodlust", "team"};
    static const char *const rewards[] = {"none", "weapon", "lifeline", "life"};
    (void)printf("{\"cell\": %d, \"kind\": \"%s\", \"level\": %d, \"mode\": \"%s\", ", TrialsRoom_Cell(room->id), kinds[room->kind],
                 room->level, modes[room->mode]);
    if (TrialsKind_HasBoss(room->kind)) {
        (void)printf("\"boss\": \"%s\", \"boss_tier\": %d, ", room->boss, room->tier);
    }
    (void)printf("\"goal\": %d, \"minutes\": %d, \"respawns\": %d, \"tier\": %d, \"reward\": \"%s\", \"bots\": [", room->goal,
                 room->minutes, room->respawns, room->bots > 0 ? room->bot[0].tier : 0, rewards[room->reward]);
    for (int i = 0; i < room->bots; i++) {
        (void)printf("%s%d", i > 0 ? ", " : "", room->bot[i].character);
    }
    (void)printf("]}");
}

/**
 * Prints a page.
 * @param seed The seed of the climb.
 * @param number The number of the page.
 * @param rerolled The cell of a room to reroll once, or -1.
 */
static void write_page(uint64_t seed, int number, int rerolled) {
    TrialsRerolls rerolls = {0};
    if (rerolled >= 0) {
        rerolls.count[rerolled] = 1;
    }
    const TrialsPage page = climb_page(seed, number, &rerolls);
    const char *comma = "";
    (void)printf("  {\"seed\": \"%llu\", \"section\": %d,", (unsigned long long)seed, number);
    if (rerolled >= 0) {
        (void)printf(" \"rerolled\": %d,", rerolled);
    }
    (void)printf("\n   \"doors\": [");
    for (int i = 0; i < page.starts; i++) {
        (void)printf("%s%d", i > 0 ? ", " : "", page.start[i]);
    }
    (void)printf("],\n   \"links\": [");
    for (int i = 0; i < page.rooms; i++) {
        for (int k = 0; k < page.room[i].opens; k++) {
            (void)printf("%s[%d, %d]", comma, page.room[i].id, page.room[i].open[k]);
            comma = ", ";
        }
    }
    (void)printf("],\n   \"rooms\": [");
    for (int i = 0; i < page.rooms; i++) {
        (void)printf("%s\n    ", i > 0 ? "," : "");
        write_room(&page.room[i]);
    }
    (void)printf("\n   ]}");
}

/** Prints the golden document: nine pages of three climbs, one of them with a rerolled door. */
static void write_golden(void) {
    static const struct {
        uint64_t seed;
        int page, rerolled;
    } pages[GOLDEN] = {{1, 0, -1}, {1, 1, -1}, {1, 5, -1}, {42, 0, -1}, {42, 2, -1}, {42, 9, -1}, {UINT64_MAX, 0, -1}, {UINT64_MAX, 3, -1}, {42, 1, 9}};
    (void)printf("{\n \"generator\": %d,\n \"pages\": [\n", TRIALS_GENERATOR);
    for (int i = 0; i < GOLDEN; i++) {
        write_page(pages[i].seed, pages[i].page, pages[i].rerolled);
        (void)printf("%s\n", i + 1 < GOLDEN ? "," : "");
    }
    (void)printf(" ]\n}\n");
}

/**
 * Runs the tests, or with the word write prints the golden pages.
 * @param argc The count of the words.
 * @param argv The words.
 * @return 0 when every test passes.
 */
int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "write") == 0) {
        write_golden();
        return 0;
    }
    a_climb_starts_at_one_node();
    many_climbs_keep_the_rules();
    a_reroll_stays_in_its_room();
    golden_pages_come_out();
    return 0;
}
