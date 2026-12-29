/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The reader of data/<pack>/cue-table.json (motech.cues/2). A table is taken whole or refused whole. What it says
 * about a hidden owner is read over.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "motech/status.h"
#include "qcommon/com_json.h"

static const char *const CHARACTER_CUES[] = {"footstep", "jump", "land",   "swim",   "splash", "pain",
                                             "death",    "gib",  "select", "attack", "quip",   nullptr};
static const char QUIP[] = "quip";
static const char *const LEVEL_CUES[] = {"ambient", "water", "door", "lift", "portal", "pickup", "hazard", nullptr};
static const char *const PICKUP_CUES[] = {"pickup", "announce", "respawn", nullptr};
static const char *const WEAPON_CUES[] = {"raise",   "lower",  "fire",   "alt_fire", "reload",  "empty", "charge",
                                          "spin_up", "flight", "impact", "explode",  "pickup",  nullptr};

/** What the table says about one owner of pack.json. */
typedef struct Seen {
    bool listed;
    bool speaks;            /* the entry has a quip */
    S_PackQuip quip;
    uint32_t missing, used; /* one bit for each cue of the owner's list */
} Seen;

typedef struct Reader {
    const S_PackSource *pack;
    S_PackHasFn has;
    void *user;
    char *why;
    size_t capacity;
    Seen *seen; /* one for each owner of the pack */
    int fault;  /* the owner that is read now, -1 between owners */
} Reader;

/**
 * Records why the table is refused, behind the name of its file.
 *
 * @return MOTECH_ERR_FORMAT.
 */
[[gnu::format(printf, 2, 3)]] static int refuse(const Reader *reader, const char *format, ...)
{
    if (reader->why && reader->capacity) {
        const int used = snprintf(reader->why, reader->capacity, "data/%s/cue-table.json: ", reader->pack->id);
        if (used >= 0 && (size_t)used < reader->capacity) {
            va_list arguments;
            va_start(arguments, format);
            (void)vsnprintf(reader->why + used, reader->capacity - (size_t)used, format, arguments);
            va_end(arguments);
        }
    }
    return MOTECH_ERR_FORMAT;
}

/** @return The cue names of an owner kind. */
static const char *const *cue_list(S_CueOwner kind)
{
    if (kind == S_OWNER_PICKUP)
        return PICKUP_CUES;
    if (kind == S_OWNER_WEAPON)
        return WEAPON_CUES;
    return kind == S_OWNER_LEVEL ? LEVEL_CUES : CHARACTER_CUES;
}

/** @return The place of a name in a list that ends in null, or -1. */
static int place(const char *const *list, const char *name)
{
    for (int i = 0; name && list[i]; i++) {
        if (strcmp(list[i], name) == 0)
            return i;
    }
    return -1;
}

bool S_PackCueNamed(S_CueOwner kind, const char *name)
{
    return place(cue_list(kind), name) >= 0;
}

bool S_PackCueVoice(S_CueOwner kind, const char *name)
{
    if (kind != S_OWNER_CHARACTER || !name)
        return false;
    return strcmp(name, "pain") == 0 || strcmp(name, "death") == 0;
}

/** @return The text of a string member that holds no NUL, or null. */
static const char *text_of(const Com_Json *object, const char *key)
{
    size_t length = 0;
    const char *text = Com_JsonGetString(Com_JsonMember(object, key), &length);
    return text && strlen(text) == length ? text : nullptr;
}

/** @return True for an object with no member outside the list. */
static bool only(const Com_Json *object, const char *const *allowed)
{
    if (!Com_JsonIsObject(object))
        return false;
    for (size_t i = 0; i < Com_JsonSize(object); i++) {
        if (place(allowed, Com_JsonKeyAt(object, i, nullptr)) < 0)
            return false;
    }
    return true;
}

/** @return The index in the pack of the owner an {kind, id} object names, or -1. */
static int owner_of(const Reader *reader, const Com_Json *owner)
{
    static const char *const members[] = {"kind", "id", nullptr};
    static const char *const kinds[] = {"character", "level", "pickup", "weapon", nullptr};
    const int kind = place(kinds, text_of(owner, "kind"));
    const char *id = text_of(owner, "id");
    if (!only(owner, members) || kind < 0 || !id)
        return -1;
    for (size_t i = 0; i < reader->pack->owner_count; i++) {
        if ((int)reader->pack->owners[i].kind == kind && strcmp(reader->pack->owners[i].id, id) == 0)
            return (int)i;
    }
    return -1;
}

/** @return True when a member is a number from low to high, which out receives. */
static bool share_of(const Com_Json *object, const char *key, double low, double high, float *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    const double number = Com_JsonIsNumber(value) ? Com_JsonGetNumber(value) : -1.0;
    *out = (float)number;
    return number >= low && number <= high;
}

/** Reads the optional quip of a character. An owner without one never speaks. */
static int read_quip(const Reader *reader, const Com_Json *entry, const S_PackOwner *owner, Seen *seen)
{
    static const char *const members[] = {"chance", "cooldown", nullptr};
    if (!Com_JsonContains(entry, QUIP))
        return MOTECH_OK;
    const Com_Json *quip = Com_JsonMember(entry, QUIP);
    if (owner->kind != S_OWNER_CHARACTER || !only(quip, members) || !share_of(quip, "chance", 0.0, 1.0, &seen->quip.chance) ||
        seen->quip.chance <= 0.0f || !share_of(quip, "cooldown", 0.0, 3600.0, &seen->quip.cooldown))
        return refuse(reader, "owner %s: quip needs a chance over 0 to 1 and a cooldown of 0 to 3600 seconds", owner->id);
    seen->speaks = true;
    return MOTECH_OK;
}

/** Reads the owners array: who is listed and which cues are missing by intent. */
static int read_owners(Reader *reader, const Com_Json *owners)
{
    static const char *const members[] = {"owner", "missing", QUIP, nullptr};
    for (size_t i = 0; i < Com_JsonSize(owners); i++) {
        const Com_Json *entry = Com_JsonAt(owners, i);
        const Com_Json *missing = Com_JsonMember(entry, "missing");
        const int at = owner_of(reader, Com_JsonMember(entry, "owner"));
        if (at >= 0 && reader->pack->owners[at].hidden)
            continue;
        reader->fault = at;
        if (!only(entry, members) || !Com_JsonIsArray(missing) || at < 0)
            return refuse(reader, "owners[%zu] is malformed or names an owner that pack.json does not hold", i);
        const S_PackOwner *owner = &reader->pack->owners[at];
        Seen *seen = &reader->seen[at];
        if (seen->listed)
            return refuse(reader, "owner %s is listed twice", owner->id);
        seen->listed = true;
        const int status = read_quip(reader, entry, owner, seen);
        if (status != MOTECH_OK)
            return status;
        for (size_t j = 0; j < Com_JsonSize(missing); j++) {
            const char *name = Com_JsonGetString(Com_JsonAt(missing, j), nullptr);
            const int cue = place(cue_list(owner->kind), name);
            if (cue < 0 || strcmp(name, QUIP) == 0 || (seen->missing & (1u << (unsigned)cue)))
                return refuse(reader, "owner %s: missing[%zu] is no cue or stands twice", owner->id, j);
            seen->missing |= 1u << (unsigned)cue;
        }
    }
    reader->fault = -1;
    return MOTECH_OK;
}

/** @return True for a path inside audio/<pack>/ with no part that starts with a dot. */
static bool inside(const char *path, const char *pack)
{
    char prefix[sizeof "audio//" + S_CUE_PACK_ID];
    (void)snprintf(prefix, sizeof prefix, "audio/%s/", pack);
    return strncmp(path, prefix, strlen(prefix)) == 0 && !strstr(path, "/.") && !strstr(path, "//") &&
           !strchr(path, '\\') && path[strlen(path) - 1] != '/';
}

/** Reads the row at a place of the document behind the kept rows of this table, whose pick rules it has to share. */
static int read_row(const Reader *reader, const Com_Json *row, size_t at_row, S_PackRow *rows, size_t kept)
{
    S_PackRow *out = &rows[kept];
    static const char *const members[] = {"owner", "cue",        "tag",      "pick",  "path",       "gain",
                                          "falloff", "loop",     "loop_start", "loop_end", "cents", "swing_base",
                                          "swing_reach", nullptr};
    static const char *const tags[] = {"tag_weapon", "tag_muzzle", "tag_head", "tag_chest", "tag_flag", nullptr};
    static const char *const picks[] = {"random", "cycle", nullptr};
    const int at = owner_of(reader, Com_JsonMember(row, "owner"));
    if (!only(row, members) || at < 0 || !reader->seen[at].listed)
        return refuse(reader, "cues[%zu] is malformed or its owner has no entry in owners", at_row);
    const S_PackOwner *owner = &reader->pack->owners[at];
    const int cue = place(cue_list(owner->kind), text_of(row, "cue"));
    if (cue < 0)
        return refuse(reader, "owner %s: cues[%zu] names no cue of its kind", owner->id, at_row);
    const char *name = cue_list(owner->kind)[cue];
    const int pick = place(picks, text_of(row, "pick"));
    const char *bad = S_CuesReadSound(row, &out->cue);
    if (!bad)
        bad = S_CuesReadCue(row, &out->cue);
    if (!bad && out->cue.gain > 4.0f)
        bad = "gain";
    if (!bad && pick < 0)
        bad = "pick";
    if (!bad && Com_JsonContains(row, "tag") && place(tags, text_of(row, "tag")) < 0)
        bad = "tag";
    if (bad)
        return refuse(reader, "owner %s, cue %s: %s is missing or out of range", owner->id, name, bad);
    if (!inside(out->cue.path, reader->pack->id))
        return refuse(reader, "owner %s, cue %s: %s is outside audio/%s/", owner->id, name, out->cue.path,
                      reader->pack->id);
    if (reader->has && !reader->has(reader->user, out->cue.path))
        return refuse(reader, "owner %s, cue %s: %s is not there", owner->id, name, out->cue.path);
    for (size_t i = 0; i < kept; i++) {
        if (rows[i].kind == owner->kind && rows[i].name == name && strcmp(rows[i].owner, owner->id) == 0 &&
            rows[i].cycle != (pick == 1))
            return refuse(reader, "owner %s, cue %s has two pick rules", owner->id, name);
    }
    (void)snprintf(out->pack, sizeof out->pack, "%s", reader->pack->id);
    (void)snprintf(out->owner, sizeof out->owner, "%s", owner->id);
    out->kind = owner->kind;
    out->name = name;
    out->cycle = pick == 1;
    if (strcmp(name, QUIP) == 0)
        out->quip = reader->seen[at].quip;
    reader->seen[at].used |= 1u << (unsigned)cue;
    return MOTECH_OK;
}

/** Every owner of pack.json has an entry, and each of its cues is in the rows or in missing, never in both. The quip is
 * optional: it has rows when the entry of its owner says how often, and only then. */
static int covered(Reader *reader)
{
    for (size_t i = 0; i < reader->pack->owner_count; i++) {
        const S_PackOwner *owner = &reader->pack->owners[i];
        const Seen *seen = &reader->seen[i];
        if (owner->hidden)
            continue;
        reader->fault = (int)i;
        if (!seen->listed)
            return refuse(reader, "owner %s has no entry", owner->id);
        const char *const *list = cue_list(owner->kind);
        for (int cue = 0; list[cue]; cue++) {
            const bool used = seen->used & (1u << (unsigned)cue);
            if (strcmp(list[cue], QUIP) == 0) {
                if (used != seen->speaks)
                    return refuse(reader, "owner %s, cue quip %s", owner->id,
                                  used ? "has rows and no chance and cooldown" : "has a chance and cooldown and no rows");
                continue;
            }
            if (used == (bool)(seen->missing & (1u << (unsigned)cue)))
                return refuse(reader, "owner %s, cue %s is %s", owner->id, list[cue],
                              used ? "in cues and in missing" : "in neither cues nor missing");
        }
    }
    reader->fault = -1;
    return MOTECH_OK;
}

/** Reads a parsed table and appends its rows. */
static int read_table(Reader *reader, const Com_Json *doc, S_PackTable *table)
{
    static const char *const members[] = {"schema", "pack", "owners", "cues", nullptr};
    const char *schema = text_of(doc, "schema");
    const char *id = text_of(doc, "pack");
    const Com_Json *owners = Com_JsonMember(doc, "owners");
    const Com_Json *cues = Com_JsonMember(doc, "cues");
    if (!only(doc, members) || !schema || strcmp(schema, "motech.cues/2") != 0 || !id ||
        strcmp(id, reader->pack->id) != 0 || !Com_JsonIsArray(owners) || !Com_JsonIsArray(cues))
        return refuse(reader, "not a motech.cues/2 table of this pack. Make the pack again");
    int status = read_owners(reader, owners);
    if (status != MOTECH_OK)
        return status;
    const size_t added = Com_JsonSize(cues);
    if (added) {
        S_PackRow *rows = realloc(table->rows, (table->count + added) * sizeof *rows);
        if (!rows)
            return MOTECH_ERR_NOMEM;
        table->rows = rows;
    }
    size_t kept = 0;
    for (size_t i = 0; i < added; i++) {
        const Com_Json *row = Com_JsonAt(cues, i);
        const int at = owner_of(reader, Com_JsonMember(row, "owner"));
        if (at >= 0 && reader->pack->owners[at].hidden)
            continue;
        reader->fault = at;
        table->rows[table->count + kept] = (S_PackRow){.cue.id = S_CUE_PACK_FIRST + (uint32_t)(table->count + kept)};
        status = read_row(reader, row, i, table->rows + table->count, kept);
        if (status != MOTECH_OK)
            return status;
        kept++;
    }
    reader->fault = -1;
    status = covered(reader);
    if (status == MOTECH_OK)
        table->count += kept; /* only now do the rows count, so a refusal leaves the table as it was */
    return status;
}

/** Reads one document into a table. The reader holds the pack and where the reason goes, and receives the owner at fault. */
static int read_document(Reader *reader, const char *json, size_t size, S_PackTable *table)
{
    const S_PackSource *pack = reader->pack;
    reader->fault = -1;
    if (reader->why && reader->capacity)
        reader->why[0] = '\0';
    if (!json || !pack || !pack->id || (pack->owner_count && !pack->owners) || !table)
        return MOTECH_ERR_INVALID;
    reader->seen = calloc(pack->owner_count + 1, sizeof *reader->seen);
    if (!reader->seen)
        return MOTECH_ERR_NOMEM;
    Com_Json *doc = Com_JsonParse(json, size);
    const int status = read_table(reader, doc, table);
    Com_JsonFree(doc);
    free(reader->seen);
    reader->seen = nullptr;
    return status;
}

int S_PackCuesAdd(const char *json, size_t size, const S_PackSource *pack, S_PackHasFn has, void *user, S_PackTable *table,
                  char *why, size_t capacity)
{
    Reader reader = {.pack = pack, .has = has, .user = user, .why = why, .capacity = capacity};
    return read_document(&reader, json, size, table);
}

int S_PackCuesCheck(const char *json, size_t size, const S_PackSource *pack, S_PackHasFn has, void *user, char *why,
                    size_t capacity, int *fault)
{
    if (!has || !fault)
        return MOTECH_ERR_INVALID;
    S_PackTable table = {0};
    Reader reader = {.pack = pack, .has = has, .user = user, .why = why, .capacity = capacity};
    const int status = read_document(&reader, json, size, &table);
    *fault = reader.fault;
    S_PackCuesFree(&table);
    return status;
}

void S_PackCuesFree(S_PackTable *table)
{
    free(table->rows);
    *table = (S_PackTable){0};
}
