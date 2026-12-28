/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The golden pages of the endless climb: the document and the reader of its pages and rooms. */
#ifndef GOLDEN_PAGES_H
#define GOLDEN_PAGES_H

#include <stdio.h>
#include <string.h>

#include "qcommon/com_format.h"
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
    static const char *const kinds[] = {"match", "bonus", "challenge", "boss", "mini-boss"};
    static const char *const modes[] = {"", "frag-tag", "bloodlust", "team"};
    static const char *const rewards[] = {"none", "weapon", "lifeline", "life"};
    const Com_Json *bots = Com_JsonMember(item, "bots");
    TrialsRoom room = {
        .id = page * TRIALS_PAGE_STRIDE + number(item, "cell"),
        .kind = (TrialsKind)word(item, "kind", kinds, 5),
        .level = number(item, "level"),
        .reward = (TrialsReward)word(item, "reward", rewards, 4),
        .goal = (uint8_t)number(item, "goal"),
        .minutes = (uint8_t)number(item, "minutes"),
        .respawns = (uint8_t)number(item, "respawns"),
        .bots = (uint8_t)Com_JsonSize(bots),
    };
    room.mode = (TrialsMode)word(item, "mode", modes, 4);
    if (TrialsKind_HasBoss(room.kind)) {
        room.tier = (uint8_t)number(item, "boss_tier");
        Com_Text(room.boss, sizeof room.boss, "%s", Com_JsonGetString(Com_JsonMember(item, "boss"), nullptr));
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
    const Com_Json *doors = Com_JsonMember(item, "doors");

    memset(page, 0, sizeof *page);
    page->number = number(item, "section");
    Test_Check(Com_JsonSize(rooms) <= TRIALS_PAGE_ROOMS && (Com_JsonSize(doors) == 0) == (page->number > 0) && Com_JsonSize(doors) <= 5,
               "a golden page fits, and the first one has its doors");
    for (size_t i = 0; i < Com_JsonSize(rooms); i++) {
        page->room[page->rooms++] = read_room(page->number, Com_JsonAt(rooms, i));
    }
    for (size_t i = 0; i < Com_JsonSize(links); i++) {
        const Com_Json *link = Com_JsonAt(links, i);
        add_link(page, (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(link, 0)), (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(link, 1)));
    }
    for (size_t i = 0; page->number == 0 && i < Com_JsonSize(doors); i++) {
        page->start[page->starts++] = (TrialsRoomId)Com_JsonGetInteger(Com_JsonAt(doors, i));
    }
}

#endif
