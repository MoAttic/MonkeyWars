/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The profile of one player and the achievements of the loaded games. The document in memory is the profile, so what a
 * game that is not loaded left in it stays:
 *
 *   {"schema": "motech.achievements/1",
 *    "counters": {"<game>": {"<counter>": 3}},
 *    "unlocked": {"<id>": 1767052800}}
 */
#include "motech/achievement.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

/** The bytes of a path and the spaces of a level of the file. */
enum { PATH_BYTES = 1024, INDENT = 2 };

/** The metals a file may name. */
static const char *const k_metals[] = {"bronze", "steel", "gold"};

/** The words of an entry and their members in the file. */
enum { WORD_ID, WORD_NAME, WORD_GOAL, WORD_METAL, WORD_COUNTER, WORD_BADGE, WORD_MODEL, WORD_COUNT };
static const struct {
    const char *key;
    bool optional;
} k_words[WORD_COUNT] = {
    [WORD_ID] = {"id", false},       [WORD_NAME] = {"name", false},       [WORD_GOAL] = {"goal", false},
    [WORD_METAL] = {"metal", false}, [WORD_COUNTER] = {"counter", false}, [WORD_BADGE] = {"badge", true},
    [WORD_MODEL] = {"model", true},
};

/** One loaded achievement. */
typedef struct Entry {
    char *word[WORD_COUNT];
    char *game;
    uint32_t target;
    uint32_t told; /* one bit for each sink that has the unlock */
    bool notice;   /* the player was not told yet */
} Entry;

struct MoTechAchievements {
    const MoTechFs *fs;
    Com_Json *document;
    Entry *entries;
    size_t count;
    MoTechAchievementSink sinks[MOTECH_ACHIEVEMENT_SINKS];
    size_t sink_count;
    bool dirty;            /* the file misses a change */
    bool holds;            /* between begin and commit */
    char path[PATH_BYTES]; /* empty for a profile in memory */
};

/* ---- the document -------------------------------------------------------------------------------------------------- */

/**
 * Tells whether a value is one string.
 * @param value The value.
 * @param text The string.
 * @return True when it is.
 */
static bool is_text(const Com_Json *value, const char *text) {
    size_t length = 0;
    const char *held = Com_JsonGetString(value, &length);
    return held != nullptr && length == strlen(text) && memcmp(held, text, length) == 0;
}

/**
 * Copies some bytes as a string.
 * @param text The bytes.
 * @param length How many.
 * @return The copy, or nullptr with no memory.
 */
static char *copy_bytes(const char *text, size_t length) {
    char *copy = malloc(length + 1);
    if (copy != nullptr) {
        memcpy(copy, text, length);
        copy[length] = '\0';
    }
    return copy;
}

/**
 * Copies the string of a value.
 * @param value The value.
 * @return The copy, or nullptr for another kind, an empty string, one with an end inside it or no memory.
 */
static char *copy_text(const Com_Json *value) {
    size_t length = 0;
    const char *held = Com_JsonGetString(value, &length);
    const bool whole = held != nullptr && length > 0 && memchr(held, '\0', length) == nullptr;
    return whole ? copy_bytes(held, length) : nullptr;
}

/**
 * Reads a counter.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @return Its value, 0 for none.
 */
static uint32_t counter_of(const MoTechAchievements *all, const char *game, const char *counter) {
    const Com_Json *counters = Com_JsonMember(Com_JsonMember(all->document, "counters"), game);
    const long long value = Com_JsonGetInteger(Com_JsonMember(counters, counter));
    if (value <= 0) {
        return 0;
    }
    return value > (long long)UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

/**
 * Finds when an entry was unlocked.
 * @param all The profile.
 * @param entry The entry.
 * @return The time in the document, or nullptr while it is locked.
 */
static const Com_Json *unlock_of(const MoTechAchievements *all, const Entry *entry) {
    return Com_JsonMember(Com_JsonMember(all->document, "unlocked"), entry->word[WORD_ID]);
}

/**
 * Makes the folder of the file.
 * @param all The profile, which has a file.
 * @return MOTECH_OK or the refusal of the file system.
 */
static int make_folder(const MoTechAchievements *all) {
    char folder[PATH_BYTES];
    Com_Text(folder, sizeof folder, "%s", all->path);
    char *slash = strrchr(folder, '/');
    if (slash == nullptr || slash == folder) {
        return MOTECH_OK;
    }
    *slash = '\0';
    return motech_fs_mkdirs(all->fs, folder);
}

/**
 * Writes the file in one step when a change is missing in it.
 * @param all The profile.
 * @return MOTECH_OK, also with nothing to write, or the refusal of the file system, after which the change is still missing.
 */
static int write_file(MoTechAchievements *all) {
    size_t length = 0;
    if (!all->dirty || all->path[0] == '\0') {
        return MOTECH_OK;
    }
    int status = make_folder(all);
    if (status != MOTECH_OK) {
        return status;
    }
    char *text = Com_JsonDump(all->document, INDENT, &length);
    if (text == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    status = all->fs->write(all->fs->self, all->path, text, length);
    free(text);
    all->dirty = status != MOTECH_OK;
    return status;
}

/**
 * Reads the document of a profile, or makes an empty one for a file that is not there.
 * @param all The profile.
 * @param path The file, or nullptr for none.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT for a file that is no profile, or the refusal of the read.
 */
static int read_file(MoTechAchievements *all, const char *path) {
    void *bytes = nullptr;
    size_t size = 0;
    int status = MOTECH_ERR_NOT_FOUND;

    if (path != nullptr) {
        if (!Com_Format(all->path, sizeof all->path, "%s", path)) {
            return MOTECH_ERR_INVALID;
        }
        status = all->fs->read(all->fs->self, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size);
    }
    if (status == MOTECH_ERR_NOT_FOUND) {
        all->document = Com_JsonObject();
        return Com_JsonSet(all->document, "schema", Com_JsonString(MOTECH_ACHIEVEMENT_SCHEMA)) ? MOTECH_OK : MOTECH_ERR_NOMEM;
    }
    if (status != MOTECH_OK) {
        return status;
    }
    all->document = Com_JsonParse(bytes, size);
    free(bytes);
    return is_text(Com_JsonMember(all->document, "schema"), MOTECH_ACHIEVEMENT_SCHEMA) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Opens a profile. A file that is no profile stays as it is.
 * @param fs The file system, which outlives the profile.
 * @param path The file, or nullptr for a profile in memory.
 * @param out Receives the profile.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or the refusal of the read.
 */
int motech_achievements_open(const MoTechFs *fs, const char *path, MoTechAchievements **out) {
    if (fs == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    *out = nullptr;
    MoTechAchievements *all = calloc(1, sizeof *all);
    if (all == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    all->fs = fs;
    const int status = read_file(all, path);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "achievements: %s is not used and stays as it is: %s\n", path != nullptr ? path : "a new profile",
                      motech_status_name(status));
        motech_achievements_close(all);
        return status;
    }
    *out = all;
    return MOTECH_OK;
}

/**
 * Frees the words of an entry.
 * @param entry The entry.
 */
static void free_entry(Entry *entry) {
    for (int i = 0; i < WORD_COUNT; i++) {
        free(entry->word[i]);
    }
    free(entry->game);
    *entry = (Entry){0};
}

/**
 * Frees a profile, nullptr for none.
 * @param all The profile.
 */
void motech_achievements_close(MoTechAchievements *all) {
    if (all == nullptr) {
        return;
    }
    for (size_t i = 0; i < all->count; i++) {
        free_entry(&all->entries[i]);
    }
    free(all->entries);
    Com_JsonFree(all->document);
    free(all);
}

/* ---- the data file of a game ---------------------------------------------------------------------------------------- */

/**
 * Tells whether a name of a game or a counter may stand in the profile.
 * @param name The name.
 * @return False for none, an empty one and one that is too long.
 */
static bool name_known(const char *name) {
    return name != nullptr && name[0] != '\0' && strlen(name) < MOTECH_ACHIEVEMENT_ID_BYTES;
}

/**
 * Tells whether an id belongs to a game.
 * @param game The game.
 * @param id The id.
 * @return True when it starts with the game and a dot and goes on after them.
 */
static bool owns_id(const char *game, const char *id) {
    const size_t length = strlen(game);
    return strncmp(id, game, length) == 0 && id[length] == '.' && id[length + 1] != '\0';
}

/**
 * Tells whether a file may name a metal.
 * @param metal The metal.
 * @return True for one of the three.
 */
static bool metal_known(const char *metal) {
    for (size_t i = 0; i < sizeof k_metals / sizeof k_metals[0]; i++) {
        if (strcmp(k_metals[i], metal) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether a list holds an id.
 * @param entries The list.
 * @param count How many it holds.
 * @param id The id.
 * @return True when it does.
 */
static bool holds_id(const Entry *entries, size_t count, const char *id) {
    for (size_t i = 0; i < count; i++) {
        if (strcmp(entries[i].word[WORD_ID], id) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Reads the words of an entry.
 * @param item The member of the list.
 * @param entry Receives them.
 * @return MOTECH_OK, or MOTECH_ERR_FORMAT for a missing or an empty word.
 */
static int read_words(const Com_Json *item, Entry *entry) {
    for (int i = 0; i < WORD_COUNT; i++) {
        const Com_Json *value = Com_JsonMember(item, k_words[i].key);
        if (value == nullptr && k_words[i].optional) {
            continue;
        }
        entry->word[i] = copy_text(value);
        if (entry->word[i] == nullptr) {
            return MOTECH_ERR_FORMAT;
        }
    }
    return MOTECH_OK;
}

/**
 * Reads an entry.
 * @param item The member of the list.
 * @param game The game the file belongs to.
 * @param entry Receives it. The caller frees it, also after a refusal.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for an id of another game, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_entry(const Com_Json *item, const char *game, Entry *entry) {
    const Com_Json *target = Com_JsonMember(item, "target");
    const long long value = Com_JsonGetInteger(target);
    const int status = read_words(item, entry);
    if (status != MOTECH_OK) {
        return status;
    }
    if (!Com_JsonIsInteger(target) || value < 1 || value > (long long)UINT32_MAX) {
        return MOTECH_ERR_FORMAT;
    }
    entry->target = (uint32_t)value;
    entry->game = copy_bytes(game, strlen(game));
    if (entry->game == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    if (!owns_id(game, entry->word[WORD_ID])) {
        return MOTECH_ERR_CONTRACT;
    }
    const bool fits = strlen(entry->word[WORD_ID]) < MOTECH_ACHIEVEMENT_ID_BYTES;
    return fits && metal_known(entry->word[WORD_METAL]) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads the list of a file behind the entries that are held. The count of the profile does not change.
 * @param all The profile, whose array has room for the list.
 * @param game The game.
 * @param list The list.
 * @param read Receives how many entries were begun, which a refusal frees.
 * @return The first refusal or MOTECH_OK.
 */
static int read_list(MoTechAchievements *all, const char *game, const Com_Json *list, size_t *read) {
    for (size_t i = 0; i < Com_JsonSize(list); i++) {
        Entry *entry = &all->entries[all->count + i];
        *entry = (Entry){0};
        *read = i + 1;
        const int status = read_entry(Com_JsonAt(list, i), game, entry);
        if (status != MOTECH_OK) {
            return status;
        }
        if (holds_id(all->entries, all->count + i, entry->word[WORD_ID])) {
            return MOTECH_ERR_EXISTS;
        }
    }
    return MOTECH_OK;
}

/**
 * Tests a file and reads its list behind the entries that are held.
 * @param all The profile.
 * @param game The game.
 * @param file The parsed file, nullptr for one that does not parse.
 * @param read Receives how many entries were begun.
 * @return MOTECH_OK or the refusal of the file.
 */
static int read_game(MoTechAchievements *all, const char *game, const Com_Json *file, size_t *read) {
    const Com_Json *named = Com_JsonMember(file, "game"), *list = Com_JsonMember(file, "achievements");
    if (!Com_JsonIsString(named) || !Com_JsonIsArray(list)) {
        return MOTECH_ERR_FORMAT;
    }
    if (!is_text(named, game)) {
        return MOTECH_ERR_CONTRACT;
    }
    if (Com_JsonSize(list) == 0) {
        return MOTECH_OK;
    }
    Entry *grown = realloc(all->entries, (all->count + Com_JsonSize(list)) * sizeof *grown);
    if (grown == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    all->entries = grown;
    return read_list(all, game, list, read);
}

/** How an unlock comes: in play, with a data file that was not there before, or with a player who had it before. */
typedef enum Earned { EARNED_NOW, EARNED_BY_LOAD, EARNED_BEFORE } Earned;

/**
 * Unlocks every entry from one on whose counter stands at its target.
 * @param all The profile.
 * @param from The first entry.
 * @param how How they came.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int unlock_reached(MoTechAchievements *all, size_t from, Earned how) {
    for (size_t i = from; i < all->count; i++) {
        Entry *entry = &all->entries[i];
        if (unlock_of(all, entry) != nullptr || counter_of(all, entry->game, entry->word[WORD_COUNTER]) < entry->target) {
            continue;
        }
        Com_Json *when = Com_JsonInteger(how == EARNED_BEFORE ? 0 : (long long)time(nullptr));
        if (!Com_JsonSet(Com_JsonSection(all->document, "unlocked"), entry->word[WORD_ID], when)) {
            return MOTECH_ERR_NOMEM;
        }
        entry->notice = how == EARNED_NOW;
        all->dirty = true;
    }
    return MOTECH_OK;
}

/**
 * Offers every unlock to every sink that lacks it. A sink that refuses is asked again with the next report.
 * @param all The profile.
 */
static void tell_sinks(MoTechAchievements *all) {
    for (size_t i = 0; all->sink_count > 0 && i < all->count; i++) {
        Entry *entry = &all->entries[i];
        if (unlock_of(all, entry) == nullptr) {
            continue;
        }
        for (size_t at = 0; at < all->sink_count; at++) {
            const uint32_t bit = 1u << at;
            const MoTechAchievementSink *sink = &all->sinks[at];
            if ((entry->told & bit) == 0u && sink->unlock(sink->self, entry->word[WORD_ID]) == MOTECH_OK) {
                entry->told |= bit;
            }
        }
    }
}

/**
 * Unlocks what is reached, writes the profile and tells the sinks, in this order.
 * @param all The profile.
 * @param from The first entry to look at.
 * @param how How the unlocks came.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the refusal of the file system.
 */
static int settle(MoTechAchievements *all, size_t from, Earned how) {
    int status = unlock_reached(all, from, how);
    if (all->holds) {
        return status;
    }
    if (status == MOTECH_OK) {
        status = write_file(all);
    }
    tell_sinks(all);
    return status;
}

/**
 * Holds the file and the sinks back while a game reports several counters.
 * @param all The profile.
 */
void motech_achievements_begin(MoTechAchievements *all) {
    if (all != nullptr) {
        all->holds = true;
    }
}

/**
 * Writes what was held back and then tells the sinks.
 * @param all The profile.
 * @return MOTECH_OK or the refusal of the file system.
 */
int motech_achievements_commit(MoTechAchievements *all) {
    if (all == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    all->holds = false;
    const int status = write_file(all);
    tell_sinks(all);
    return status;
}

/**
 * Adds the achievements of one game, all of them or none.
 * @param all The profile.
 * @param game The game.
 * @param json Its data file.
 * @param bytes The size of the file.
 * @return MOTECH_OK, or why the file is refused.
 */
int motech_achievement_load(MoTechAchievements *all, const char *game, const void *json, size_t bytes) {
    size_t read = 0;
    if (all == nullptr || json == nullptr || !name_known(game)) {
        return MOTECH_ERR_INVALID;
    }
    Com_Json *file = Com_JsonParse(json, bytes);
    const int status = read_game(all, game, file, &read);
    Com_JsonFree(file);
    if (status != MOTECH_OK) {
        for (size_t i = 0; i < read; i++) {
            free_entry(&all->entries[all->count + i]);
        }
        return status;
    }
    all->count += read;
    return settle(all, all->count - read, EARNED_BY_LOAD);
}

/* ---- counters ------------------------------------------------------------------------------------------------------- */

/**
 * Tells the sinks how far the locked entries of a counter are. A refusal costs nothing: the next value tells it anew.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @param value Its value.
 */
static void tell_progress(const MoTechAchievements *all, const char *game, const char *counter, uint32_t value) {
    for (size_t i = 0; all->sink_count > 0 && i < all->count; i++) {
        const Entry *entry = &all->entries[i];
        const bool driven = strcmp(entry->game, game) == 0 && strcmp(entry->word[WORD_COUNTER], counter) == 0;
        if (!driven || value >= entry->target) {
            continue;
        }
        for (size_t at = 0; at < all->sink_count; at++) {
            const MoTechAchievementSink *sink = &all->sinks[at];
            if (sink->progress != nullptr) {
                (void)sink->progress(sink->self, entry->word[WORD_ID], value, entry->target);
            }
        }
    }
}

/**
 * Keeps the highest value of a counter, and writes and tells what follows from it.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @param value The value.
 * @param how How an unlock comes.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOMEM or the refusal of the file system.
 */
static int raise_counter(MoTechAchievements *all, const char *game, const char *counter, uint32_t value, Earned how) {
    if (all == nullptr || !name_known(game) || !name_known(counter)) {
        return MOTECH_ERR_INVALID;
    }
    const bool higher = value > counter_of(all, game, counter);
    if (higher) {
        Com_Json *held = Com_JsonSection(Com_JsonSection(all->document, "counters"), game);
        if (!Com_JsonSet(held, counter, Com_JsonInteger((long long)value))) {
            return MOTECH_ERR_NOMEM;
        }
        all->dirty = true;
    }
    const int status = settle(all, 0, how);
    if (higher) {
        tell_progress(all, game, counter, value);
    }
    return status;
}

/**
 * Reports a counter. A new unlock raises a notice.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @param value Its value.
 * @return MOTECH_OK or the refusal of the report.
 */
int motech_achievement_report(MoTechAchievements *all, const char *game, const char *counter, uint32_t value) {
    return raise_counter(all, game, counter, value, EARNED_NOW);
}

/**
 * Takes over what a player had before, with no notice and no time.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @param value Its value.
 * @return MOTECH_OK or the refusal of the report.
 */
int motech_achievement_adopt(MoTechAchievements *all, const char *game, const char *counter, uint32_t value) {
    return raise_counter(all, game, counter, value, EARNED_BEFORE);
}

/**
 * Adds to a counter. The sum stops at UINT32_MAX.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @param by What is added.
 * @return MOTECH_OK or the refusal of the report.
 */
int motech_achievement_count(MoTechAchievements *all, const char *game, const char *counter, uint32_t by) {
    const uint32_t held = motech_achievement_counter(all, game, counter);
    return motech_achievement_report(all, game, counter, by > UINT32_MAX - held ? UINT32_MAX : held + by);
}

/**
 * Reads a counter.
 * @param all The profile.
 * @param game The game.
 * @param counter The counter.
 * @return Its value, 0 for one never reported.
 */
uint32_t motech_achievement_counter(const MoTechAchievements *all, const char *game, const char *counter) {
    return all != nullptr && name_known(game) && name_known(counter) ? counter_of(all, game, counter) : 0u;
}

/* ---- the list ------------------------------------------------------------------------------------------------------- */

/**
 * Counts the loaded achievements.
 * @param all The profile.
 * @return How many there are in all games.
 */
size_t motech_achievement_total(const MoTechAchievements *all) {
    return all != nullptr ? all->count : 0;
}

/**
 * Reads one achievement.
 * @param all The profile.
 * @param index Its place in the order of loading.
 * @param out Receives it, or nullptr.
 * @param state Receives how far the player is, or nullptr.
 * @return False past the last one.
 */
bool motech_achievement_at(const MoTechAchievements *all, size_t index, MoTechAchievement *out, MoTechAchievementState *state) {
    if (index >= motech_achievement_total(all)) {
        return false;
    }
    const Entry *entry = &all->entries[index];
    if (out != nullptr) {
        *out = (MoTechAchievement){.id = entry->word[WORD_ID],
                                   .game = entry->game,
                                   .name = entry->word[WORD_NAME],
                                   .goal = entry->word[WORD_GOAL],
                                   .badge = entry->word[WORD_BADGE],
                                   .metal = entry->word[WORD_METAL],
                                   .model = entry->word[WORD_MODEL],
                                   .counter = entry->word[WORD_COUNTER],
                                   .target = entry->target};
    }
    if (state != nullptr) {
        const Com_Json *when = unlock_of(all, entry);
        const uint32_t value = counter_of(all, entry->game, entry->word[WORD_COUNTER]);
        *state = (MoTechAchievementState){.value = value < entry->target ? value : entry->target,
                                          .unlocked = when != nullptr,
                                          .when = (int64_t)Com_JsonGetInteger(when)};
    }
    return true;
}

/* ---- the notices and the sinks -------------------------------------------------------------------------------------- */

/**
 * Tells whether a sink shows unlocks itself.
 * @param all The profile.
 * @return True when one does.
 */
static bool sink_draws(const MoTechAchievements *all) {
    for (size_t i = 0; i < all->sink_count; i++) {
        const MoTechAchievementSink *sink = &all->sinks[i];
        if (sink->draws_banner != nullptr && sink->draws_banner(sink->self)) {
            return true;
        }
    }
    return false;
}

/**
 * Takes the oldest unlock the player was not told of.
 * @param all The profile.
 * @param index Receives it, or nullptr.
 * @return False when none waits.
 */
bool motech_achievement_take_notice(MoTechAchievements *all, size_t *index) {
    for (size_t i = 0; i < motech_achievement_total(all); i++) {
        const bool waits = all->entries[i].notice;
        all->entries[i].notice = false;
        if (!waits || sink_draws(all)) {
            continue;
        }
        if (index != nullptr) {
            *index = i;
        }
        return true;
    }
    return false;
}

/**
 * Adds a sink and tells it every unlock there is.
 * @param all The profile.
 * @param sink The table, which is copied.
 * @return MOTECH_OK or why the table is refused.
 */
int motech_achievement_add_sink(MoTechAchievements *all, const MoTechAchievementSink *sink) {
    if (all == nullptr || sink == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const int status = motech_table_check(&sink->table, sizeof *sink);
    if (status != MOTECH_OK) {
        return status;
    }
    if (sink->unlock == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (all->sink_count == MOTECH_ACHIEVEMENT_SINKS) {
        return MOTECH_ERR_FULL;
    }
    all->sinks[all->sink_count++] = *sink;
    tell_sinks(all);
    return MOTECH_OK;
}
