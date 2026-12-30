/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The achievement contract over a file in memory: a data file is taken whole or not at all, a counter unlocks what it reaches, the
 * profile is written before any sink hears of it, and what a missing game left in the profile stays. */
#include <stdlib.h>
#include <string.h>

#include "motech/achievement.h"
#include "test_check.h"

#define PROFILE "user/achievements/player-MO.json"

/* ---- one file in memory -------------------------------------------------------------------------------------------- */

static char s_file[65536];
static size_t s_size;
static int s_writes, s_refuse;

/**
 * Tells what a path in memory is.
 * @param self Unused.
 * @param path The path.
 * @return The kind.
 */
static MoTechFsKind fs_kind(void *self, const char *path) {
    (void)self;
    return strcmp(path, "user") == 0 ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}

/**
 * Reads the file in memory.
 * @param self Unused.
 * @param path The path.
 * @param max The most bytes.
 * @param data Receives the bytes.
 * @param size Receives how many.
 * @return MOTECH_OK or a refusal.
 */
static int fs_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    Test_Check(strcmp(path, PROFILE) == 0 && s_size <= max, "a profile reads its own file");
    if (s_size == 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    char *copy = malloc(s_size + 1);
    Test_Check(copy != nullptr, "the test has memory");
    memcpy(copy, s_file, s_size);
    copy[s_size] = '\0';
    *data = copy;
    *size = s_size;
    return MOTECH_OK;
}

/**
 * Writes the file in memory.
 * @param self Unused.
 * @param path The path.
 * @param data The bytes.
 * @param size How many.
 * @return MOTECH_OK or a refusal.
 */
static int fs_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    Test_Check(strcmp(path, PROFILE) == 0 && size < sizeof s_file, "a profile writes its own file");
    if (s_refuse != 0) {
        return MOTECH_ERR_IO;
    }
    memcpy(s_file, data, size);
    s_size = size;
    s_writes++;
    return MOTECH_OK;
}

/**
 * Makes a folder in memory.
 * @param self Unused.
 * @param path The path.
 * @return MOTECH_OK.
 */
static int fs_mkdir(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}

static const MoTechFs k_fs = {.kind = fs_kind, .read = fs_read, .write = fs_write, .mkdir = fs_mkdir};

/**
 * Opens the profile of the test.
 * @return The profile.
 */
static MoTechAchievements *open_profile(void) {
    MoTechAchievements *all = nullptr;
    Test_Check(motech_achievements_open(&k_fs, PROFILE, &all) == MOTECH_OK && all != nullptr, "a profile opens");
    return all;
}

/* ---- the data files -------------------------------------------------------------------------------------------------- */

static const char k_arcade[] =
    "{\"game\": \"arcade\", \"achievements\": ["
    "{\"id\": \"arcade.first_win\", \"name\": \"INSERT COIN\", \"goal\": \"WIN A MATCH\", \"badge\": \"badges/first.png\","
    " \"metal\": \"bronze\", \"counter\": \"match.wins\", \"target\": 1},"
    "{\"id\": \"arcade.ten_wins\", \"name\": \"TEN\", \"goal\": \"WIN 10 MATCHES\", \"metal\": \"gold\","
    " \"counter\": \"match.wins\", \"target\": 10}]}";
static const char k_tower[] = "{\"game\": \"tower\", \"achievements\": [{\"id\": \"tower.deep\", \"name\": \"DEEP DIVER\","
                              " \"goal\": \"REACH FLOOR 10\", \"metal\": \"steel\", \"counter\": \"trials.floor\", \"target\": 10}]}";

/**
 * Loads a data file.
 * @param all The profile.
 * @param game The game.
 * @param text The file.
 * @return The status of the load.
 */
static int load(MoTechAchievements *all, const char *game, const char *text) {
    return motech_achievement_load(all, game, text, strlen(text));
}

/**
 * Tells whether an achievement is unlocked.
 * @param all The profile.
 * @param index Its place.
 * @return True when it is.
 */
static bool unlocked(const MoTechAchievements *all, size_t index) {
    MoTechAchievementState state;
    return motech_achievement_at(all, index, nullptr, &state) && state.unlocked;
}

/** A file is refused whole for another game, an id that is held and a member that is missing or wrong. */
static void data_files(void) {
    static const struct {
        const char *text;
        int status;
    } bad[] = {
        {"{", MOTECH_ERR_FORMAT},
        {"{\"game\": \"arcade\"}", MOTECH_ERR_FORMAT},
        {"{\"game\": \"other\", \"achievements\": []}", MOTECH_ERR_CONTRACT},
        {"{\"game\": \"arcade\", \"achievements\": [{\"id\": \"other.win\", \"name\": \"A\", \"goal\": \"B\", \"metal\": \"gold\","
         " \"counter\": \"c\", \"target\": 1}]}", MOTECH_ERR_CONTRACT},
        {"{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.\", \"name\": \"A\", \"goal\": \"B\", \"metal\": \"gold\","
         " \"counter\": \"c\", \"target\": 1}]}", MOTECH_ERR_CONTRACT},
        {"{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.a\", \"goal\": \"B\", \"metal\": \"gold\", \"counter\": \"c\","
         " \"target\": 1}]}", MOTECH_ERR_FORMAT},
        {"{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.a\", \"name\": \"A\", \"goal\": \"B\", \"metal\": \"tin\","
         " \"counter\": \"c\", \"target\": 1}]}", MOTECH_ERR_FORMAT},
        {"{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.a\", \"name\": \"A\", \"goal\": \"B\", \"metal\": \"gold\","
         " \"counter\": \"c\", \"target\": 0}]}", MOTECH_ERR_FORMAT},
    };
    MoTechAchievements *all = open_profile();
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Test_Check(load(all, "arcade", bad[i].text) == bad[i].status && motech_achievement_total(all) == 0, "a bad file is refused whole");
    }
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_OK && motech_achievement_total(all) == 2, "a good file is taken");
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_ERR_EXISTS && motech_achievement_total(all) == 2, "an id is held once");
    MoTechAchievement first, second;
    Test_Check(motech_achievement_at(all, 0, &first, nullptr) && motech_achievement_at(all, 1, &second, nullptr) &&
                   !motech_achievement_at(all, 2, &first, nullptr),
               "the list ends");
    Test_Check(strcmp(first.badge, "badges/first.png") == 0 && second.badge == nullptr && second.model == nullptr && second.target == 10,
               "a badge and a model may be left out");
    motech_achievements_close(all);
}

/** A counter keeps its highest value, unlocks once and gives one notice. */
static void counters(void) {
    MoTechAchievementState state;
    size_t index = 9;
    s_size = 0;
    s_writes = 0;
    MoTechAchievements *all = open_profile();
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_OK && s_writes == 0, "a data file alone writes nothing");
    Test_Check(motech_achievement_count(all, "arcade", "match.wins", 1) == MOTECH_OK && unlocked(all, 0) && !unlocked(all, 1),
               "one win unlocks the first");
    Test_Check(s_writes == 1 && motech_achievement_take_notice(all, &index) && index == 0 && !motech_achievement_take_notice(all, &index),
               "it is written and told once");
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 7) == MOTECH_OK &&
                   motech_achievement_report(all, "arcade", "match.wins", 3) == MOTECH_OK &&
                   motech_achievement_counter(all, "arcade", "match.wins") == 7,
               "a lower value changes nothing");
    Test_Check(motech_achievement_at(all, 1, nullptr, &state) && state.value == 7 && !state.unlocked && state.when == 0,
               "the second shows how far it is");
    Test_Check(motech_achievement_count(all, "tower", "match.wins", 5) == MOTECH_OK && !unlocked(all, 1),
               "the same counter of another game counts apart");
    Test_Check(motech_achievement_count(all, "arcade", "match.wins", UINT32_MAX) == MOTECH_OK && unlocked(all, 1) &&
                   motech_achievement_at(all, 1, nullptr, &state) && state.value == 10 && state.when > 0,
               "a count stops at its end");
    Test_Check(motech_achievement_report(all, "", "c", 1) == MOTECH_ERR_INVALID &&
                   motech_achievement_report(all, "arcade", nullptr, 1) == MOTECH_ERR_INVALID &&
                   motech_achievement_report(nullptr, "arcade", "c", 1) == MOTECH_ERR_INVALID,
               "a report names a game and a counter");
    motech_achievements_close(all);
}

/** What a player had is there after a start, also for a game that comes later and with no notice for it. */
static void offline_profile(void) {
    size_t index = 0;
    MoTechAchievementState state;
    s_size = 0;
    MoTechAchievements *all = open_profile();
    Test_Check(motech_achievement_report(all, "tower", "trials.floor", 12) == MOTECH_OK, "a counter needs no data file");
    motech_achievements_close(all);

    all = open_profile();
    Test_Check(load(all, "tower", k_tower) == MOTECH_OK && unlocked(all, 0) && !motech_achievement_take_notice(all, &index),
               "a file that comes later finds the counter and tells nobody");
    motech_achievements_close(all);

    all = open_profile();
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_OK && motech_achievement_adopt(all, "arcade", "match.wins", 1) == MOTECH_OK &&
                   unlocked(all, 0) && !motech_achievement_take_notice(all, &index) &&
                   motech_achievement_at(all, 0, nullptr, &state) && state.when == 0,
               "what a player brings along is taken over in silence and with no time");
    motech_achievements_close(all);
    s_file[s_size] = '\0';
    Test_Check(strstr(s_file, "tower.deep") != nullptr && strstr(s_file, "arcade.first_win") != nullptr,
               "the unlock of a game that is gone stays in the file");

    memcpy(s_file, "{\"schema\": 1}", 14);
    s_size = 13;
    s_writes = 0;
    Test_Check(motech_achievements_open(&k_fs, PROFILE, &all) == MOTECH_ERR_FORMAT && all == nullptr && s_writes == 0,
               "a file that is no profile stays as it is");
    s_size = 0;
}

/** Several reports make one write, and a write that fails is made up for. */
static void writes(void) {
    s_size = 0;
    s_writes = 0;
    MoTechAchievements *all = open_profile();
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_OK, "a file");
    motech_achievements_begin(all);
    Test_Check(motech_achievement_count(all, "arcade", "match.wins", 1) == MOTECH_OK &&
                   motech_achievement_count(all, "arcade", "match.kills", 9) == MOTECH_OK && s_writes == 0 && unlocked(all, 0),
               "a held profile counts and writes nothing");
    Test_Check(motech_achievements_commit(all) == MOTECH_OK && s_writes == 1, "its end writes once");
    s_refuse = 1;
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 10) == MOTECH_ERR_IO && unlocked(all, 1),
               "a refused write is answered and the unlock stands");
    s_refuse = 0;
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 10) == MOTECH_OK && s_writes == 2, "the next report writes it");
    motech_achievements_close(all);

    Test_Check(motech_achievements_open(&k_fs, nullptr, &all) == MOTECH_OK &&
                   motech_achievement_report(all, "arcade", "match.wins", 1) == MOTECH_OK && s_writes == 2,
               "a profile in memory writes nothing");
    motech_achievements_close(all);
}

/* ---- sinks ----------------------------------------------------------------------------------------------------------- */

typedef struct Service {
    char heard[256];
    int refuse, writes_before; /* the writes there were when it was told */
    uint32_t value, target;
    bool banner;
} Service;

/**
 * Hears of an unlock.
 * @param self The service.
 * @param id The achievement.
 * @return MOTECH_OK, or a refusal while the service is offline.
 */
static int service_unlock(void *self, const char *id) {
    Service *service = self;
    if (service->refuse != 0) {
        return MOTECH_ERR_IO;
    }
    service->writes_before = s_writes;
    strncat(service->heard, id, sizeof service->heard - strlen(service->heard) - 1);
    strncat(service->heard, " ", sizeof service->heard - strlen(service->heard) - 1);
    return MOTECH_OK;
}

/**
 * Hears how far a player is.
 * @param self The service.
 * @param id The achievement.
 * @param value The value.
 * @param target The target.
 * @return A refusal, which costs nothing.
 */
static int service_progress(void *self, const char *id, uint32_t value, uint32_t target) {
    Service *service = self;
    (void)id;
    service->value = value;
    service->target = target;
    return MOTECH_ERR_IO;
}

/**
 * Tells whether the service draws a banner.
 * @param self The service.
 * @return True when it does.
 */
static bool service_banner(void *self) {
    return ((const Service *)self)->banner;
}

/** A sink hears of an unlock after the write, once, again when it refused, and of all that was earned before it came. */
static void sinks(void) {
    Service online = {0}, late = {.banner = true};
    size_t index = 0;
    s_size = 0;
    s_writes = 0;
    MoTechAchievements *all = open_profile();
    MoTechAchievementSink sink = {MOTECH_TABLE_HEADER(MoTechAchievementSink), &online, service_unlock, service_progress, nullptr};
    Test_Check(load(all, "arcade", k_arcade) == MOTECH_OK && motech_achievement_add_sink(all, &sink) == MOTECH_OK, "a service joins");
    online.refuse = 1;
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 1) == MOTECH_OK && online.heard[0] == '\0' && unlocked(all, 0),
               "a service that is offline holds nothing up");
    Test_Check(online.value == 1 && online.target == 10, "it hears how far the locked one is");
    online.refuse = 0;
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 2) == MOTECH_OK && strcmp(online.heard, "arcade.first_win ") == 0 &&
                   online.writes_before == 2,
               "it hears of it with the next report, after the write");
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 3) == MOTECH_OK && strcmp(online.heard, "arcade.first_win ") == 0,
               "and only once");
    sink = (MoTechAchievementSink){MOTECH_TABLE_HEADER(MoTechAchievementSink), &late, service_unlock, nullptr, service_banner};
    Test_Check(motech_achievement_add_sink(all, &sink) == MOTECH_OK && strcmp(late.heard, "arcade.first_win ") == 0,
               "a late service hears what was earned before");
    Test_Check(motech_achievement_report(all, "arcade", "match.wins", 10) == MOTECH_OK && !motech_achievement_take_notice(all, &index),
               "a service with a banner of its own leaves none to the game");
    sink.unlock = nullptr;
    Test_Check(motech_achievement_add_sink(all, &sink) == MOTECH_ERR_INVALID && motech_achievement_add_sink(all, nullptr) == MOTECH_ERR_INVALID,
               "a sink takes unlocks");
    sink.table.struct_size = 4;
    Test_Check(motech_achievement_add_sink(all, &sink) == MOTECH_ERR_CONTRACT, "a short table is refused");
    motech_achievements_close(all);
}

/**
 * Runs the cases.
 * @return 0.
 */
int main(void) {
    data_files();
    counters();
    offline_profile();
    writes();
    sinks();
    return 0;
}
