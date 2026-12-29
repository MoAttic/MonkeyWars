/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of a boss file: three whole bosses read in game units, and every rule that a file can break is named. */
#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "test_check.h"
#include "trials/boss_spec.h"

static const char warden[] = {
#embed "fixtures/data/fixture/bosses/warden.json"
    , '\0'};
static const char skyship[] = {
#embed "fixtures/data/fixture/bosses/skyship.json"
    , '\0'};
static const char ranger[] = {
#embed "fixtures/data/fixture/bosses/ranger.json"
    , '\0'};

/**
 * Compares two numbers of a spec.
 * @param a One.
 * @param b The other.
 * @return True when they are equal but for rounding.
 */
static bool near(float a, float b) {
    return fabsf(a - b) < 0.01f;
}

/**
 * Reads a boss that has to be whole.
 * @param name Its name.
 * @param text Its file.
 * @return The boss, which the caller frees.
 */
static BossSpec *whole(const char *name, const char *text) {
    char why[256] = "";
    BossSpec *spec = nullptr;
    const int status = BossSpec_Read(name, text, strlen(text), &spec, why, sizeof why);
    Test_Check(status == MOTECH_OK && spec != nullptr, why[0] ? why : name);
    return spec;
}

/**
 * Places of the arena take 50 units a metre and places of the body 100.
 * @param spec The boss.
 */
static void names_and_places(const BossSpec *spec) {
    Test_Check(spec->rank == BOSS_STORY, "a story boss");
    Test_Check(strcmp(spec->pack, "fixture") == 0 && strcmp(spec->id, "warden") == 0 &&
                   strcmp(spec->title, "THE WARDEN") == 0 && strcmp(spec->body, "fixture:scout") == 0 &&
                   strcmp(spec->arena, "fixture:yard") == 0,
               "the names");
    Test_Check(near(spec->start.position[2], -200.0f) && near(spec->start.yaw, 3.14159f) && near(spec->radius, 100.0f) &&
                   near(spec->height, 200.0f) && near(spec->hero.position[2], 200.0f),
               "the places in units");
    Test_Check(spec->tour != nullptr && near(LevelTour_Seconds(spec->tour), 5.0f), "the pan");
}

/**
 * The left of a pack is the right of the game.
 * @param spec The boss.
 */
static void parts_and_phases(const BossSpec *spec) {
    Test_Check(spec->weak_count == 2 && near(spec->weak[0].at[1], 160.0f) && near(spec->weak[0].health, 40.0f) &&
                   spec->weak[0].mends && spec->weak[1].health == 0.0f,
               "the weak points");
    const BossAttack *shot = &spec->attack[0], *burst = &spec->attack[1];
    Test_Check(spec->attack_count == 2 && shot->kind == BOSS_SHOT && shot->weapon == 10 && near(shot->from[0], 40.0f) &&
                   strcmp(shot->cue, "attack") == 0,
               "the shot");
    Test_Check(burst->kind == BOSS_BURST && !burst->on_target && near(burst->radius, 250.0f), "the burst");
}

/**
 * The phases of the warden.
 * @param spec The boss.
 */
static void phases_read(const BossSpec *spec) {
    Test_Check(spec->phase_count == 2 && near(spec->phase[0].until_health, 0.5f) && spec->phase[0].weak == 1U &&
                   spec->phase[1].weak == 3U && spec->phase[1].attacks == 3U && spec->phase[1].move.kind == BOSS_LEAP &&
                   near(spec->phase[1].move.speed, 600.0f),
               "the phases");
}

/**
 * The three whole bosses read.
 */
static void whole_files_read(void) {
    BossSpec *spec = whole("fixture:warden", warden);
    names_and_places(spec);
    parts_and_phases(spec);
    phases_read(spec);
    BossSpec_Free(spec);

    spec = whole("fixture:skyship", skyship);
    Test_Check(spec->phase[0].until_broken == 3U && spec->phase[0].move.kind == BOSS_PATH && spec->phase[0].move.marks == 4,
               "a phase that waits for broken parts");
    BossSpec_Free(spec);

    spec = whole("fixture:ranger", ranger);
    Test_Check(spec->phase[0].move.kind == BOSS_HUNT && spec->phase[0].attacks == 0 &&
                   spec->phase[1].move.kind == BOSS_TELEPORT,
               "a hunt and a teleport");
    Test_Check(spec->rank == BOSS_MINI && spec->tour == nullptr, "a mini-boss goes without a pan");
    BossSpec_Free(spec);
    BossSpec_Free(nullptr);
}

/** One change to the file of the warden, and a part of the reason it is refused with. */
typedef struct Fault {
    const char *find, *put, *why;
} Fault;

/**
 * Finds the one weapon of a pack, as the row of the pack weapons does.
 * @param name The name.
 * @return Its number, past those of the cartridge, or -1.
 */
static int pack_weapon(const char *name) {
    return strcmp(name, "fixture:blaster") == 0 ? COM_MATCH_WEAPONS + 42 : -1;
}

/** Each broken rule is refused and names its member. */
static void faults_are_named(void) {
    static const Fault faults[] = {
        {"monkeywars.boss/1", "monkeywars.boss/2", "schema"},
        {"\"id\": \"warden\"", "\"id\": \"other\"", "id"},
        {"\"rank\": \"story\"", "\"rank\": \"huge\"", "rank: it is neither"},
        {"  \"rank\": \"story\",\n", "", "rank: it is missing"},
        {"\"title\": \"THE WARDEN\",", "", "title: it is missing"},
        {"\"title\"", "\"mood\": 1, \"title\"", "does not belong"},
        {"fixture:scout", "scout", "body"},
        {"\"health\": 400", "\"health\": 0", "health"},
        {"\"health\": 400", "\"health\": \"400\"", "health"},
        {"\"radius\": 1, \"height\"", "\"radius\": 0, \"height\"", "hull.radius"},
        {"[0, 0, -4], \"yaw\": 180},\n  \"intro\"", "[0, 0], \"yaw\": 180},\n  \"intro\"", "start.position"},
        {"\"hero\": {", "\"hero\": {\"model\": \"tal-set\", ", "intro.hero"},
        {"\"loop\": false", "\"loop\": true", "intro.tour"},
        {"motech.camera-tour/1", "motech.camera-tour/9", "intro.tour"},
        {"\"stun\": 4", "\"stun\": 0", "weak_points[0].mends"},
        {"\"id\": \"back\"", "\"id\": \"eye\"", "share an id"},
        {"\"kind\": \"shot\"", "\"kind\": \"beam\"", "attacks[0].kind"},
        {"Grenade Launcher", "Spoon", "attacks[0].weapon"},
        {"Grenade Launcher", "fixture:blaster", "attacks[0].weapon"},
        {"\"at\": \"self\"", "\"at\": \"moon\"", "attacks[1].at"},
        {"\"count\": 3", "\"count\": 2.5", "attacks[0].count"},
        {"\"weak_points\": [\"eye\"]", "\"weak_points\": [\"toe\"]", "phases[0].weak_points"},
        {"\"weak_points\": [\"eye\"]", "\"weak_points\": [\"eye\", \"eye\"]", "phases[0].weak_points"},
        {"\"weak_points\": [\"eye\"]", "\"weak_points\": []", "phases[0].body"},
        {"{\"health\": 0.5}", "{\"broken\": [\"eye\"]}", "phases[0].until"},
        {"\"until\": {\"health\": 0.5}, ", "", "phases[0].until"},
        {"\"kind\": \"leap\"", "\"kind\": \"swim\"", "phases[1].kind"},
        {"\"speed\": 12, ", "", "phases[1].speed"},
    };
    Com_MatchWeaponsSet(pack_weapon, nullptr);
    Test_Check(Com_MatchWeaponFind("fixture:blaster") >= COM_MATCH_WEAPONS, "a match knows the weapon of the pack");
    for (size_t i = 0; i < sizeof faults / sizeof faults[0]; i++) {
        char text[sizeof warden + 64], why[256] = "";
        const char *at = strstr(warden, faults[i].find);
        Test_Check(at != nullptr, faults[i].find);
        Test_Check(Com_Format(text, sizeof text, "%.*s%s%s", (int)(at - warden), warden, faults[i].put,
                              at + strlen(faults[i].find)),
                   "the changed file fits");
        BossSpec *spec = nullptr;
        const int status = BossSpec_Read("fixture:warden", text, strlen(text), &spec, why, sizeof why);
        if (status != MOTECH_ERR_FORMAT || spec != nullptr || strstr(why, faults[i].why) == nullptr) {
            (void)fprintf(stderr, "case %zu: status %d, \"%s\" has no \"%s\"\n", i, status, why, faults[i].why);
        }
        Test_Check(status == MOTECH_ERR_FORMAT && spec == nullptr && strstr(why, faults[i].why) != nullptr,
                   "a broken rule is refused by name");
    }
    Com_MatchWeaponsSet(nullptr, nullptr);
}

/** A story boss needs its pan, and a mini-boss that brings one keeps it. */
static void ranks_and_pans(void) {
    static const char mini[] = "\"rank\": \"mini\"", story[] = "\"rank\": \"story\"";
    char text[sizeof warden + 64], why[256] = "";
    BossSpec *spec = nullptr;
    const char *at = strstr(ranger, mini);
    Test_Check(at != nullptr, "the mini-boss names its rank");
    Test_Check(Com_Format(text, sizeof text, "%.*s%s%s", (int)(at - ranger), ranger, story, at + strlen(mini)),
               "the changed file fits");
    Test_Check(BossSpec_Read("fixture:ranger", text, strlen(text), &spec, why, sizeof why) == MOTECH_ERR_FORMAT && !spec &&
                   strstr(why, "intro: it is missing") != nullptr,
               "a story boss without a pan is refused");
    at = strstr(warden, story);
    Test_Check(at != nullptr, "the story boss names its rank");
    Test_Check(Com_Format(text, sizeof text, "%.*s%s%s", (int)(at - warden), warden, mini, at + strlen(story)),
               "the changed file fits");
    spec = whole("fixture:warden", text);
    Test_Check(spec->rank == BOSS_MINI && spec->tour != nullptr, "a mini-boss with a pan");
    BossSpec_Free(spec);
}

/** A name has two ids, and a text has to be JSON. */
static void names_and_texts(void) {
    static const char *const names[] = {"warden", ":warden", "fixture:", "fixture:../up", "a:b:c"};
    char why[256] = "";
    BossSpec *spec = nullptr;
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        Test_Check(BossSpec_Read(names[i], warden, strlen(warden), &spec, why, sizeof why) == MOTECH_ERR_INVALID && !spec,
                   "a name of another form is refused");
    }
    Test_Check(BossSpec_Read("fixture:warden", "{", 1, &spec, why, sizeof why) == MOTECH_ERR_FORMAT && !spec &&
                   strstr(why, "JSON") != nullptr,
               "a torn text is refused");
    Test_Check(BossSpec_Read("fixture:warden", "[]", 2, &spec, why, sizeof why) == MOTECH_ERR_FORMAT && !spec,
               "a list is no boss");
}

/**
 * Runs the tests of the reader.
 * @return 0. A failed check ends the program with its reason.
 */
int main(void) {
    whole_files_read();
    faults_are_named();
    ranks_and_pans();
    names_and_texts();
    return 0;
}
