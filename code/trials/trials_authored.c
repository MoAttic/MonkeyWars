/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Trials maps that packs author: the strict reader of data/<pack>/trials/<id>.json and the providers it makes.
 * The schema is code/assets/schemas/monkeywars.trials.1.schema.json, and trials_graph.h states the rules it cannot.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_cast.h"
#include "assets/pack_json.h"
#include "motech/pack_archive.h"
#include "motech/status.h"
#include "motech/text.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"
#include "trials/trials_boss.h"
#include "trials/trials_graph.h"
#include "trials/trials_run.h"

/** The most of a map: 48 floors of 7 columns, 256 rooms, and the bytes of a room name. */
enum { FLOORS_MOST = 48, PAGES_MOST = FLOORS_MOST / TRIALS_FLOORS, ROOMS_MOST = 256, NAME_MOST = 32 };
enum { IDS = PAGES_MOST * TRIALS_PAGE_STRIDE };
/** The most a room may ask for. TrialsPage_Check holds the same numbers for every provider. */
enum { GOAL_MOST = 100, MINUTES_MOST = 20, RESPAWNS_MOST = 9 };

/** The arenas of the cartridge by level. */
static const char *const k_arenas[] = {
    "proving-grounds", "basic-training", "crossroads", "grim-retreat", "cathedral",     "fallout",      "boxed-set",
    "dire-straight",   "prey",           "warehouse",  "water-temple", "bomb-shelter",  "tempered",     "earth-temple",
    "fire-temple",     "mystic",         "bottleneck", "tightrope",    "the-pit",       "leap-of-faith", "wicked-dance",
    "bunker",          "amphitheater",   "fire-walker", "crypts",      "breakdown",     "retaliation",  "hopeless",
    "matrix",          "fathom",         "the-pedestal", "defcon-5",   "spirit-temple", "stronghold",   "courtyard",
    "starlight"};
enum { ARENAS = sizeof k_arenas / sizeof k_arenas[0] };

static const char *const k_tiers[] = {"easy", "medium", "hard"};
enum { TIERS = sizeof k_tiers / sizeof k_tiers[0] };

/** One map. */
typedef struct Graph {
    TrialsProvider provider; /* first, so the provider is the map */
    char key[TRIALS_KEY_BYTES], title[TRIALS_TITLE_BYTES];
    int pages;
    TrialsPage page[PAGES_MOST];
} Graph;

/** What the reader works on. */
typedef struct Reader {
    const Pack_Additive *pack;
    const Com_Json *rooms;
    Graph *graph;
    TrialsRoomId id[ROOMS_MOST]; /* by the place of the room in rooms */
} Reader;

static Graph **s_graphs;
static size_t s_count, s_room;
static bool s_open;

/* ---- values ------------------------------------------------------------------------------------------------------ */

/**
 * Reads a whole number.
 * @param object The object.
 * @param key The member.
 * @param low The least value.
 * @param high The greatest value.
 * @param out Receives the number.
 * @return False for a missing member, another kind of value or a number out of range.
 */
static bool whole(const Com_Json *object, const char *key, int low, int high, int *out) {
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsInteger(value)) {
        return false;
    }
    const long long read = Com_JsonGetInteger(value);
    *out = (int)read;
    return read >= low && read <= high;
}

/**
 * Finds a string in a list of words.
 * @param value The value.
 * @param words The words.
 * @param count How many there are.
 * @return The place of the word, or -1.
 */
static int word(const Com_Json *value, const char *const *words, int count) {
    for (int i = 0; i < count; i++) {
        if (Pack_JsonIs(value, words[i])) {
            return i;
        }
    }
    return -1;
}

/**
 * Tells whether a string is an id: small letters, digits and dashes, a letter or a digit first.
 * @param text The string, or nullptr.
 * @return True for an id of 1 to NAME_MOST letters.
 */
static bool is_id(const char *text) {
    const size_t length = text != nullptr ? strlen(text) : 0;
    if (length == 0 || length > NAME_MOST) {
        return false;
    }
    return text[0] != '-' && strspn(text, "abcdefghijklmnopqrstuvwxyz0123456789-") == length;
}

/**
 * Finds a room by name.
 * @param reader The reader.
 * @param name The value that names it.
 * @return Its number, or TRIALS_NO_ROOM.
 */
static TrialsRoomId find_room(const Reader *reader, const Com_Json *name) {
    for (size_t i = 0; i < Com_JsonSize(reader->rooms); i++) {
        if (Pack_JsonIs(name, Com_JsonKeyAt(reader->rooms, i, nullptr))) {
            return reader->id[i];
        }
    }
    return TRIALS_NO_ROOM;
}

/**
 * Reads a list of rooms.
 * @param reader The reader.
 * @param list The value.
 * @param least The fewest rooms it may name.
 * @param out Receives the numbers, at most TRIALS_COLUMNS.
 * @return How many there are, or -1 for a list of a wrong length, a name that is no room or one named twice.
 */
static int read_rooms(const Reader *reader, const Com_Json *list, int least, TrialsRoomId out[TRIALS_COLUMNS]) {
    static_assert((int)TRIALS_ROOM_OPENS == (int)TRIALS_COLUMNS, "a link list and a start list have one length");
    const int count = (int)Com_JsonSize(list);
    if (!Com_JsonIsArray(list) || count < least || count > TRIALS_COLUMNS) {
        return -1;
    }
    for (int i = 0; i < count; i++) {
        out[i] = find_room(reader, Com_JsonAt(list, (size_t)i));
        if (out[i] == TRIALS_NO_ROOM) {
            return -1;
        }
        for (int j = 0; j < i; j++) {
            if (out[j] == out[i]) {
                return -1;
            }
        }
    }
    return count;
}

/* ---- rooms ------------------------------------------------------------------------------------------------------- */

/**
 * Reads the bots of a room.
 * @param list The value.
 * @param room Receives them.
 * @return The reason of a refusal, or nullptr.
 */
static const char *read_bots(const Com_Json *list, TrialsRoom *room) {
    static const char *const members[] = {"character", "difficulty", nullptr};

    if (!Com_JsonIsArray(list) || Com_JsonSize(list) > TRIALS_ROOM_BOTS) {
        return "bots is no list of up to six bots";
    }
    for (size_t i = 0; i < Com_JsonSize(list); i++) {
        const Com_Json *item = Com_JsonAt(list, i);
        const char *name = Com_JsonGetString(Com_JsonMember(item, "character"), nullptr);
        const int tier = word(Com_JsonMember(item, "difficulty"), k_tiers, TIERS);
        if (!Pack_JsonOnly(item, members) || name == nullptr || tier < 0) {
            return "a bot has a character and a difficulty and nothing else";
        }
        const int character = strchr(name, ':') != nullptr ? Pack_CastFind(name) : TrialsBoss_Champion(name);
        if (character < 0) {
            return "a bot is a character nobody has";
        }
        room->bot[room->bots++] = (TrialsBot){.character = (int16_t)character, .tier = (uint8_t)tier};
    }
    return nullptr;
}

/**
 * Finds the level of an arena name.
 * @param value The value.
 * @return The level, or -1 for a name that is no arena or one whose arena did not load.
 */
static int find_arena(const Com_Json *value) {
    const char *name = Com_JsonGetString(value, nullptr);
    if (name == nullptr || strchr(name, ':') == nullptr) {
        return word(value, k_arenas, ARENAS);
    }
    const int level = Pack_ArenaFind(name);
    const Pack_Arena *arena = level >= 0 ? Pack_ArenaByLevel((uint32_t)level) : nullptr;
    return arena != nullptr && !arena->hidden ? level : -1;
}

/**
 * Reads the members of a room that is no boss.
 * @param item The value.
 * @param room Receives them.
 * @return The reason of a refusal, or nullptr.
 */
static const char *read_match(const Com_Json *item, TrialsRoom *room) {
    static const char *const members[] = {"kind", "column", "floor",  "arena", "mode", "goal",
                                          "minutes", "bots", "reward", "step",  "opens", nullptr};
    static const char *const modes[] = {"frag-tag", "bloodlust", "team"};
    const int mode = word(Com_JsonMember(item, "mode"), modes, 3);
    int goal = 0;

    if (!Pack_JsonOnly(item, members)) {
        return "it has a member that a match has not";
    }
    if (mode < 0) {
        return "the mode is unknown";
    }
    if (!whole(item, "goal", 1, GOAL_MOST, &goal)) {
        return "the goal is out of range";
    }
    room->mode = (TrialsMode)(TRIALS_FRAG_TAG + mode);
    room->goal = (uint8_t)goal;
    room->level = find_arena(Com_JsonMember(item, "arena"));
    return room->level < 0 ? "no arena has this name" : nullptr;
}

/**
 * Reads the members of a boss room. A champion names the arena it fights in, every other boss has its own.
 * @param item The value.
 * @param room Receives them.
 * @return The reason of a refusal, or nullptr.
 */
static const char *read_boss(const Com_Json *item, TrialsRoom *room) {
    static const char *const members[] = {"kind", "column", "floor",  "boss", "difficulty", "respawns",
                                          "minutes", "bots", "reward", "step", "opens", "arena", nullptr};
    const char *boss = Com_JsonGetString(Com_JsonMember(item, "boss"), nullptr);
    const int tier = word(Com_JsonMember(item, "difficulty"), k_tiers, TIERS);
    int respawns = 0;

    if (!Pack_JsonOnly(item, members)) {
        return "it has a member that a boss room has not";
    }
    if (boss == nullptr || strlen(boss) >= sizeof room->boss) {
        return "it names no boss";
    }
    if (tier < 0) {
        return "the difficulty of its boss is unknown";
    }
    if (!whole(item, "respawns", 1, RESPAWNS_MOST, &respawns)) {
        return "the respawns are out of range";
    }
    Com_Text(room->boss, sizeof room->boss, "%s", boss);
    room->mode = TRIALS_TEAM;
    room->tier = (uint8_t)tier;
    room->respawns = (uint8_t)respawns;
    const bool champion = TrialsBoss_Champion(boss) >= 0;
    if (!champion && TrialsBoss_Level(boss) < 0) {
        return "nobody has its boss";
    }
    if (champion != Com_JsonContains(item, "arena")) {
        return "a champion names its arena, and any other boss has its own";
    }
    room->level = champion ? find_arena(Com_JsonMember(item, "arena")) : TrialsBoss_Level(boss);
    return room->level < 0 ? "no arena has this name" : nullptr;
}

/**
 * Reads the unlock step of a room.
 * @param reader The reader.
 * @param item The room.
 * @param room Receives the step, or none.
 * @return False for a step that pack.json does not have.
 */
static bool read_step(const Reader *reader, const Com_Json *item, TrialsRoom *room) {
    if (!Com_JsonContains(item, "step")) {
        return true;
    }
    for (size_t i = 0; i < reader->pack->unlock_count; i++) {
        const char *step = reader->pack->unlocks[i].id;
        if (Pack_JsonIs(Com_JsonMember(item, "step"), step)) {
            Com_Text(room->step, sizeof room->step, "%s", step);
            return true;
        }
    }
    return false;
}

/**
 * Reads a room without its links.
 * @param reader The reader.
 * @param item The value.
 * @param id Its number.
 * @param room Receives it.
 * @return The reason of a refusal, or nullptr.
 */
static const char *read_room(const Reader *reader, const Com_Json *item, TrialsRoomId id, TrialsRoom *room) {
    static const char *const kinds[] = {"match", "bonus", "challenge", "boss", "mini-boss"};
    static const char *const rewards[] = {"none", "weapon", "lifeline", "life"};
    const int kind = word(Com_JsonMember(item, "kind"), kinds, 5), reward = word(Com_JsonMember(item, "reward"), rewards, 4);
    int minutes = 0;

    *room = (TrialsRoom){.id = id};
    if (kind < 0 || reward < 0) {
        return "the kind or the reward is unknown";
    }
    if (!whole(item, "minutes", 1, MINUTES_MOST, &minutes)) {
        return "the minutes are out of range";
    }
    room->kind = (TrialsKind)kind;
    room->reward = (TrialsReward)reward;
    room->minutes = (uint8_t)minutes;
    Com_Text(room->theme, sizeof room->theme, "%s", reader->pack->id);
    const char *fault = TrialsKind_HasBoss(room->kind) ? read_boss(item, room) : read_match(item, room);
    if (fault == nullptr) {
        fault = read_bots(Com_JsonMember(item, "bots"), room);
    }
    if (fault == nullptr && !read_step(reader, item, room)) {
        fault = "pack.json has no unlock step of this name";
    }
    return fault;
}

/**
 * Finds the room of a number.
 * @param graph The map.
 * @param id The number, one of the map.
 * @return The room.
 */
static TrialsRoom *room_of(Graph *graph, TrialsRoomId id) {
    TrialsPage *page = &graph->page[TrialsRoom_Page(id)];
    for (int i = 0; i < page->rooms; i++) {
        if (page->room[i].id == id) {
            return &page->room[i];
        }
    }
    return nullptr;
}

/* ---- the whole map ----------------------------------------------------------------------------------------------- */

/**
 * Writes a refusal.
 * @param why Receives the words.
 * @param capacity Its bytes.
 * @param where The room or the member, or nullptr for the whole map.
 * @param reason The reason.
 * @return MOTECH_ERR_FORMAT.
 */
static int refuse(char *why, size_t capacity, const char *where, const char *reason) {
    if (why != nullptr && capacity > 0) {
        motech_text_message(why, capacity, "%s: %s", where != nullptr ? where : "the map", reason);
    }
    return MOTECH_ERR_FORMAT;
}

/**
 * Gives every room its number from its column and its floor.
 * @param reader Receives the numbers.
 * @param at Receives for each number the place of its room, or -1.
 * @param name Receives the name of a refused room.
 * @return The reason of a refusal, or nullptr.
 */
static const char *number_rooms(Reader *reader, int at[IDS], const char **name) {
    const size_t count = Com_JsonSize(reader->rooms);

    for (int i = 0; i < IDS; i++) {
        at[i] = -1;
    }
    if (!Com_JsonIsObject(reader->rooms) || count == 0 || count > ROOMS_MOST) {
        return "rooms holds 1 to 256 rooms";
    }
    for (size_t i = 0; i < count; i++) {
        const Com_Json *item = Com_JsonAt(reader->rooms, i);
        int column = 0, floor = 0;
        *name = Com_JsonKeyAt(reader->rooms, i, nullptr);
        if (!is_id(*name)) {
            return "a room name has small letters, digits and dashes";
        }
        if (!whole(item, "column", 0, TRIALS_COLUMNS - 1, &column) || !whole(item, "floor", 1, FLOORS_MOST, &floor)) {
            return "it stands off the map";
        }
        const int up = floor - 1;
        reader->id[i] = up / TRIALS_FLOORS * TRIALS_PAGE_STRIDE + up % TRIALS_FLOORS * TRIALS_COLUMNS + column;
        if (at[reader->id[i]] >= 0) {
            return "another room stands on its spot";
        }
        at[reader->id[i]] = (int)i;
    }
    return nullptr;
}

/**
 * Reads every room onto its page, by rising number, and then the links.
 * @param reader The reader.
 * @param at For each number the place of its room, or -1.
 * @param name Receives the name of a refused room.
 * @return The reason of a refusal, or nullptr.
 */
static const char *fill_pages(const Reader *reader, const int at[IDS], const char **name) {
    Graph *graph = reader->graph;

    for (TrialsRoomId id = 0; id < IDS; id++) {
        if (at[id] < 0) {
            continue;
        }
        TrialsPage *page = &graph->page[TrialsRoom_Page(id)];
        *name = Com_JsonKeyAt(reader->rooms, (size_t)at[id], nullptr);
        page->number = TrialsRoom_Page(id);
        graph->pages = page->number + 1;
        const char *fault = read_room(reader, Com_JsonAt(reader->rooms, (size_t)at[id]), id, &page->room[page->rooms++]);
        if (fault != nullptr) {
            return fault;
        }
    }
    for (size_t i = 0; i < Com_JsonSize(reader->rooms); i++) {
        TrialsRoom *room = room_of(graph, reader->id[i]);
        const int opens = read_rooms(reader, Com_JsonMember(Com_JsonAt(reader->rooms, i), "opens"), 0, room->open);
        *name = Com_JsonKeyAt(reader->rooms, i, nullptr);
        if (opens < 0) {
            return "opens is no list of up to seven rooms, each named once";
        }
        room->opens = (uint8_t)opens;
    }
    *name = nullptr;
    return nullptr;
}

/**
 * Marks every room that leads to a marked one, or that a marked one leads to.
 * @param graph The map.
 * @param mark One mark for each number.
 * @param back True to go from a room to those that open it.
 */
static void spread(const Graph *graph, bool mark[IDS], bool back) {
    bool more = true;
    while (more) {
        more = false;
        for (int p = 0; p < graph->pages; p++) {
            for (int i = 0; i < graph->page[p].rooms; i++) {
                const TrialsRoom *room = &graph->page[p].room[i];
                for (int k = 0; k < room->opens; k++) {
                    const TrialsRoomId from = back ? room->open[k] : room->id;
                    const TrialsRoomId to = back ? room->id : room->open[k];
                    if (mark[from] && !mark[to]) {
                        mark[to] = more = true;
                    }
                }
            }
        }
    }
}

/**
 * Checks the rules that need the whole map: every room is in reach, and a page turn still leads to a finish.
 * @param reader The reader.
 * @param name Receives the name of a refused room.
 * @return The reason of a refusal, or nullptr.
 */
static const char *check_ways(const Reader *reader, const char **name) {
    bool reached[IDS] = {false}, good[IDS] = {false};
    Graph *graph = reader->graph;

    for (int i = 0; i < graph->page[0].starts; i++) {
        reached[graph->page[0].start[i]] = true;
    }
    for (size_t i = 0; i < Com_JsonSize(reader->rooms); i++) {
        good[reader->id[i]] = room_of(graph, reader->id[i])->finish;
    }
    spread(graph, reached, false);
    spread(graph, good, true);
    for (size_t i = 0; i < Com_JsonSize(reader->rooms); i++) {
        const TrialsRoom *room = room_of(graph, reader->id[i]);
        bool turns = false, leads = false;
        *name = Com_JsonKeyAt(reader->rooms, i, nullptr);
        if (!reached[room->id]) {
            return "nobody can reach it";
        }
        for (int k = 0; k < room->opens; k++) {
            const bool ahead = TrialsRoom_Page(room->open[k]) != TrialsRoom_Page(room->id);
            turns = turns || ahead;
            const bool onward = ahead && good[room->open[k]];
            leads = leads || onward;
        }
        if (turns && !leads) {
            return "it turns to a page with no way to a finish";
        }
    }
    *name = nullptr;
    return nullptr;
}

/**
 * Reads the rooms, the start and the finish.
 * @param reader The reader.
 * @param document The document.
 * @param why Receives the reason of a refusal.
 * @param capacity Its bytes.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_map(Reader *reader, const Com_Json *document, char *why, size_t capacity) {
    TrialsRoomId finish[TRIALS_COLUMNS];
    Graph *graph = reader->graph;
    int at[IDS];
    const char *name = nullptr;

    const char *fault = number_rooms(reader, at, &name);
    if (fault == nullptr) {
        fault = fill_pages(reader, at, &name);
    }
    if (fault != nullptr) {
        return refuse(why, capacity, name, fault);
    }
    graph->page[0].starts = read_rooms(reader, Com_JsonMember(document, "start"), 1, graph->page[0].start);
    if (graph->page[0].starts < 0) {
        return refuse(why, capacity, "start", "it is no list of one to seven rooms, each named once");
    }
    const int finishes = read_rooms(reader, Com_JsonMember(document, "finish"), 1, finish);
    if (finishes < 0) {
        return refuse(why, capacity, "finish", "it is no list of one to seven rooms, each named once");
    }
    for (int i = 0; i < finishes; i++) {
        room_of(graph, finish[i])->finish = true;
    }
    for (int i = 0; i < graph->pages; i++) {
        graph->page[i].number = i; /* a page with no room is refused by its number */
        const int status = TrialsPage_Check(&graph->page[i], why, capacity);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    fault = check_ways(reader, &name);
    return fault != nullptr ? refuse(why, capacity, name, fault) : MOTECH_OK;
}

/**
 * Reads the members of the map that are no rooms.
 * @param document The document.
 * @param stem The file name without .json.
 * @param graph Receives the title and the lives.
 * @return The reason of a refusal, or nullptr.
 */
static const char *read_head(const Com_Json *document, const char *stem, Graph *graph) {
    static const char *const members[] = {"schema", "id", "title", "lives", "start", "finish", "rooms", nullptr};
    size_t length = 0;
    const char *title = Com_JsonGetString(Com_JsonMember(document, "title"), &length);

    if (!Pack_JsonIs(Com_JsonMember(document, "schema"), TRIALS_GRAPH_SCHEMA)) {
        return "its schema is not " TRIALS_GRAPH_SCHEMA;
    }
    if (!Pack_JsonOnly(document, members)) {
        return "it has an unknown member";
    }
    if (!is_id(stem) || !Pack_JsonIs(Com_JsonMember(document, "id"), stem)) {
        return "the id is not the file name";
    }
    if (title == nullptr || length == 0 || length >= sizeof graph->title) {
        return "the title has 1 to 24 letters";
    }
    for (size_t i = 0; i < length; i++) {
        if ((unsigned char)title[i] < ' ' || title[i] == 0x7F) {
            return "the title has a control character";
        }
    }
    Com_Text(graph->title, sizeof graph->title, "%s", title);
    return whole(document, "lives", 1, TRIALS_LIVES_MOST, &graph->provider.lives) ? nullptr : "the lives are out of range";
}

/**
 * Gives a page of a map. The seed and the rerolls change nothing: every room is authored.
 * @param self The map.
 * @param seed Unused.
 * @param number The page.
 * @param rerolls Unused.
 * @param out Receives it.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND past the last page.
 */
static int give_page(void *self, uint64_t seed, int number, const TrialsRerolls *rerolls, TrialsPage *out) {
    const Graph *graph = self;
    (void)seed;
    (void)rerolls;
    if (number < 0 || number >= graph->pages) {
        return MOTECH_ERR_NOT_FOUND;
    }
    *out = graph->page[number];
    return MOTECH_OK;
}

/**
 * Reads one graph. For the loader and its test.
 * @param pack The pack that holds the file, for rule 9 and the key. Its archive is not read.
 * @param stem The file name without .json, which the id must equal.
 * @param text The words of the file.
 * @param length How many bytes it has.
 * @param out Receives the graph, which Trials_GraphFree frees.
 * @param why Receives why a map is refused.
 * @param capacity The room of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT with the reason in why, or MOTECH_ERR_NOMEM.
 */
int Trials_GraphRead(const Pack_Additive *pack, const char *stem, const char *text, size_t length, TrialsProvider **out,
                     char *why, size_t capacity) {
    *out = nullptr;
    Com_Json *document = Com_JsonParse(text, length);
    if (document == nullptr) {
        return refuse(why, capacity, nullptr, "it is no JSON document");
    }
    Graph *graph = calloc(1, sizeof *graph);
    if (graph == nullptr) {
        Com_JsonFree(document);
        return MOTECH_ERR_NOMEM;
    }
    Reader reader = {.pack = pack, .rooms = Com_JsonMember(document, "rooms"), .graph = graph};
    const char *fault = read_head(document, stem, graph);
    const int status =
        fault != nullptr ? refuse(why, capacity, nullptr, fault) : read_map(&reader, document, why, capacity);
    Com_JsonFree(document);
    if (status != MOTECH_OK) {
        free(graph);
        return status;
    }
    Com_Text(graph->key, sizeof graph->key, "%s:%s", pack->id, stem);
    graph->provider.key = graph->key;
    graph->provider.title = graph->title;
    graph->provider.page = give_page;
    graph->provider.self = graph;
    *out = &graph->provider;
    return MOTECH_OK;
}

/**
 * Lets a map go.
 * @param graph The map, or nullptr.
 */
void Trials_GraphFree(TrialsProvider *graph) {
    if (graph != nullptr) {
        free(graph->self);
    }
}

/* ---- the maps of the packs --------------------------------------------------------------------------------------- */

/** The pack whose maps are read. */
typedef struct PackMaps {
    const Pack_Additive *pack;
    const MoTechArchive *archive;
} PackMaps;

/**
 * Keeps a map that was read.
 * @param graph The map, which is freed when it cannot be kept.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int keep(TrialsProvider *graph) {
    if (s_count == s_room) {
        const size_t room = s_room > 0 ? 2 * s_room : 8;
        Graph **grown = (Graph **)realloc((void *)s_graphs, room * sizeof *grown);
        if (grown == nullptr) {
            Trials_GraphFree(graph);
            return MOTECH_ERR_NOMEM;
        }
        s_graphs = grown;
        s_room = room;
    }
    s_graphs[s_count++] = graph->self;
    return MOTECH_OK;
}

/**
 * Reads one file of a pack. A file that is no map is left out with its reason on stderr.
 * @param user The PackMaps.
 * @param name The file name.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int read_file(void *user, const char *name) {
    const PackMaps *maps = user;
    const size_t length = strlen(name);
    char path[256], stem[NAME_MOST + 1] = "", why[192] = "it cannot be read";
    void *bytes = nullptr;
    size_t size = 0;
    TrialsProvider *graph = nullptr;

    if (length > 5 && length - 5 <= NAME_MOST && strcmp(name + length - 5, ".json") == 0) {
        Com_Text(stem, sizeof stem, "%.*s", (int)(length - 5), name);
    }
    int status = MOTECH_ERR_FORMAT;
    if (stem[0] == '\0') {
        Com_Text(why, sizeof why, "%s", "a map is <id>.json with an id of up to 32 letters");
    } else if (Com_Format(path, sizeof path, "data/%s/trials/%s", maps->pack->id, name)) {
        status = motech_archive_read_unchecked(maps->archive, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size);
    }
    if (status == MOTECH_OK) {
        status = Trials_GraphRead(maps->pack, stem, bytes, size, &graph, why, sizeof why);
        free(bytes);
    }
    if (status == MOTECH_ERR_NOMEM) {
        return status;
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "trials: the map %s of the pack %s is left out: %s\n", name, maps->pack->id, why);
        return MOTECH_OK;
    }
    return keep(graph);
}

/**
 * Reads every graph of the additive packs, after Pack_AdditiveOpen. A graph that breaks a rule is left out with its pack, its
 * file and the reason on stderr. The rest of its pack still loads.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS when they are read already or MOTECH_ERR_NOMEM.
 */
int Trials_AuthoredOpen(void) {
    if (s_open) {
        return MOTECH_ERR_EXISTS;
    }
    s_open = true;
    for (size_t i = 0; i < Pack_AdditiveCount(); i++) {
        PackMaps maps = {.pack = Pack_AdditiveAt(i), .archive = Pack_AdditiveArchive(i)};
        char directory[PACK_DIR_BYTES];
        Com_Text(directory, sizeof directory, "data/%s/trials", maps.pack->id);
        const int status = motech_archive_list(maps.archive, directory, read_file, &maps);
        if (status != MOTECH_OK) {
            Trials_AuthoredClose();
            return status;
        }
    }
    return MOTECH_OK;
}

/** Lets every map of the packs go. */
void Trials_AuthoredClose(void) {
    for (size_t i = 0; i < s_count; i++) {
        free(s_graphs[i]);
    }
    free((void *)s_graphs);
    s_graphs = nullptr;
    s_count = s_room = 0;
    s_open = false;
}

/**
 * Counts the maps of the packs.
 * @return How many.
 */
size_t Trials_AuthoredCount(void) {
    return s_count;
}

/**
 * Finds a map of the packs by its place.
 * @param index Its place.
 * @return The graph, by pack id and then by graph id, or nullptr past the end.
 */
const TrialsProvider *Trials_AuthoredAt(size_t index) {
    return index < s_count ? &s_graphs[index]->provider : nullptr;
}

/**
 * Finds a map of the packs by its key.
 * @param key The key.
 * @return The graph of a key, or nullptr for a pack or a graph that is gone.
 */
const TrialsProvider *Trials_AuthoredFind(const char *key) {
    for (size_t i = 0; i < s_count; i++) {
        if (strcmp(s_graphs[i]->key, key) == 0) {
            return &s_graphs[i]->provider;
        }
    }
    return nullptr;
}
