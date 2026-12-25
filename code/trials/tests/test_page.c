/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pages of a Trials map: the nine golden pages of the endless climb keep every rule, each fault is refused with its room, and
 * the cursor steps to the nearest open room. */
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_json.h"
#include "test_check.h"
#include "trials/trials_graph.h"

static const char vectors[] = {
#embed "endless_vectors.json"
    , '\0'};

/**
 * Reads a whole number member.
 * @param object The object.
 * @param key The member.
 * @return The number.
 */
static int number(const Com_Json *object, const char *key) {
    const Com_Json *value = Com_JsonMember(object, key);
    Test_Check(Com_JsonIsInteger(value), key);
    return (int)Com_JsonGetInteger(value);
}

/**
 * Finds the word of a member in a list.
 * @param object The object.
 * @param key The member.
 * @param words The words.
 * @param count How many there are.
 * @return The place of the word.
 */
static int word(const Com_Json *object, const char *key, const char *const *words, int count) {
    const char *text = Com_JsonGetString(Com_JsonMember(object, key), nullptr);
    for (int i = 0; text != nullptr && i < count; i++) {
        if (strcmp(text, words[i]) == 0) {
            return i;
        }
    }
    Test_Check(false, key);
    return 0;
}

/**
 * Builds a room of a golden page without its links.
 * @param page Its page.
 * @param item The room of the document.
 * @return The room.
 */
static TrialsRoom read_room(int page, const Com_Json *item) {
    static const char *const kinds[] = {"match", "bonus", "challenge", "boss"};
    static const char *const modes[] = {"", "frag-tag", "bloodlust", "team", "boss"};
    static const char *const rewards[] = {"none", "weapon", "lifeline", "life"};
    static const char *const bosses[] = {"bastille", "syra", "symbiont", "tal-set"};
    const Com_Json *bots = Com_JsonMember(item, "bots");
    TrialsRoom room = {
        .id = page * TRIALS_PAGE_STRIDE + number(item, "cell"),
        .kind = (TrialsKind)word(item, "kind", kinds, 4),
        .level = number(item, "level"),
        .reward = (TrialsReward)word(item, "reward", rewards, 4),
        .goal = (uint8_t)number(item, "goal"),
        .minutes = (uint8_t)number(item, "minutes"),
        .respawns = (uint8_t)number(item, "respawns"),
        .bots = (uint8_t)Com_JsonSize(bots),
    };
    const int mode = word(item, "mode", modes, 5);
    room.mode = mode > TRIALS_TEAM ? TRIALS_TEAM : (TrialsMode)mode;
    if (room.kind == TRIALS_BOSS) {
        room.boss = (TrialsBoss)(TRIALS_BASTILLE + word(item, "boss", bosses, 4));
    }
    for (int i = 0; i < room.bots && i < TRIALS_ROOM_BOTS; i++) {
        room.bot[i] = (TrialsBot){.character = (int16_t)Com_JsonGetInteger(Com_JsonAt(bots, (size_t)i)),
                                  .tier = (uint8_t)number(item, "tier")};
    }
    return room;
}

/**
 * Adds a link to a room of a page.
 * @param page The page.
 * @param from The number of the room.
 * @param to The number of the room it opens.
 */
static void add_link(TrialsPage *page, TrialsRoomId from, TrialsRoomId to) {
    for (int i = 0; i < page->rooms; i++) {
        TrialsRoom *room = &page->room[i];
        if (room->id == from) {
            Test_Check(room->opens < TRIALS_ROOM_OPENS, "a golden room has room for its links");
            room->open[room->opens++] = to;
            return;
        }
    }
    Test_Check(false, "a golden link starts at a room");
}

/**
 * Builds a golden page.
 * @param item The page of the document.
 * @param page Receives it.
 */
static void read_page(const Com_Json *item, TrialsPage *page) {
    const Com_Json *rooms = Com_JsonMember(item, "rooms"), *links = Com_JsonMember(item, "links");
    const Com_Json *doors = Com_JsonMember(item, "doors"), *next = Com_JsonMember(item, "gate_opens");

    memset(page, 0, sizeof *page);
    page->number = number(item, "section");
    Test_Check(Com_JsonSize(rooms) <= TRIALS_PAGE_ROOMS && Com_JsonSize(doors) >= 3 && Com_JsonSize(doors) <= 5,
               "a golden page fits and has three to five doors");
    for (size_t i = 0; i < Com_JsonSize(rooms); i++) {
        page->room[page->rooms++] = read_room(page->number, Com_JsonAt(rooms, i));
    }
    const TrialsRoomId base = page->number * TRIALS_PAGE_STRIDE;
    for (size_t i = 0; i < Com_JsonSize(links); i++) {
        const Com_Json *link = Com_JsonAt(links, i);
        add_link(page, base + (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(link, 0)),
                 base + (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(link, 1)));
    }
    /* The gate stands on the last cell of its page. */
    const int gate = page->rooms - 1;
    Test_Check(gate >= 0 && gate < TRIALS_PAGE_ROOMS, "a golden page has a gate");
    for (size_t i = 0; i < Com_JsonSize(next); i++) {
        add_link(page, page->room[gate].id, (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(next, i)));
    }
    for (size_t i = 0; page->number == 0 && i < Com_JsonSize(doors); i++) {
        page->start[page->starts++] = (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(doors, i));
    }
}

/** Every golden page keeps the rules. */
static void golden_pages_pass(void) {
    static TrialsPage page;
    char why[128] = "";
    Com_Json *root = Com_JsonParse(vectors, sizeof vectors - 1);
    const Com_Json *pages = Com_JsonMember(root, "pages");

    Test_Check(number(root, "generator") == TRIALS_GENERATOR && Com_JsonSize(pages) == 9, "the document holds nine pages");
    for (size_t i = 0; i < Com_JsonSize(pages); i++) {
        read_page(Com_JsonAt(pages, i), &page);
        Test_Check(TrialsPage_Check(&page, why, sizeof why) == MOTECH_OK, why);
    }
    Com_JsonFree(root);
}

/** The cells of the hand made page: a door, the room above it, the ring beside that and a boss two columns over. */
enum { DOOR = 2, HALL = 9, RING = 10, BOSS = 18 };

/**
 * Builds a page of four rooms that keeps every rule.
 * @return The page.
 */
static TrialsPage small_page(void) {
    const TrialsRoom fight = {.kind = TRIALS_MATCH, .level = 1, .mode = TRIALS_BLOODLUST, .goal = 8, .minutes = 5, .bots = 1,
                              .bot = {{.character = 5, .tier = TRIALS_EASY}}};
    TrialsPage page = {.rooms = 4, .room = {fight, fight, fight, fight}, .starts = 1, .start = {DOOR}};

    page.room[0].id = DOOR;
    page.room[0].opens = 1;
    page.room[0].open[0] = HALL;
    page.room[1].id = HALL;
    page.room[1].opens = 2;
    page.room[1].open[0] = RING;
    page.room[1].open[1] = BOSS;
    page.room[2].id = RING;
    page.room[2].kind = TRIALS_BONUS;
    page.room[3] = (TrialsRoom){.id = BOSS, .kind = TRIALS_BOSS, .level = 9, .mode = TRIALS_TEAM, .boss = TRIALS_SYRA,
                                .minutes = 10, .respawns = 3, .finish = true};
    return page;
}

/**
 * Checks that a page is refused.
 * @param page The page.
 * @param fault What is wrong with it.
 */
static void refused(const TrialsPage *page, const char *fault) {
    char why[128] = "";
    Test_Check(TrialsPage_Check(page, why, sizeof why) == MOTECH_ERR_FORMAT && why[0] != '\0', fault);
}

/** One change to the small page. */
#define REFUSED(change, fault)                                                                                          \
    do {                                                                                                                \
        page = small_page();                                                                                            \
        change;                                                                                                         \
        refused(&page, fault);                                                                                          \
    } while (0)

/** Each fault of a page is refused. */
static void faults_are_refused(void) {
    static TrialsPage page;
    char why[128] = "";

    page = small_page();
    Test_Check(TrialsPage_Check(&page, why, sizeof why) == MOTECH_OK, why);
    Test_Check(TrialsPage_Check(&page, nullptr, 0) == MOTECH_OK, "a check needs no buffer");
    REFUSED(page.rooms = 0, "a page with no room");
    REFUSED(page.rooms = TRIALS_PAGE_ROOMS + 1, "a page with too many rooms");
    REFUSED(page.starts = 0, "a first page with no start");
    REFUSED(page.start[0] = 40, "a start that is no room");
    REFUSED(page.room[1].id = DOOR, "two rooms on a spot");
    REFUSED(page.room[3].id = 45, "a room off the grid");
    REFUSED(page.room[0].open[0] = 40, "a link to nothing");
    REFUSED(page.room[0].open[0] = -1, "a link to a number below zero");
    REFUSED(page.room[0].open[0] = RING, "a link up and across to a plain room");
    REFUSED(page.room[1].open[0] = DOOR, "a link down");
    REFUSED(page.room[1].open[1] = RING, "a link twice");
    REFUSED(page.room[1].open[1] = TRIALS_PAGE_STRIDE, "a link to the next page from below the top floor");
    REFUSED(page.room[2].kind = TRIALS_MATCH, "a plain match as a dead end");
    REFUSED(page.room[0].bots = 0, "a room with no bot");
    REFUSED(page.room[0].bots = TRIALS_ROOM_BOTS + 1, "a room with seven bots");
    REFUSED(page.room[0].bot[0].character = TRIALS_SYRA, "a boss as a bot");
    REFUSED(page.room[0].bot[0].character = 19, "a bot that is nobody");
    REFUSED(page.room[0].level = 9, "a match in the arena of a boss");
    REFUSED(page.room[0].level = 36, "an arena that is none");
    REFUSED((page.room[0].level = PACK_LEVEL_FIRST, page.room[0].mode = TRIALS_FRAG_TAG), "tags in a pack arena");
    REFUSED(page.room[0].mode = TRIALS_NO_MODE, "a match with no mode");
    REFUSED(page.room[0].goal = 0, "a match with no goal");
    REFUSED(page.room[0].minutes = 21, "a match of 21 minutes");
    REFUSED(page.room[0].respawns = 1, "falls counted in a plain match");
    REFUSED(page.room[3].level = 4, "a boss in the arena of another");
    REFUSED(page.room[3].boss = TRIALS_NO_BOSS, "a boss room with no boss");
    REFUSED(page.room[3].respawns = 0, "a boss room with no falls");
    REFUSED(page.room[3].bots = TRIALS_ROOM_BOTS, "a boss with six bots");
}

/**
 * Gives the bit of a cell.
 * @param cell The cell.
 * @return The bit.
 */
static uint64_t bit(unsigned cell) {
    return UINT64_C(1) << cell;
}

/** A step goes to the nearest open room, one in line first, and stays when none lies that way. */
static void steps_find_the_nearest(void) {
    const TrialsPage page = small_page();
    const uint64_t all = bit(DOOR) | bit(HALL) | bit(RING) | bit(BOSS);

    Test_Check(TrialsPage_Room(&page, RING) == &page.room[2] && TrialsPage_Room(&page, 0) == nullptr, "a room is found by number");
    Test_Check(TrialsPage_Step(&page, all, DOOR, TRIALS_STEP_UP) == HALL, "up goes to the room above");
    Test_Check(TrialsPage_Step(&page, all, HALL, TRIALS_STEP_RIGHT) == RING, "right goes to the room beside");
    Test_Check(TrialsPage_Step(&page, all, HALL, TRIALS_STEP_UP) == BOSS, "up reaches a room of another column");
    Test_Check(TrialsPage_Step(&page, all, BOSS, TRIALS_STEP_DOWN) == RING, "down takes the nearer of two rooms off the line");
    Test_Check(TrialsPage_Step(&page, all, DOOR, TRIALS_STEP_LEFT) == TRIALS_NO_ROOM, "nothing lies to the left");
    Test_Check(TrialsPage_Step(&page, all & ~bit(HALL), DOOR, TRIALS_STEP_UP) == RING, "a shut room is passed over");
    Test_Check(TrialsPage_Step(&page, 0, DOOR, TRIALS_STEP_UP) == TRIALS_NO_ROOM, "no open room takes no step");
}

/**
 * Runs the tests of a page.
 * @return 0. A failed check ends the program with its reason.
 */
int main(void) {
    golden_pages_pass();
    faults_are_refused();
    steps_find_the_nearest();
    return 0;
}
