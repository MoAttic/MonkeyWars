/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the pack cue tables: the refusals, the numbers and the pick rules.
 */
#include <stdio.h>
#include <string.h>

#include "audio/s_events.h"
#include "check.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

#define YARD "{\"kind\":\"level\",\"id\":\"yard\"}"
#define ROW(cue, pick, path)                                                                                          \
    "{\"owner\":" YARD ",\"cue\":\"" cue "\",\"pick\":\"" pick "\",\"path\":\"" path "\",\"gain\":1,\"falloff\":0,"     \
    "\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0}"
#define TABLE(missing, rows)                                                                                          \
    "{\"schema\":\"motech.cues/1\",\"pack\":\"fixture\",\"owners\":[{\"owner\":" YARD ",\"missing\":[" missing "]}],"   \
    "\"cues\":[" rows "]}"
/* every level cue but pickup and lift */
#define REST "\"ambient\",\"water\",\"door\",\"portal\",\"hazard\""

static const char good[] = TABLE(REST, ROW("pickup", "cycle", "audio/fixture/a.wav") ","
                                       ROW("lift", "random", "audio/fixture/b.wav") ","
                                       ROW("pickup", "cycle", "audio/fixture/c.wav"));

static const S_PackOwner owners[] = {{S_OWNER_LEVEL, "yard", false}};
static const S_PackSource fixture = {.id = "fixture", .owners = owners, .owner_count = 1};

/** Holds every WAV but the one user names. */
static bool has(void *user, const char *path)
{
    return !user || strcmp(path, user) != 0;
}

/** @return True when the table is refused and the reason holds the word. */
static bool refused(const char *json, const S_PackSource *pack, const char *word)
{
    char why[320];
    int fault = 0;
    return S_PackCuesCheck(json, strlen(json), pack, has, "audio/fixture/gone.wav", why, sizeof why, &fault) ==
               MOTECH_ERR_FORMAT &&
           strstr(why, "data/fixture/cues.json") && strstr(why, word);
}

/** Serves the good table. */
static int read_good(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    static char table[sizeof good];
    (void)host;
    CHECK(strcmp(path, "data/fixture/cues.json") == 0);
    memcpy(table, good, sizeof good);
    *data = table;
    *size = sizeof good - 1;
    return MOTECH_OK;
}

/** Takes the static table back. */
static void keep(const MoTechHost *host, void *data)
{
    (void)host;
    (void)data;
}

static int errors; /* the error lines the event layer logged */

/** Counts an error line. */
static void count_error(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)message;
    errors += level == MOTECH_LOG_ERROR;
}

/** A weapon owns cues of its own list, each of which the table answers for. */
static void check_weapon_owner(void)
{
#define GUN "{\"kind\":\"weapon\",\"id\":\"zapper\"}"
#define GUN_TABLE(missing, cue)                                                                                        \
    "{\"schema\":\"motech.cues/1\",\"pack\":\"fixture\",\"owners\":[{\"owner\":" GUN ",\"missing\":[" missing "]}],"   \
    "\"cues\":[{\"owner\":" GUN ",\"cue\":\"" cue "\",\"pick\":\"random\",\"path\":\"audio/fixture/a.wav\",\"gain\":1,"   \
    "\"falloff\":0,\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0}]}"
#define SILENT "\"raise\",\"lower\",\"alt_fire\",\"reload\",\"empty\",\"charge\",\"spin_up\",\"flight\",\"impact\",\"explode\""
    static const char armed[] = GUN_TABLE(SILENT ",\"pickup\"", "fire"), lacking[] = GUN_TABLE(SILENT, "fire"),
                      strange[] = GUN_TABLE(SILENT ",\"pickup\"", "door");
#undef GUN
#undef GUN_TABLE
#undef SILENT
    static const S_PackOwner guns[] = {{S_OWNER_WEAPON, "zapper", false}};
    static const S_PackSource pack = {.id = "fixture", .owners = guns, .owner_count = 1};
    char why[320];
    int fault = 0;
    CHECK(S_PackCuesCheck(armed, strlen(armed), &pack, has, nullptr, why, sizeof why, &fault) == MOTECH_OK);
    CHECK(refused(lacking, &pack, "pickup") && refused(strange, &pack, "names no cue"));
    CHECK(S_PackCueNamed(S_OWNER_WEAPON, "spin_up") && !S_PackCueNamed(S_OWNER_WEAPON, "footstep") &&
          !S_PackCueNamed(S_OWNER_LEVEL, "fire"));
}

/** Checks that a faulty table is refused with its file and the reason. */
static void check_refusals(void)
{
    char why[320];
    int fault = 0;
    CHECK(S_PackCuesCheck(good, strlen(good), &fixture, has, nullptr, why, sizeof why, &fault) == MOTECH_OK && fault == -1);
    CHECK(S_PackCuesCheck(good, strlen(good), &fixture, nullptr, nullptr, why, sizeof why, &fault) == MOTECH_ERR_INVALID);
    CHECK(refused("[]", &fixture, "motech.cues/1"));
    CHECK(refused(TABLE(REST ",\"lift\"", ""), &fixture, "cue pickup is in neither"));
    CHECK(refused(TABLE(REST ",\"lift\",\"pickup\"", ROW("lift", "random", "audio/fixture/a.wav")), &fixture,
                  "cue lift is in cues and in missing"));
    CHECK(refused(TABLE(REST ",\"jump\"", ""), &fixture, "owner yard"));
    CHECK(refused(TABLE(REST, ROW("lift", "random", "audio/fixture/gone.wav")), &fixture, "is not there"));
    CHECK(refused(TABLE(REST, ROW("lift", "random", "audio/other/a.wav")), &fixture, "outside audio/fixture/"));
    CHECK(refused(TABLE(REST, ROW("lift", "random", "audio/fixture/../a.wav")), &fixture, "outside"));
    CHECK(refused(TABLE(REST, ROW("lift", "first", "audio/fixture/a.wav")), &fixture, "pick"));
    CHECK(refused(TABLE(REST, ROW("lift", "random", "audio/fixture/a.wav") ","
                              ROW("lift", "cycle", "audio/fixture/b.wav")),
                  &fixture, "two pick rules"));
    static const S_PackOwner two[] = {{S_OWNER_LEVEL, "yard", false}, {S_OWNER_CHARACTER, "scout", false}};
    const S_PackSource more = {.id = "fixture", .owners = two, .owner_count = 2};
    CHECK(refused(good, &more, "owner scout has no entry"));
    const S_PackSource none = {.id = "fixture"};
    CHECK(refused(good, &none, "does not hold"));
}

/** Checks that a refusal names the one owner it is about, and that the table is read over that owner once it is hidden. */
static void check_faults(void)
{
    char why[320];
    int fault = 0;
    S_PackOwner two[] = {{S_OWNER_LEVEL, "yard", false}, {S_OWNER_CHARACTER, "scout", false}};
    const S_PackSource pack = {.id = "fixture", .owners = two, .owner_count = 2};
    static const char lost[] = TABLE(REST ",\"pickup\"", ROW("lift", "random", "audio/fixture/gone.wav"));
    static char gone[] = "audio/fixture/gone.wav";
    CHECK(S_PackCuesCheck("[]", 2, &pack, has, nullptr, why, sizeof why, &fault) == MOTECH_ERR_FORMAT && fault == -1);
    CHECK(S_PackCuesCheck(lost, strlen(lost), &pack, has, gone, why, sizeof why, &fault) == MOTECH_ERR_FORMAT &&
          fault == 0 && strstr(why, "is not there"));
    two[0].hidden = true;
    CHECK(S_PackCuesCheck(lost, strlen(lost), &pack, has, gone, why, sizeof why, &fault) == MOTECH_ERR_FORMAT &&
          fault == 1 && strstr(why, "owner scout has no entry"));
    two[1].hidden = true;
    CHECK(S_PackCuesCheck(lost, strlen(lost), &pack, has, gone, why, sizeof why, &fault) == MOTECH_OK && fault == -1);
    S_PackTable table = {0};
    CHECK(S_PackCuesAdd(lost, strlen(lost), &pack, nullptr, nullptr, &table, why, sizeof why) == MOTECH_OK &&
          table.count == 0);
    S_PackCuesFree(&table);
}

/** Checks that each look of a pickup is an owner with three cues, whose dot no other id holds. */
static void check_pickups(void)
{
#define SOLO "{\"kind\":\"pickup\",\"id\":\"health_25.singleplayer\"}"
#define SOLO_TABLE(missing)                                                                                            \
    "{\"schema\":\"motech.cues/1\",\"pack\":\"fixture\",\"owners\":[{\"owner\":" SOLO ",\"missing\":[" missing "]}],\"cues\":[]}"
    static const S_PackOwner looks[] = {{S_OWNER_PICKUP, "health_25.singleplayer", false}};
    const S_PackSource pack = {.id = "fixture", .owners = looks, .owner_count = 1};
    char why[320];
    int fault = 0;
    static const char silent[] = SOLO_TABLE("\"pickup\",\"announce\",\"respawn\"");
    CHECK(S_PackCuesCheck(silent, strlen(silent), &pack, has, nullptr, why, sizeof why, &fault) == MOTECH_OK);
    CHECK(refused(SOLO_TABLE("\"pickup\",\"announce\""), &pack, "cue respawn is in neither"));
    CHECK(refused(SOLO_TABLE("\"pickup\",\"announce\",\"door\""), &pack, "is no cue"));
    CHECK(S_PackCueNamed(S_OWNER_PICKUP, "respawn") && !S_PackCueNamed(S_OWNER_LEVEL, "respawn"));
}

/** A character answers for its ten cues, and for a quip or an enemy_spot only when its entry says how often. */
static void check_quip(void)
{
#define SCOUT "{\"kind\":\"character\",\"id\":\"scout\"}"
#define SILENT "\"footstep\",\"jump\",\"land\",\"swim\",\"splash\",\"pain\",\"death\",\"gib\",\"select\",\"attack\""
#define SAID(cue, path)                                                                                                \
    "{\"owner\":" SCOUT ",\"cue\":\"" cue "\",\"pick\":\"random\",\"path\":\"" path "\",\"gain\":1,\"falloff\":0,"            \
    "\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0}"
#define LINE SAID("quip", "audio/fixture/a.wav")
#define SIGHT SAID("enemy_spot", "audio/fixture/b.wav") "," SAID("enemy_spot", "audio/fixture/c.wav")
#define OFTEN ",\"quip\":{\"chance\":0.25,\"cooldown\":12}"
#define SPEECH(missing, quip, rows)                                                                                    \
    "{\"schema\":\"motech.cues/1\",\"pack\":\"fixture\",\"owners\":[{\"owner\":" SCOUT ",\"missing\":[" missing "]" quip        \
    "}],\"cues\":[" rows "]}"
    static const S_PackOwner scouts[] = {{S_OWNER_CHARACTER, "scout", false}};
    const S_PackSource pack = {.id = "fixture", .owners = scouts, .owner_count = 1};
    static const char speaks[] = SPEECH(SILENT, OFTEN, LINE), spots[] = SPEECH(SILENT, OFTEN, SIGHT),
                      quiet[] = SPEECH(SILENT, "", "");
    char why[320];
    S_PackTable table = {0};
    CHECK(S_PackCuesAdd(speaks, strlen(speaks), &pack, nullptr, nullptr, &table, why, sizeof why) == MOTECH_OK);
    CHECK(table.count == 1 && table.rows[0].quip.chance == 0.25f && table.rows[0].quip.cooldown == 12.0f);
    S_PackCuesFree(&table);
    CHECK(S_PackCuesAdd(spots, strlen(spots), &pack, nullptr, nullptr, &table, why, sizeof why) == MOTECH_OK);
    CHECK(table.count == 2 && strcmp(table.rows[1].name, "enemy_spot") == 0 && table.rows[1].quip.cooldown == 12.0f);
    S_PackCuesFree(&table);
    CHECK(S_PackCuesAdd(quiet, strlen(quiet), &pack, nullptr, nullptr, &table, why, sizeof why) == MOTECH_OK);
    S_PackCuesFree(&table);
    CHECK(refused(SPEECH(SILENT, "", SIGHT), &pack, "has rows and no chance"));
    CHECK(refused(SPEECH(SILENT ",\"enemy_spot\"", "", ""), &pack, "is no cue"));
    CHECK(refused(SPEECH(SILENT, "", LINE), &pack, "has rows and no chance"));
    CHECK(refused(SPEECH(SILENT, ",\"quip\":{\"chance\":1,\"cooldown\":1}", ""), &pack, "and no rows"));
    CHECK(refused(SPEECH(SILENT ",\"quip\"", "", ""), &pack, "is no cue"));
    CHECK(refused(SPEECH(SILENT ",\"idle\"", "", ""), &pack, "is no cue"));
    CHECK(refused(SPEECH(SILENT, ",\"quip\":{\"chance\":0,\"cooldown\":1}", LINE), &pack, "quip needs a chance"));
    CHECK(refused(SPEECH(SILENT, ",\"quip\":{\"chance\":2,\"cooldown\":1}", LINE), &pack, "quip needs a chance"));
    CHECK(refused(SPEECH(SILENT, ",\"quip\":{\"chance\":1}", LINE), &pack, "quip needs a chance"));
    CHECK(refused(SPEECH(SILENT, ",\"quip\":{\"chance\":1,\"cooldown\":1,\"who\":1}", LINE), &pack, "quip needs a chance"));
    CHECK(S_PackCueNamed(S_OWNER_CHARACTER, "attack") && !S_PackCueNamed(S_OWNER_CHARACTER, "shoot"));
#undef LINE
}

/** The table that serve_sight gives: a scout with two lines at the sight of an enemy and no quip. */
static const char sight[] = SPEECH(SILENT, OFTEN, SIGHT);

/** Serves the table of the scout. */
static int serve_sight(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    static char table[sizeof sight];
    (void)host;
    CHECK(strcmp(path, "data/fixture/cues.json") == 0);
    memcpy(table, sight, sizeof sight);
    *data = table;
    *size = sizeof sight - 1;
    return MOTECH_OK;
}

/** The lines at the sight of an enemy play by their name, each at some time, and the quip of the same fighter stays unknown. */
static void check_enemy_spot(void)
{
    static const S_PackOwner scouts[] = {{S_OWNER_CHARACTER, "scout", false}};
    const S_PackSource pack = {.id = "fixture", .owners = scouts, .owner_count = 1};
    static const MoTechHost host = {.log = count_error, .pack_read = serve_sight, .pack_free = keep};
    const int before = errors;
    S_EventsPacks(&pack, 1);
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    S_PackQuip quip = {0};
    CHECK(S_PackQuipOf("fixture", "scout", "enemy_spot", &quip) && quip.chance == 0.25f && quip.cooldown == 12.0f);
    CHECK(!S_PackQuipOf("fixture", "scout", "quip", &quip));
    bool heard[2] = {false, false};
    for (int i = 0; i < 64; i++) {
        const uint32_t line = S_PackCue("fixture", S_OWNER_CHARACTER, "scout", "enemy_spot");
        CHECK(line == S_CUE_PACK_FIRST || line == S_CUE_PACK_FIRST + 1);
        heard[line - S_CUE_PACK_FIRST] = true;
    }
    CHECK(heard[0] && heard[1] && errors == before);
    S_EventsPacks(nullptr, 0);
    S_EventsDetach();
}

/** @return 0 when every check passes. */
int main(void)
{
    check_refusals();
    check_weapon_owner();
    check_faults();
    check_pickups();
    check_quip();
    check_enemy_spot();

    /* a second table goes on with the numbers of the first */
    S_PackTable table = {0};
    char why[320];
    for (int i = 0; i < 2; i++)
        CHECK(S_PackCuesAdd(good, strlen(good), &fixture, nullptr, nullptr, &table, why, sizeof why) == MOTECH_OK);
    CHECK(table.count == 6 && table.rows[0].cue.id == S_CUE_PACK_FIRST && table.rows[5].cue.id == S_CUE_PACK_FIRST + 5);
    S_PackCuesFree(&table);

    static const MoTechHost host = {.log = count_error, .pack_read = read_good, .pack_free = keep};
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    S_EventsPacks(&fixture, 1);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "lift") == 0); /* no host yet */
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "lift") == S_CUE_PACK_FIRST + 1);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "pickup") == S_CUE_PACK_FIRST);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "pickup") == S_CUE_PACK_FIRST + 2);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "pickup") == S_CUE_PACK_FIRST);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "door") == 0 && errors == 0);
    CHECK(S_PackCue("fixture", S_OWNER_CHARACTER, "scout", "jump") == 0 && errors == 1);
    S_PackQuip quip;
    CHECK(!S_PackQuipOf("fixture", "yard", "quip", &quip) && !S_PackQuipOf(nullptr, "yard", "quip", &quip));
    /* the row is found and the closed mixer refuses it, a number past the rows is an error */
    CHECK(S_EventPlay(S_CUE_PACK_FIRST, &flat, nullptr) == MOTECH_ERR_CONTRACT);
    CHECK(S_EventPlay(S_CUE_PACK_FIRST + 3, &flat, nullptr) == MOTECH_ERR_NOT_FOUND);
    /* the packs outlive a close of the audio */
    S_EventsDetach();
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "lift") == S_CUE_PACK_FIRST + 1);
    S_EventsPacks(nullptr, 0);
    CHECK(S_PackCue("fixture", S_OWNER_LEVEL, "yard", "lift") == 0);
    S_EventsDetach();
    return 0;
}
