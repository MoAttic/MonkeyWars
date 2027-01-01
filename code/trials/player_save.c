/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The save file of one player. The document in memory is the save, so what another build added to it stays.
 *
 *   {"schema": "monkeywars.save/1",
 *    "packs": {"<pack>": {"matches": 3, "wins": 2, "frags": 31, "steps": ["<step>"]}},
 *    "modes": {"<mode>": {"matches": 3, "wins": 2, "frags": 31}},
 *    "mods": {"<mod>": {"record": "<two hex digits for each byte>"}},
 *    "trials": {"<map>": {"done": true, "bosses": ["<boss>"], "run": {...}, "scores": [...]}}}
 */
#include "trials/player_save.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_json.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

/** The bytes of a path, and the spaces of a level of the file. */
enum { PATH_BYTES = 1024, INDENT = 2 };

struct PlayerSave {
    const MoTechFs *fs;
    Com_Json *document;
    char path[PATH_BYTES]; /* empty for a save in memory */
};

static const char *const k_items[TRIALS_ITEMS] = {"ally",       "supply", "reroll",      "bullets", "energy",
                                                  "explosives", "ultra-health"};

/* ---- the document ------------------------------------------------------------------------------------------------- */

/**
 * Finds an entry of a section.
 * @param save The save.
 * @param section "packs", "modes", "mods" or "trials".
 * @param key The entry.
 * @return The entry, or nullptr for none.
 */
static const Com_Json *entry_of(const PlayerSave *save, const char *section, const char *key) {
    return Com_JsonMember(Com_JsonMember(save->document, section), key);
}

/**
 * Finds or makes an entry of a section.
 * @param save The save.
 * @param section "packs", "modes", "mods" or "trials".
 * @param key The entry.
 * @return The entry, or nullptr with no memory.
 */
static Com_Json *make_entry(PlayerSave *save, const char *section, const char *key) {
    return Com_JsonSection(Com_JsonSection(save->document, section), key);
}

/**
 * Reads a whole number of the save.
 * @param object The object.
 * @param key The member.
 * @param low The least value.
 * @param high The greatest value.
 * @param out Receives the number.
 * @return False for a missing member, another kind of value or a number out of range.
 */
static bool whole(const Com_Json *object, const char *key, int64_t low, int64_t high, int64_t *out) {
    const Com_Json *value = Com_JsonMember(object, key);
    *out = Com_JsonGetInteger(value);
    return Com_JsonIsInteger(value) && *out >= low && *out <= high;
}

/**
 * Tells whether a list holds a string.
 * @param list The list, or nullptr.
 * @param text The string.
 * @return True when it does.
 */
static bool holds(const Com_Json *list, const char *text) {
    for (size_t i = 0; Com_JsonIsArray(list) && i < Com_JsonSize(list); i++) {
        if (Pack_JsonIs(Com_JsonAt(list, i), text)) {
            return true;
        }
    }
    return false;
}

/**
 * Adds a string to a list of an object once.
 * @param object The object.
 * @param key The list, which is made when it is missing.
 * @param text The string.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add_once(Com_Json *object, const char *key, const char *text) {
    if (object == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    if (holds(Com_JsonMember(object, key), text)) {
        return MOTECH_OK;
    }
    if (!Com_JsonIsArray(Com_JsonMember(object, key)) && !Com_JsonSet(object, key, Com_JsonArray())) {
        return MOTECH_ERR_NOMEM;
    }
    return Com_JsonAppend(Com_JsonMember(object, key), Com_JsonString(text)) ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

/* ---- the file ------------------------------------------------------------------------------------------------------ */

/**
 * Opens a save.
 * @param fs The file seam. It outlives the save.
 * @param path The file, or nullptr for a save in memory alone. A missing file is an empty save.
 * @param out Receives the save, which PlayerSave_Close frees.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT for a file that is no monkeywars.save/1 document, or the error of the read. A refused file
 *        is left as it is, with the reason on stderr.
 */
int PlayerSave_Open(const MoTechFs *fs, const char *path, PlayerSave **out) {
    void *bytes = nullptr;
    size_t size = 0;

    *out = nullptr;
    PlayerSave *save = calloc(1, sizeof *save);
    if (save == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    save->fs = fs;
    int status = MOTECH_ERR_NOT_FOUND;
    if (path != nullptr) {
        status = Com_Format(save->path, sizeof save->path, "%s", path)
                     ? fs->read(fs->self, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size)
                     : MOTECH_ERR_INVALID;
    }
    if (status == MOTECH_OK) {
        save->document = Com_JsonParse(bytes, size);
        free(bytes);
        status = Pack_JsonIs(Com_JsonMember(save->document, "schema"), PLAYER_SAVE_SCHEMA) ? MOTECH_OK : MOTECH_ERR_FORMAT;
    } else if (status == MOTECH_ERR_NOT_FOUND) {
        save->document = Com_JsonObject();
        status = Com_JsonSet(save->document, "schema", Com_JsonString(PLAYER_SAVE_SCHEMA)) ? MOTECH_OK : MOTECH_ERR_NOMEM;
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "save: %s is not used and stays as it is: %s\n", path != nullptr ? path : "a new player",
                      motech_status_name(status));
        PlayerSave_Close(save);
        return status;
    }
    *out = save;
    return MOTECH_OK;
}

/**
 * Frees a save, nullptr for none. What was not written is lost.
 * @param save The save of the player.
 */
void PlayerSave_Close(PlayerSave *save) {
    if (save != nullptr) {
        Com_JsonFree(save->document);
        free(save);
    }
}

/**
 * Writes the file in one step, and its folder when it is missing. A save in memory answers MOTECH_OK.
 * @param save The save of the player.
 * @return MOTECH_OK or the refusal of the file system.
 */
int PlayerSave_Write(const PlayerSave *save) {
    char folder[PATH_BYTES];
    size_t length = 0;

    if (save->path[0] == '\0') {
        return MOTECH_OK;
    }
    Com_Text(folder, sizeof folder, "%s", save->path);
    char *slash = strrchr(folder, '/');
    if (slash != nullptr && slash != folder) {
        *slash = '\0';
        const int made = motech_fs_mkdirs(save->fs, folder);
        if (made != MOTECH_OK) {
            return made;
        }
    }
    char *text = Com_JsonDump(save->document, INDENT, &length);
    if (text == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    const int status = save->fs->write(save->fs->self, save->path, text, length);
    free(text);
    return status;
}

/* ---- the packs ----------------------------------------------------------------------------------------------------- */

/**
 * Finishes an unlock step for good.
 * @param save The save of the player.
 * @param pack The id of the pack.
 * @param step The id of the step.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_FinishStep(PlayerSave *save, const char *pack, const char *step) {
    return add_once(make_entry(save, "packs", pack), "steps", step);
}

/**
 * Tells whether an unlock step is done.
 * @param save The save of the player.
 * @param pack The id of the pack.
 * @param step The id of the step.
 * @return True when it is so.
 */
bool PlayerSave_StepDone(const PlayerSave *save, const char *pack, const char *step) {
    return holds(Com_JsonMember(entry_of(save, "packs", pack), "steps"), step);
}

/**
 * Adds to a count of a pack.
 * @param entry The entry of the pack.
 * @param key The count.
 * @param more How many more.
 * @param total Receives the new count.
 * @return False with no memory.
 */
static bool add_count(Com_Json *entry, const char *key, int more, int64_t *total) {
    int64_t before = 0;
    if (!whole(entry, key, 0, INT32_MAX, &before)) {
        before = 0;
    }
    *total = before + (more > 0 ? more : 0);
    return Com_JsonSet(entry, key, Com_JsonInteger(*total));
}

/**
 * Counts a finished match in an entry.
 * @param entry The entry, or nullptr when there was no memory for it.
 * @param frags The frags of the player.
 * @param won The player won.
 * @param total Receives the new counts, by Pack_Need.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int count_match(Com_Json *entry, int frags, bool won, int64_t total[PACK_NEED_MATCHES + 1]) {
    if (entry == nullptr || !add_count(entry, "wins", won, &total[PACK_NEED_WINS])) {
        return MOTECH_ERR_NOMEM;
    }
    if (!add_count(entry, "frags", frags, &total[PACK_NEED_FRAGS]) || !add_count(entry, "matches", 1, &total[PACK_NEED_MATCHES])) {
        return MOTECH_ERR_NOMEM;
    }
    return MOTECH_OK;
}

/**
 * Counts a finished match for a pack and finishes each step whose count is reached and whose step before is done.
 * @param save The save.
 * @param pack The pack.
 * @param frags The frags of the player.
 * @param won The player won.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_CountMatch(PlayerSave *save, const Pack_Additive *pack, int frags, bool won) {
    int64_t total[PACK_NEED_MATCHES + 1] = {0};
    const int counted = count_match(make_entry(save, "packs", pack->id), frags, won, total);

    if (counted != MOTECH_OK) {
        return counted;
    }
    /* A step may wait for one that stands after it, so the list is read until nothing more is done. */
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < pack->unlock_count; i++) {
            const Pack_Unlock *step = &pack->unlocks[i];
            const bool ready = step->after[0] == '\0' || PlayerSave_StepDone(save, pack->id, step->after);
            if (!ready || total[step->of] < step->count || PlayerSave_StepDone(save, pack->id, step->id)) {
                continue;
            }
            const int status = PlayerSave_FinishStep(save, pack->id, step->id);
            if (status != MOTECH_OK) {
                return status;
            }
            more = true;
        }
    }
    return MOTECH_OK;
}

/**
 * Counts a finished match for a mode of the menus.
 * @param save The save.
 * @param mode The id of the mode.
 * @param frags The frags of the player.
 * @param won The player won.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_CountMode(PlayerSave *save, const char *mode, int frags, bool won) {
    int64_t total[PACK_NEED_MATCHES + 1] = {0};
    return count_match(make_entry(save, "modes", mode), frags, won, total);
}

/* ---- the mods ------------------------------------------------------------------------------------------------------ */

/**
 * Keeps the record a player has in a mod, in place of the one before.
 * @param save The save.
 * @param mod The id of the mod.
 * @param record The bytes of the record.
 * @param size How many.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for more than PLAYER_RECORD_MOST bytes or none, or MOTECH_ERR_NOMEM.
 */
int PlayerSave_PutRecord(PlayerSave *save, const char *mod, const uint8_t *record, size_t size) {
    static const char digits[] = "0123456789abcdef";
    char text[2 * PLAYER_RECORD_MOST + 1];

    if (size == 0 || size > PLAYER_RECORD_MOST) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < size; i++) {
        text[2 * i] = digits[(unsigned)record[i] >> 4U];
        text[2 * i + 1] = digits[(unsigned)record[i] & 0xFU];
    }
    text[2 * size] = '\0';
    Com_Json *entry = make_entry(save, "mods", mod);
    return entry != nullptr && Com_JsonSet(entry, "record", Com_JsonString(text)) ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

/**
 * Reads a hex digit as PlayerSave_PutRecord writes it.
 * @param digit The character.
 * @return Its value, or -1 for a character that is none.
 */
static int hex_value(char digit) {
    enum { TEN = 10 };
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    return digit >= 'a' && digit <= 'f' ? digit - 'a' + TEN : -1;
}

/**
 * Reads the record of a mod.
 * @param save The save.
 * @param mod The id of the mod.
 * @param record Receives the bytes. A refusal leaves them as they were.
 * @param size How many the record has.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for none, or MOTECH_ERR_FORMAT for one of another size or with a digit that is none.
 */
int PlayerSave_GetRecord(const PlayerSave *save, const char *mod, uint8_t *record, size_t size) {
    uint8_t bytes[PLAYER_RECORD_MOST];
    size_t length = 0;
    const Com_Json *entry = entry_of(save, "mods", mod);

    if (entry == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const char *text = Com_JsonGetString(Com_JsonMember(entry, "record"), &length);
    if (text == nullptr || size > sizeof bytes || length != 2 * size) {
        return MOTECH_ERR_FORMAT;
    }
    for (size_t i = 0; i < size; i++) {
        const int high = hex_value(text[2 * i]), low = hex_value(text[2 * i + 1]);
        if (high < 0 || low < 0) {
            return MOTECH_ERR_FORMAT;
        }
        bytes[i] = (uint8_t)((unsigned)high << 4U | (unsigned)low);
    }
    memcpy(record, bytes, size);
    return MOTECH_OK;
}

/* ---- a run --------------------------------------------------------------------------------------------------------- */

/**
 * Writes a 64 bit number as text, since a JSON reader may keep 53 bits of a number alone.
 * @param object The object.
 * @param key The member.
 * @param value The number.
 * @return False with no memory.
 */
static bool put_seed(Com_Json *object, const char *key, uint64_t value) {
    char text[24];
    Com_Text(text, sizeof text, "%" PRIu64, value);
    return Com_JsonSet(object, key, Com_JsonString(text));
}

/**
 * Reads a 64 bit number from text.
 * @param object The object.
 * @param key The member.
 * @param out Receives the number.
 * @return False for anything that is no such number.
 */
static bool read_seed(const Com_Json *object, const char *key, uint64_t *out) {
    const char *text = Com_JsonGetString(Com_JsonMember(object, key), nullptr);
    char *end = nullptr;
    if (text == nullptr || text[0] < '0' || text[0] > '9') {
        return false;
    }
    errno = 0;
    *out = strtoull(text, &end, 10);
    return *end == '\0' && errno == 0;
}

/**
 * Writes the cells of a set.
 * @param object The object.
 * @param key The member.
 * @param cells One bit for each cell.
 * @return False with no memory.
 */
static bool put_cells(Com_Json *object, const char *key, uint64_t cells) {
    Com_Json *list = Com_JsonArray();
    for (unsigned cell = 0; cell < TRIALS_CELLS; cell++) {
        if ((cells >> cell & 1U) != 0 && !Com_JsonAppend(list, Com_JsonInteger(cell))) {
            Com_JsonFree(list);
            return false;
        }
    }
    return Com_JsonSet(object, key, list);
}

/**
 * Reads the cells of a set.
 * @param object The object.
 * @param key The member.
 * @param cells Receives one bit for each cell.
 * @return False for a list with anything but cells.
 */
static bool read_cells(const Com_Json *object, const char *key, uint64_t *cells) {
    const Com_Json *list = Com_JsonMember(object, key);
    *cells = 0;
    for (size_t i = 0; i < Com_JsonSize(list); i++) {
        const long long cell = Com_JsonGetInteger(Com_JsonAt(list, i));
        if (!Com_JsonIsInteger(Com_JsonAt(list, i)) || cell < 0 || cell >= TRIALS_CELLS) {
            return false;
        }
        *cells |= UINT64_C(1) << (unsigned)cell;
    }
    return Com_JsonIsArray(list);
}

/**
 * Writes small numbers as a list.
 * @param object The object.
 * @param key The member.
 * @param value The numbers.
 * @param count How many there are.
 * @return False with no memory.
 */
static bool put_weapons(Com_Json *object, const char *key, const int8_t *value, int count) {
    Com_Json *list = Com_JsonArray();
    for (int i = 0; i < count; i++) {
        if (!Com_JsonAppend(list, Com_JsonInteger(value[i]))) {
            Com_JsonFree(list);
            return false;
        }
    }
    return Com_JsonSet(object, key, list);
}

/** A whole number of an object and its key. */
typedef struct NumberOut {
    const char *key;
    int64_t value;
} NumberOut;

/**
 * Writes whole numbers.
 * @param out The object.
 * @param rows The numbers.
 * @param count How many there are.
 * @return False with no memory.
 */
static bool put_numbers(Com_Json *out, const NumberOut *rows, size_t count) {
    bool good = true;
    for (size_t i = 0; i < count && good; i++) {
        good = Com_JsonSet(out, rows[i].key, Com_JsonInteger(rows[i].value));
    }
    return good;
}

/** A whole number to read: its key, its range and where it goes. */
typedef struct NumberIn {
    const char *key;
    int64_t low, high;
    int64_t *out;
} NumberIn;

/**
 * Reads whole numbers.
 * @param value The object.
 * @param rows The numbers.
 * @param count How many there are.
 * @return False for one that is missing or out of range.
 */
static bool read_numbers(const Com_Json *value, const NumberIn *rows, size_t count) {
    bool good = true;
    for (size_t i = 0; i < count && good; i++) {
        good = whole(value, rows[i].key, rows[i].low, rows[i].high, rows[i].out);
    }
    return good;
}

/**
 * Writes a seat.
 * @param seat The seat.
 * @return The value, or nullptr with no memory.
 */
static Com_Json *dump_seat(const TrialsSeat *seat) {
    Com_Json *out = Com_JsonObject();
    const NumberOut numbers[] = {{"melee", seat->kit.melee}, {"ranged", seat->kit.ranged}};
    bool good = Com_JsonSet(out, "fighter", Com_JsonString(seat->kit.fighter));
    good = good && Com_JsonSet(out, "fixed", Com_JsonBool(seat->kit.fixed));
    good = good && Com_JsonSet(out, "bot", Com_JsonBool(seat->kit.bot));
    good = good && put_numbers(out, numbers, sizeof numbers / sizeof numbers[0]);
    if (!good || !put_weapons(out, "weapons", seat->weapon, TRIALS_WEAPON_SLOTS)) {
        Com_JsonFree(out);
        return nullptr;
    }
    return out;
}

/**
 * Writes the lists of a run: its seats, its bag and the rerolls of its page.
 * @param run The run.
 * @param out The value of the run.
 * @return False with no memory.
 */
static bool dump_lists(const TrialsRun *run, Com_Json *out) {
    Com_Json *bag = Com_JsonSection(out, "bag"), *brought = Com_JsonSection(out, "brought");
    int8_t arsenal[TRIALS_WEAPONS], rerolls[TRIALS_CELLS];
    int weapons = 0;

    if (!Com_JsonSet(out, "seats", Com_JsonArray())) {
        return false;
    }
    for (int i = 0; i < run->seats; i++) {
        if (!Com_JsonAppend(Com_JsonMember(out, "seats"), dump_seat(&run->seat[i]))) {
            return false;
        }
    }
    for (int i = 0; i < TRIALS_ITEMS; i++) {
        if (!Com_JsonSet(bag, k_items[i], Com_JsonInteger(run->bag[i])) ||
            !Com_JsonSet(brought, k_items[i], Com_JsonInteger(run->brought[i]))) {
            return false;
        }
    }
    for (int i = 0; i < TRIALS_WEAPONS; i++) {
        if (((unsigned)run->arsenal >> (unsigned)i & 1U) != 0) {
            arsenal[weapons++] = (int8_t)i;
        }
    }
    for (int i = 0; i < TRIALS_CELLS; i++) {
        rerolls[i] = (int8_t)run->rerolls.count[i];
    }
    const bool lists = put_weapons(out, "arsenal", arsenal, weapons) && put_weapons(out, "rerolls", rerolls, TRIALS_CELLS);
    const bool cells = put_cells(out, "opened", run->opened) && put_cells(out, "cleared", run->cleared);
    return lists && cells && put_cells(out, "passed", run->passed);
}

/**
 * Keeps a run in place of the one before on the same map. A match in play is kept as its room on the map.
 * @param save The save of the player.
 * @param run The run.
 * @return MOTECH_OK or a refusal.
 */
int PlayerSave_PutRun(PlayerSave *save, const TrialsRun *run) {
    Com_Json *entry = make_entry(save, "trials", run->provider->key), *out = Com_JsonObject();
    const NumberOut numbers[] = {{"generator", TRIALS_GENERATOR}, {"page", run->page.number}, {"at", run->at},
                                 {"lives", run->lives},           {"wins", run->wins},        {"floor", run->floor},
                                 {"score", run->score},           {"match", run->match}};
    const bool good = put_seed(out, "seed", run->seed) && put_numbers(out, numbers, sizeof numbers / sizeof numbers[0]);
    if (entry == nullptr || !good || !dump_lists(run, out)) {
        Com_JsonFree(out);
        return MOTECH_ERR_NOMEM;
    }
    return Com_JsonSet(entry, "run", out) ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

/**
 * Reads a list of small numbers.
 * @param object The object.
 * @param key The member.
 * @param low The least value.
 * @param high The greatest value.
 * @param out Receives the numbers.
 * @param most The room in out.
 * @return How many there are, or -1 for a list of anything else.
 */
static int read_weapons(const Com_Json *object, const char *key, int low, int high, int8_t *out, int most) {
    const Com_Json *list = Com_JsonMember(object, key);
    const size_t count = Com_JsonSize(list);
    if (!Com_JsonIsArray(list) || count > (size_t)most) {
        return -1;
    }
    for (size_t i = 0; i < count; i++) {
        const long long value = Com_JsonGetInteger(Com_JsonAt(list, i));
        if (!Com_JsonIsInteger(Com_JsonAt(list, i)) || value < low || value > high) {
            return -1;
        }
        out[i] = (int8_t)value;
    }
    return (int)count;
}

/**
 * Reads a seat.
 * @param value The value.
 * @param seat Receives the seat.
 * @return False for a value that is no seat.
 */
static bool read_seat(const Com_Json *value, TrialsSeat *seat) {
    const char *fighter = Com_JsonGetString(Com_JsonMember(value, "fighter"), nullptr);
    const Com_Json *fixed = Com_JsonMember(value, "fixed"), *bot = Com_JsonMember(value, "bot");
    int64_t melee = 0, ranged = 0;
    const NumberIn numbers[] = {{"melee", 0, TRIALS_WEAPONS - 1, &melee}, {"ranged", TRIALS_NO_WEAPON, TRIALS_WEAPONS - 1, &ranged}};
    const size_t length = fighter != nullptr ? strlen(fighter) : 0;
    if (length == 0 || length >= sizeof seat->kit.fighter) {
        return false;
    }
    if (!Com_JsonIsBool(fixed) || !Com_JsonIsBool(bot) || !read_numbers(value, numbers, sizeof numbers / sizeof numbers[0])) {
        return false;
    }
    seat->kit = (TrialsKit){.melee = (int8_t)melee, .ranged = (int8_t)ranged, .fixed = Com_JsonGetBool(fixed), .bot = Com_JsonGetBool(bot)};
    Com_Text(seat->kit.fighter, sizeof seat->kit.fighter, "%s", fighter);
    return read_weapons(value, "weapons", TRIALS_NO_WEAPON, TRIALS_WEAPONS - 1, seat->weapon, TRIALS_WEAPON_SLOTS) ==
           TRIALS_WEAPON_SLOTS;
}

/**
 * Reads the lists of a run.
 * @param value The value of the run.
 * @param run Receives them.
 * @return False for anything out of range.
 */
static bool read_lists(const Com_Json *value, TrialsRun *run) {
    const Com_Json *seats = Com_JsonMember(value, "seats"), *bag = Com_JsonMember(value, "bag"),
                   *brought = Com_JsonMember(value, "brought");
    int8_t arsenal[TRIALS_WEAPONS], rerolls[TRIALS_CELLS];

    run->seats = (int)Com_JsonSize(seats);
    if (!Com_JsonIsArray(seats) || run->seats < 1 || run->seats > TRIALS_RUN_SEATS) {
        return false;
    }
    for (int i = 0; i < run->seats; i++) {
        if (!read_seat(Com_JsonAt(seats, (size_t)i), &run->seat[i])) {
            return false;
        }
    }
    for (int i = 0; i < TRIALS_ITEMS; i++) {
        int64_t held = 0, used = 0;
        if (!whole(bag, k_items[i], 0, TRIALS_ITEMS_MOST, &held) || !whole(brought, k_items[i], 0, held, &used)) {
            return false;
        }
        run->bag[i] = (uint8_t)held;
        run->brought[i] = (uint8_t)used;
    }
    const int weapons = read_weapons(value, "arsenal", 1, TRIALS_WEAPONS - 1, arsenal, TRIALS_WEAPONS);
    if (weapons < 0 || read_weapons(value, "rerolls", 0, INT8_MAX, rerolls, TRIALS_CELLS) != TRIALS_CELLS) {
        return false;
    }
    for (int i = 0; i < weapons; i++) {
        run->arsenal = (uint16_t)(run->arsenal | 1U << (unsigned)arsenal[i]);
    }
    for (int i = 0; i < TRIALS_CELLS; i++) {
        run->rerolls.count[i] = (uint8_t)rerolls[i];
    }
    return read_cells(value, "opened", &run->opened) && read_cells(value, "cleared", &run->cleared) &&
           read_cells(value, "passed", &run->passed);
}

/**
 * Reads the run of a map back. It stands on the map, also after a crash in a match, which costs no life.
 * @param save The save.
 * @param provider The map.
 * @param run Receives the run.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for none, MOTECH_ERR_VERSION for a run of another generator, or MOTECH_ERR_FORMAT
 *        for one that does not fit its map. The caller tells the player and drops a run of the last two.
 */
int PlayerSave_GetRun(const PlayerSave *save, const TrialsProvider *provider, TrialsRun *run) {
    const Com_Json *value = Com_JsonMember(entry_of(save, "trials", provider->key), "run");
    int64_t generator = 0, page = 0, at = 0, lives = 0, wins = 0, floor = 0, score = 0, match = 0;

    *run = (TrialsRun){.provider = provider, .at = TRIALS_NO_ROOM, .spoils = {.weapon = TRIALS_NO_WEAPON}};
    if (value == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const bool current = whole(value, "generator", 1, INT32_MAX, &generator) && generator == TRIALS_GENERATOR;
    if (provider->endless && !current) {
        return MOTECH_ERR_VERSION;
    }
    const NumberIn numbers[] = {{"page", 0, INT32_MAX / TRIALS_PAGE_STRIDE - 2, &page}, {"at", 0, INT32_MAX, &at},
                                {"lives", 1, TRIALS_LIVES_MOST, &lives},                {"wins", 0, INT32_MAX, &wins},
                                {"floor", 0, INT32_MAX, &floor},                        {"score", 0, INT64_MAX, &score},
                                {"match", 0, UINT32_MAX, &match}};
    const bool good = read_seed(value, "seed", &run->seed) && read_numbers(value, numbers, sizeof numbers / sizeof numbers[0]);
    if (!good || !read_lists(value, run)) {
        return MOTECH_ERR_FORMAT;
    }
    if (provider->endless && TrialsRun_Places(run) < 0) {
        return MOTECH_ERR_FORMAT;
    }
    run->lives = (int)lives;
    run->wins = (int)wins;
    run->floor = (int)floor;
    run->score = score;
    run->match = (uint32_t)match;
    if (TrialsRun_LoadPage(run, (int)page) != MOTECH_OK) {
        return MOTECH_ERR_FORMAT;
    }
    run->phase = TRIALS_PHASE_MAP;
    const int focused = TrialsRun_Focus(run, (TrialsRoomId)at);
    if (focused != MOTECH_OK) {
        run->phase = TRIALS_PHASE_NONE;
        return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Forgets the run of a map.
 * @param save The save of the player.
 * @param map The key of the map.
 */
void PlayerSave_DropRun(PlayerSave *save, const char *map) {
    if (entry_of(save, "trials", map) != nullptr) {
        Com_JsonErase(make_entry(save, "trials", map), "run");
    }
}

/* ---- bosses and scores --------------------------------------------------------------------------------------------- */

/**
 * Keeps a boss of a map as beaten.
 * @param save The save of the player.
 * @param map The key of the map.
 * @param boss The id of the boss.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int PlayerSave_BeatBoss(PlayerSave *save, const char *map, const char *boss) {
    return add_once(make_entry(save, "trials", map), "bosses", boss);
}

/**
 * Tells whether a boss of a map is beaten.
 * @param save The save of the player.
 * @param map The key of the map.
 * @param boss The id of the boss.
 * @return True when it is so.
 */
bool PlayerSave_BossBeaten(const PlayerSave *save, const char *map, const char *boss) {
    return holds(Com_JsonMember(entry_of(save, "trials", map), "bosses"), boss);
}

/**
 * Tells whether the player finished a map.
 * @param save The save of the player.
 * @param map The key of the map.
 * @return True when it is so.
 */
bool PlayerSave_MapDone(const PlayerSave *save, const char *map) {
    return Com_JsonGetBool(Com_JsonMember(entry_of(save, "trials", map), "done"));
}

/**
 * Reads a row of a board.
 * @param value The value.
 * @param row Receives the row.
 * @return False for a value that is no row.
 */
static bool read_score(const Com_Json *value, TrialsScore *row) {
    int64_t floor = 0;
    const NumberIn numbers[] = {
        {"score", 0, INT64_MAX, &row->score}, {"floor", 0, INT32_MAX, &floor}, {"when", 0, INT64_MAX, &row->when}};
    const bool good = read_numbers(value, numbers, sizeof numbers / sizeof numbers[0]) && read_seed(value, "seed", &row->seed);
    row->floor = (int)floor;
    row->done = Com_JsonGetBool(Com_JsonMember(value, "done"));
    return good;
}

/**
 * Tells whether a row stands before another one.
 * @param a The row.
 * @param b The other one, which is older.
 * @return True for more points, or for as many with a higher floor.
 */
static bool beats(const TrialsScore *a, const TrialsScore *b) {
    return a->score == b->score ? a->floor > b->floor : a->score > b->score;
}

/**
 * Reads a board.
 * @param save The save of the player.
 * @param map The key of the map.
 * @param fighter The name of the fighter.
 * @param out Receives the rows, the best first.
 * @return The rows written.
 */
int PlayerSave_Board(const PlayerSave *save, const char *map, const char *fighter, TrialsScore out[TRIALS_BOARD_ROWS]) {
    const Com_Json *scores = Com_JsonMember(entry_of(save, "trials", map), "scores");
    int rows = 0;
    for (size_t i = 0; i < Com_JsonSize(scores) && rows < TRIALS_BOARD_ROWS; i++) {
        const Com_Json *value = Com_JsonAt(scores, i);
        if (Pack_JsonIs(Com_JsonMember(value, "fighter"), fighter) && read_score(value, &out[rows])) {
            rows++;
        }
    }
    return rows;
}

/**
 * Writes a row of a board.
 * @param row The row.
 * @param fighter The fighter.
 * @return The value, or nullptr with no memory.
 */
static Com_Json *dump_score(const TrialsScore *row, const char *fighter) {
    Com_Json *out = Com_JsonObject();
    const NumberOut numbers[] = {{"score", row->score}, {"floor", row->floor}, {"when", row->when}};
    const bool good = Com_JsonSet(out, "fighter", Com_JsonString(fighter)) && Com_JsonSet(out, "done", Com_JsonBool(row->done));
    if (!good || !put_numbers(out, numbers, sizeof numbers / sizeof numbers[0]) || !put_seed(out, "seed", row->seed)) {
        Com_JsonFree(out);
        return nullptr;
    }
    return out;
}

/**
 * Writes the board of a fighter. The rows of the other fighters stay, and those of this one follow them in order.
 * @param entry The entry of the map.
 * @param fighter The fighter.
 * @param board The rows.
 * @param rows How many.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int put_board(Com_Json *entry, const char *fighter, const TrialsScore *board, int rows) {
    Com_Json *kept = Com_JsonArray();
    const Com_Json *before = Com_JsonMember(entry, "scores");
    bool good = kept != nullptr;
    for (size_t i = 0; good && i < Com_JsonSize(before); i++) {
        const Com_Json *value = Com_JsonAt(before, i);
        good = Pack_JsonIs(Com_JsonMember(value, "fighter"), fighter) || Com_JsonAppend(kept, Com_JsonCopy(value));
    }
    for (int i = 0; good && i < rows; i++) {
        good = Com_JsonAppend(kept, dump_score(&board[i], fighter));
    }
    if (!good) {
        Com_JsonFree(kept);
        return MOTECH_ERR_NOMEM;
    }
    return Com_JsonSet(entry, "scores", kept) ? MOTECH_OK : MOTECH_ERR_NOMEM;
}

/**
 * Adds the score of a run in OVER or DONE to the board of its map and first fighter, and keeps a map in DONE as finished.
 * @param save The save.
 * @param run The run.
 * @param when The time.
 * @param rank Receives the place from 0, or -1 below the board.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a run in another phase or MOTECH_ERR_NOMEM.
 */
int PlayerSave_AddScore(PlayerSave *save, const TrialsRun *run, int64_t when, int *rank) {
    const char *map = run->provider->key, *fighter = run->seat[0].kit.fighter;
    const bool done = run->phase == TRIALS_PHASE_DONE;
    TrialsScore board[TRIALS_BOARD_ROWS + 1];

    *rank = -1;
    if (!done && run->phase != TRIALS_PHASE_OVER) {
        return MOTECH_ERR_CONTRACT;
    }
    Com_Json *entry = make_entry(save, "trials", map);
    if (entry == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    if (done && !Com_JsonSet(entry, "done", Com_JsonBool(true))) {
        return MOTECH_ERR_NOMEM;
    }
    int rows = PlayerSave_Board(save, map, fighter, board);
    const TrialsScore own = {.score = run->score, .floor = run->floor, .done = done, .seed = run->seed, .when = when};
    int place = 0;
    while (place < rows && !beats(&own, &board[place])) {
        place++;
    }
    if (place == TRIALS_BOARD_ROWS) {
        return MOTECH_OK;
    }
    memmove(&board[place + 1], &board[place], (size_t)(rows - place) * sizeof board[0]);
    board[place] = own;
    rows = rows < TRIALS_BOARD_ROWS ? rows + 1 : rows;
    const int status = put_board(entry, fighter, board, rows);
    if (status == MOTECH_OK) {
        *rank = place;
    }
    return status;
}
