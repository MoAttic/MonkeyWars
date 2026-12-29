/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The maps that packs author: the fixture loads whole, every broken copy of it is refused with its reason, a boss of a pack
 * counts once a source plays it, and a bad file leaves the other maps of its pack loaded. The pack and its archive are faked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_cast.h"
#include "assets/pack_pk3.h"
#include "motech/status.h"
#include "qcommon/com_json.h"
#include "test_check.h"
#include "trials/trials_boss.h"
#include "trials/trials_graph.h"

static const char fixture[] = {
#embed "../../code/trials/tests/fixtures/data/fixture/trials/gauntlet.json"
    , '\0'};

enum { YARD = PACK_LEVEL_FIRST, VAULT = PACK_LEVEL_FIRST + 1, TORN = PACK_LEVEL_FIRST + 2, SCOUT = PACK_CHARACTER_FIRST,
       HULK = PACK_CHARACTER_FIRST + 1 };

/* ---- the pack ---------------------------------------------------------------------------------------------------- */

static const Pack_Arena k_arenas[] = {
    {.level = YARD, .name = "fixture:yard"},
    {.level = VAULT, .name = "fixture:vault"},
    {.level = TORN, .name = "fixture:torn", .hidden = true},
};
static const Pack_Unlock k_steps[] = {{.id = "first"}, {.id = "gauntlet-won"}};
static const Pack_Additive k_pack = {.id = "fixture", .unlocks = k_steps, .unlock_count = 2};

size_t Pack_AdditiveCount(void) {
    return 1;
}
const Pack_Additive *Pack_AdditiveAt(size_t index) {
    return index == 0 ? &k_pack : nullptr;
}
Pack_Pk3 *Pack_AdditiveArchive(size_t index) {
    static char archive;
    return index == 0 ? (Pack_Pk3 *)&archive : nullptr;
}
const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    return level >= YARD && level <= TORN ? &k_arenas[level - YARD] : nullptr;
}
int Pack_ArenaFind(const char *name) {
    for (size_t i = 0; i < sizeof k_arenas / sizeof k_arenas[0]; i++) {
        if (strcmp(k_arenas[i].name, name) == 0) {
            return (int)k_arenas[i].level;
        }
    }
    return -1;
}
int Pack_CastFind(const char *name) {
    if (strcmp(name, "fixture:hulk") == 0) {
        return HULK;
    }
    return strcmp(name, "fixture:scout") == 0 ? SCOUT : -1;
}
const Pack_Character *Pack_CastByNumber(int number) {
    /* The hulk is a body for bosses alone. */
    static const Pack_Character cast[] = {{.pack = "fixture", .id = "scout"}, {.pack = "fixture", .id = "hulk", .boss = true}};
    return number == SCOUT || number == HULK ? &cast[number - SCOUT] : nullptr;
}
const char *Pack_CastName(int number) {
    return number == SCOUT ? "fixture:scout" : nullptr;
}

/** The files of the pack, by name. */
static const char *const k_files[] = {"broken.json", "gauntlet.json", "notes.txt"};

int Pack_Pk3ListDir(const Pack_Pk3 *pk3, const char *rel_dir, MoTechFsNameFn fn, void *user) {
    int status = MOTECH_OK;
    Test_Check(pk3 != nullptr && strcmp(rel_dir, "data/fixture/trials") == 0, "the maps stand in the trials folder of the pack");
    for (size_t i = 0; i < sizeof k_files / sizeof k_files[0] && status == MOTECH_OK; i++) {
        status = fn(user, k_files[i]);
    }
    return status;
}
int Pack_Pk3Read(const Pack_Pk3 *pk3, const char *rel_path, size_t max_bytes, void **data, size_t *size) {
    const char *text = strcmp(rel_path, "data/fixture/trials/gauntlet.json") == 0 ? fixture : "{";
    (void)pk3;
    *size = strlen(text);
    Test_Check(*size <= max_bytes, "a map fits a document");
    *data = malloc(*size + 1);
    Test_Check(*data != nullptr, "the test has memory");
    memcpy(*data, text, *size + 1);
    return MOTECH_OK;
}

/* ---- the fights of the pack ---------------------------------------------------------------------------------------- */

static const char *boss_at(void *user, int place) {
    static const char *const names[] = {"fixture:warden", "fixture:ranger"};
    (void)user;
    return place < 2 ? names[place] : nullptr;
}
static int boss_level(void *user, const char *id) {
    (void)user;
    if (strcmp(id, "fixture:ranger") == 0) {
        return YARD;
    }
    return strcmp(id, "fixture:warden") == 0 ? VAULT : -1;
}
static bool boss_mini(void *user, const char *id) {
    (void)user;
    return strcmp(id, "fixture:ranger") == 0;
}
static int boss_body(void *user, const char *id) {
    (void)user;
    return strcmp(id, "fixture:ranger") == 0 ? SCOUT : -1;
}

/* ---- the tests --------------------------------------------------------------------------------------------------- */

/** Parses the fixture. */
static Com_Json *document(void) {
    Com_Json *value = Com_JsonParse(fixture, strlen(fixture));
    Test_Check(value != nullptr, "the fixture is JSON");
    return value;
}

/** Finds a room of a document. */
static Com_Json *room(Com_Json *value, const char *name) {
    Com_Json *found = Com_JsonMember(Com_JsonMember(value, "rooms"), name);
    Test_Check(found != nullptr, name);
    return found;
}

/** Sets a member to the value a text states. */
static void put(Com_Json *object, const char *key, const char *text) {
    Com_Json *value = Com_JsonParse(text, strlen(text));
    Test_Check(value != nullptr && Com_JsonSet(object, key, value), text);
}

/** Reads a document as the map gauntlet and frees it. */
static int read(Com_Json *value, TrialsProvider **out, char *why, size_t capacity) {
    size_t length = 0;
    char *text = Com_JsonDump(value, -1, &length);
    Test_Check(text != nullptr, "the document is written");
    const int status = Trials_GraphRead(&k_pack, "gauntlet", text, length, out, why, capacity);
    free(text);
    Com_JsonFree(value);
    return status;
}

/** The fixture gives one page with every room as it is written. */
static void fixture_loads(void) {
    TrialsProvider *graph = nullptr;
    TrialsPage page;
    char why[192] = "";

    Test_Check(read(document(), &graph, why, sizeof why) == MOTECH_OK, why);
    Test_Check(strcmp(graph->key, "fixture:gauntlet") == 0 && strcmp(graph->title, "Fixture Gauntlet") == 0 && graph->lives == 3 &&
                   !graph->rerolls && !graph->endless,
               "the head of the map");
    Test_Check(graph->page(graph->self, 7, 0, nullptr, &page) == MOTECH_OK && page.rooms == 7 && page.starts == 3,
               "the page has every room and three starts");
    Test_Check(graph->page(graph->self, 7, 1, nullptr, &page) == MOTECH_ERR_NOT_FOUND, "the map ends after its page");
    const TrialsRoom *yard = TrialsPage_Room(&page, 4), *hard = TrialsPage_Room(&page, 9), *boss = TrialsPage_Room(&page, 17);
    Test_Check(yard != nullptr && yard->level == YARD && yard->mode == TRIALS_BLOODLUST && yard->goal == 10 && yard->bots == 1 &&
                   yard->bot[0].character == SCOUT && yard->bot[0].tier == TRIALS_MEDIUM && yard->opens == 1 && yard->open[0] == 11 &&
                   strcmp(yard->theme, "fixture") == 0,
               "a room in an arena of the pack");
    Test_Check(hard != nullptr && hard->kind == TRIALS_CHALLENGE && hard->reward == TRIALS_REWARD_LIFE && hard->bots == 3 &&
                   hard->bot[0].character == 9 && hard->bot[1].character == 17 && hard->bot[2].character == 7,
               "the Raptor keeps the number of the cartridge");
    Test_Check(boss != nullptr && boss->kind == TRIALS_BOSS && strcmp(boss->boss, "syra") == 0 && boss->level == 9 && boss->finish &&
                   boss->respawns == 3 && boss->tier == TRIALS_MEDIUM && strcmp(boss->step, "gauntlet-won") == 0,
               "the boss finishes the map and a step of the pack");
    Trials_GraphFree(graph);
}

/** One change to the fixture that must be refused, with a word of the reason. */
#define REFUSED(change, word)                                                                                           \
    do {                                                                                                                \
        Com_Json *c = document();                                                                                       \
        TrialsProvider *graph = nullptr;                                                                                \
        char why[192] = "";                                                                                             \
        change;                                                                                                         \
        Test_Check(read(c, &graph, why, sizeof why) == MOTECH_ERR_FORMAT && graph == nullptr, #change);                 \
        Test_Check(strstr(why, word) != nullptr, why);                                                                  \
    } while (0)

/** Each broken copy is refused, and the reason names what is wrong. */
static void faults_are_refused(void) {
    REFUSED(put(c, "schema", "\"monkeywars.trials/2\""), "schema");
    REFUSED(put(c, "id", "\"other\""), "file name");
    REFUSED(Com_JsonErase(c, "lives"), "lives");
    REFUSED(put(c, "author", "\"x\""), "unknown member");
    REFUSED(put(c, "title", "\"A title of twenty five let\""), "title");
    REFUSED(put(c, "lives", "0"), "lives");
    REFUSED(put(c, "lives", "2.5"), "lives");
    REFUSED(put(c, "rooms", "{}"), "rooms");
    REFUSED(put(c, "start", "[\"main-door\"]"), "reach");
    REFUSED(put(c, "start", "[]"), "start");
    REFUSED(put(c, "finish", "[\"nowhere\"]"), "finish");
    REFUSED(put(room(c, "hall"), "music", "\"x\""), "hall: it has a member");
    REFUSED(put(room(c, "silo-boss"), "arena", "\"prey\""), "silo-boss: a champion names its arena");
    REFUSED(put(room(c, "hall"), "bots", "[{\"character\": \"syra\", \"difficulty\": \"easy\"}]"), "nobody has");
    REFUSED(put(room(c, "hall"), "bots", "[{\"character\": \"adon\", \"difficulty\": \"brutal\"}]"), "difficulty");
    REFUSED(put(room(c, "hall"), "bots", "[1, 2, 3, 4, 5, 6, 7]"), "six bots");
    REFUSED(put(room(c, "hall"), "bots", "[]"), "bots");
    REFUSED(put(room(c, "hall"), "arena", "\"nowhere\""), "arena");
    REFUSED(put(room(c, "right-door"), "arena", "\"fixture:torn\""), "arena");
    REFUSED(put(room(c, "hall"), "arena", "\"cathedral\""), "belongs to a boss");
    REFUSED(put(room(c, "right-door"), "mode", "\"frag-tag\""), "Bloodlust alone");
    REFUSED(put(room(c, "hall"), "goal", "101"), "goal");
    REFUSED(put(room(c, "hall"), "goal", "256"), "goal");
    REFUSED(put(room(c, "hall"), "opens", "[\"nowhere\"]"), "opens");
    REFUSED(put(room(c, "hall"), "opens", "[\"cache\", \"silo-boss\", \"main-door\"]"), "next two floors");
    REFUSED(put(room(c, "hard-end"), "opens", "[\"cache\"]"), "beside it");
    REFUSED(put(room(c, "cache"), "kind", "\"match\""), "dead end");
    REFUSED(put(room(c, "cache"), "column", "3"), "spot");
    REFUSED(put(room(c, "cache"), "floor", "49"), "off the map");
    REFUSED(put(room(c, "main-door"), "floor", "7"), "");
    REFUSED(put(room(c, "hall"), "step", "\"nowhere\""), "unlock step");
    REFUSED(put(room(c, "hall"), "step", "\"\""), "unlock step");
    REFUSED(put(room(c, "silo-boss"), "respawns", "0"), "respawns");
    REFUSED(Com_JsonErase(room(c, "silo-boss"), "difficulty"), "difficulty");
    REFUSED(put(room(c, "silo-boss"), "boss", "\"nobody\""), "boss");
    REFUSED(put(room(c, "silo-boss"), "boss", "\"fixture:warden\""), "boss");
}

/** A boss of a pack fights in the arena its source names, which no other room may use. */
static void pack_bosses_count(void) {
    const TrialsBossSource source = {.at = boss_at, .level = boss_level, .mini = boss_mini, .body = boss_body};
    TrialsProvider *graph = nullptr;
    TrialsPage page;
    char why[192] = "";

    TrialsBoss_SetSource(&source);
    Com_Json *value = document();
    put(room(value, "silo-boss"), "boss", "\"fixture:warden\"");
    Test_Check(read(value, &graph, why, sizeof why) == MOTECH_OK, why);
    Test_Check(graph->page(graph->self, 0, 0, nullptr, &page) == MOTECH_OK, "the page of the map");
    const TrialsRoom *boss = TrialsPage_Room(&page, 17);
    Test_Check(boss != nullptr && strcmp(boss->boss, "fixture:warden") == 0 && boss->level == VAULT, "the boss of the pack");
    Trials_GraphFree(graph);
    REFUSED(put(room(c, "right-door"), "arena", "\"fixture:vault\""), "belongs to a boss");
    REFUSED(put(room(c, "silo-boss"), "boss", "\"fixture:nobody\""), "boss");
    REFUSED(put(room(c, "silo-boss"), "boss", "\"fixture:ranger\""), "no story boss");
    REFUSED(put(room(c, "silo-boss"), "kind", "\"mini-boss\""), "no mini-boss");
    Test_Check(TrialsBoss_IsMini("fixture:ranger") && !TrialsBoss_IsMini("syra") && TrialsBoss_Body("fixture:ranger") == SCOUT &&
                   TrialsBoss_Body("syra") == TRIALS_SYRA && TrialsBoss_Body("raptor") == 17 && TrialsBoss_Body("fixture:nobody") == -1,
               "the rank and the body of a boss");

    /* A mini-boss of the pack shares its arena, and a fighter of the pack is a champion in any arena. */
    value = document();
    put(room(value, "silo-boss"), "boss", "\"fixture:ranger\"");
    put(room(value, "silo-boss"), "kind", "\"mini-boss\"");
    Test_Check(read(value, &graph, why, sizeof why) == MOTECH_OK, why);
    Trials_GraphFree(graph);
    TrialsBoss_SetSource(nullptr);
    value = document();
    put(room(value, "silo-boss"), "boss", "\"fixture:scout\"");
    put(room(value, "silo-boss"), "kind", "\"mini-boss\"");
    put(room(value, "silo-boss"), "arena", "\"fixture:yard\"");
    Test_Check(read(value, &graph, why, sizeof why) == MOTECH_OK, why);
    Test_Check(graph->page(graph->self, 0, 0, nullptr, &page) == MOTECH_OK && TrialsPage_Room(&page, 17)->level == YARD &&
                   TrialsBoss_Champion("fixture:scout") == SCOUT,
               "the champion of the pack stands in the yard");
    Test_Check(TrialsBoss_Champion("fixture:hulk") == -1, "a body for bosses alone is no champion");
    Trials_GraphFree(graph);
}

/** The maps of the packs: a bad file is left out, and the good one is found by its key. */
static void packs_are_read(void) {
    Test_Check(Trials_AuthoredOpen() == MOTECH_OK && Trials_AuthoredCount() == 1, "one of the two maps loads");
    Test_Check(Trials_AuthoredOpen() == MOTECH_ERR_EXISTS, "the maps are read once");
    const TrialsProvider *found = Trials_AuthoredFind("fixture:gauntlet");
    Test_Check(found != nullptr && found == Trials_AuthoredAt(0) && Trials_AuthoredAt(1) == nullptr, "the map has its key");
    Test_Check(Trials_AuthoredFind("fixture:broken") == nullptr, "a broken map has none");
    Trials_AuthoredClose();
    Test_Check(Trials_AuthoredCount() == 0, "a close drops the maps");
}

int main(void) {
    fixture_loads();
    faults_are_refused();
    pack_bosses_count();
    packs_are_read();
    return 0;
}
