/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sounds of a pack, data/<pack>/cues.json. MoTech reads the table. This holds it against the owners that pack.json
 * names and the files of the pack. A table is taken whole or refused whole. What it says about a hidden owner is read over.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "motech/pack_cues.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

constexpr size_t REASON_BYTES = 512; /* a reason of MoTech, or a path with its owner and its cue */

/* The cues of each kind of owner. The lines that a character may speak stand last. */
static const char *const CHARACTER_CUES[] = {"footstep", "jump", "land",   "swim",   "splash", "pain",
                                             "death",    "gib",  "select", "attack", "quip",   "enemy_spot"};
static const char *const LEVEL_CUES[] = {"ambient", "water", "door", "lift", "portal", "pickup", "hazard"};
static const char *const PICKUP_CUES[] = {"pickup", "announce", "respawn"};
static const char *const WEAPON_CUES[] = {"raise",   "lower",  "fire",   "alt_fire", "reload",  "empty",
                                          "charge",  "spin_up", "flight", "impact",   "explode", "pickup"};
constexpr size_t SPOKEN_CUES = 2; /* quip and enemy_spot */

#define NAMES(list) (sizeof(list) / sizeof(list)[0])
static const MoTechCueKind KINDS[] = {
    [S_OWNER_CHARACTER] = {"character", CHARACTER_CUES, NAMES(CHARACTER_CUES), NAMES(CHARACTER_CUES) - SPOKEN_CUES},
    [S_OWNER_LEVEL] = {"level", LEVEL_CUES, NAMES(LEVEL_CUES), NAMES(LEVEL_CUES)},
    [S_OWNER_PICKUP] = {"pickup", PICKUP_CUES, NAMES(PICKUP_CUES), NAMES(PICKUP_CUES)},
    [S_OWNER_WEAPON] = {"weapon", WEAPON_CUES, NAMES(WEAPON_CUES), NAMES(WEAPON_CUES)},
};

static_assert(S_CUE_PATH >= MOTECH_CUE_PATH_MAX, "a cue holds every path that a table may name");
static_assert(S_FALLOFF_COUNT == 5, "the falloffs of motech.cues/1, 0 to 4");

typedef struct Reader {
    const S_PackSource *pack;
    S_PackHasFn has;
    void *user;
    char *why;
    size_t capacity;
    MoTechCueTable read; /* what MoTech read */
    int fault;           /* the owner that is checked now, -1 between owners */
} Reader;

/**
 * Records why the table is refused, behind the name of its file.
 *
 * @return MOTECH_ERR_FORMAT.
 */
[[gnu::format(printf, 2, 3)]] static int refuse(const Reader *reader, const char *format, ...)
{
    char reason[REASON_BYTES];
    va_list arguments;
    va_start(arguments, format);
    if (vsnprintf(reason, sizeof reason, format, arguments) < 0)
        reason[0] = '\0';
    va_end(arguments);
    if (reader->why)
        Com_Text(reader->why, reader->capacity, "data/%s/cues.json: %s", reader->pack->id, reason);
    return MOTECH_ERR_FORMAT;
}

bool S_PackCueNamed(S_CueOwner kind, const char *name)
{
    for (size_t i = 0; name && i < KINDS[kind].cue_count; i++) {
        if (strcmp(KINDS[kind].cues[i], name) == 0)
            return true;
    }
    return false;
}

bool S_PackCueVoice(S_CueOwner kind, const char *name)
{
    static const char *const voiced[] = {"pain", "death", "enemy_spot", "quip", "attack", "select"};
    for (size_t i = 0; kind == S_OWNER_CHARACTER && name && i < NAMES(voiced); i++) {
        if (strcmp(voiced[i], name) == 0)
            return true;
    }
    return false;
}

/** @return The place in the pack of an owner that the table names, or -1. */
static int place_of(const S_PackSource *pack, const MoTechCueOwner *owner)
{
    for (size_t i = 0; i < pack->owner_count; i++) {
        if (pack->owners[i].kind == owner->kind && strcmp(pack->owners[i].id, owner->id) == 0)
            return (int)i;
    }
    return -1;
}

/** Checks that the files of an owner are there. */
static int check_files(const Reader *reader, const S_PackOwner *owner)
{
    for (size_t i = 0; i < reader->read.row_count; i++) {
        const MoTechCueRow *row = &reader->read.rows[i];
        const MoTechCueOwner *entry = &reader->read.owners[row->owner];
        const bool own = entry->kind == owner->kind && strcmp(entry->id, owner->id) == 0;
        if (own && !reader->has(reader->user, row->path))
            return refuse(reader, "owner %s, cue %s: %s is not there", owner->id, KINDS[owner->kind].cues[row->cue], row->path);
    }
    return MOTECH_OK;
}

/** Checks that the table answers for one owner of the pack. A missing file is the first thing that its author has to know. */
static int check_owner(const Reader *reader, const S_PackOwner *owner)
{
    const int status = reader->has ? check_files(reader, owner) : MOTECH_OK;
    if (status != MOTECH_OK)
        return status;
    const char *fault = motech_pack_cues_fault(&reader->read, owner->kind, owner->id);
    if (fault)
        return refuse(reader, "%s", fault);
    if (!motech_pack_cues_owner(&reader->read, owner->kind, owner->id))
        return refuse(reader, "owner %s has no entry", owner->id);
    return MOTECH_OK;
}

/** Checks that the table and pack.json name the same owners and that each one that is not hidden is answered for. */
static int check_owners(Reader *reader)
{
    const S_PackSource *pack = reader->pack;
    for (size_t i = 0; i < reader->read.owner_count; i++) {
        if (place_of(pack, &reader->read.owners[i]) < 0)
            return refuse(reader, "owners[%zu] names an owner that pack.json does not hold", i);
    }
    for (size_t i = 0; i < pack->owner_count; i++) {
        reader->fault = (int)i;
        const int status = pack->owners[i].hidden ? MOTECH_OK : check_owner(reader, &pack->owners[i]);
        if (status != MOTECH_OK)
            return status;
    }
    reader->fault = -1;
    return MOTECH_OK;
}

/** @return The row of the game for a row of the table. */
static S_PackRow row_of(const Reader *reader, const MoTechCueRow *row)
{
    const MoTechCueOwner *owner = &reader->read.owners[row->owner];
    const MoTechCueKind *kind = &KINDS[owner->kind];
    S_PackRow out = {
        .cue = {.gain = row->gain,
                .loop = row->loop,
                .loop_start = row->loop_start,
                .loop_end = row->loop_end,
                .cents = row->cents,
                .swing_base = row->swing_base,
                .swing_reach = row->swing_reach,
                .falloff = (S_CueFalloff)row->falloff},
        .kind = (S_CueOwner)owner->kind,
        .name = kind->cues[row->cue],
        .cycle = row->in_turn,
    };
    Com_Text(out.cue.path, sizeof out.cue.path, "%s", row->path);
    Com_Text(out.pack, sizeof out.pack, "%s", reader->pack->id);
    Com_Text(out.owner, sizeof out.owner, "%s", owner->id);
    if (row->cue >= kind->required)
        out.quip = (S_PackQuip){owner->chance, owner->cooldown};
    return out;
}

/** Appends the rows of the owners that are not hidden, in file order. */
static int take_rows(const Reader *reader, S_PackTable *table)
{
    if (reader->read.row_count == 0)
        return MOTECH_OK;
    S_PackRow *rows = realloc(table->rows, (table->count + reader->read.row_count) * sizeof *rows);
    if (!rows)
        return MOTECH_ERR_NOMEM;
    table->rows = rows;
    for (size_t i = 0; i < reader->read.row_count; i++) {
        const MoTechCueRow *row = &reader->read.rows[i];
        const int at = place_of(reader->pack, &reader->read.owners[row->owner]);
        if (at < 0 || reader->pack->owners[at].hidden)
            continue;
        rows[table->count] = row_of(reader, row);
        rows[table->count].cue.id = S_CUE_PACK_FIRST + (uint32_t)table->count;
        table->count++;
    }
    return MOTECH_OK;
}

/** Reads one document into a table. The reader holds the pack and where the reason goes, and receives the owner at fault. */
static int read_document(Reader *reader, const char *json, size_t size, S_PackTable *table)
{
    const S_PackSource *pack = reader->pack;
    reader->fault = -1;
    if (reader->why && reader->capacity)
        reader->why[0] = '\0';
    if (!json || !pack || !table)
        return MOTECH_ERR_INVALID;
    const bool unlisted = pack->owner_count && !pack->owners;
    if (!pack->id || unlisted)
        return MOTECH_ERR_INVALID;
    const MoTechCueSource source = {json, size, pack->id, KINDS, NAMES(KINDS)};
    MoTechPackFault fault = {0};
    int status = motech_pack_cues_read(&source, &reader->read, &fault);
    if (status == MOTECH_ERR_NOMEM)
        return status;
    if (status != MOTECH_OK)
        return refuse(reader, "%s", fault.text[0] ? fault.text : motech_status_name(status));
    status = check_owners(reader);
    if (status == MOTECH_OK)
        status = take_rows(reader, table);
    motech_pack_cues_free(&reader->read);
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
