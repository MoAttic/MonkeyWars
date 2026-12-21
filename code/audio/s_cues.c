/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_cues.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_json.h"

/**
 * Records the first problem of a parse.
 *
 * @param why The destination, may be null.
 * @param capacity The destination size.
 * @param array The array name.
 * @param index The row index.
 * @param field The field name.
 * @param problem What is wrong.
 * @return MOTECH_ERR_FORMAT.
 */
static int fail(char *why, size_t capacity, const char *array, size_t index, const char *field, const char *problem)
{
    if (why && capacity)
        (void)snprintf(why, capacity, "%s[%zu].%s %s", array, index, field, problem);
    return MOTECH_ERR_FORMAT;
}

/**
 * Orders rows by id.
 *
 * @param a The first row.
 * @param b The second row.
 * @return Below 0, 0 or above 0.
 */
static int by_id(const void *a, const void *b)
{
    const uint32_t x = ((const S_Cue *)a)->id;
    const uint32_t y = ((const S_Cue *)b)->id;
    return x < y ? -1 : (x > y ? 1 : 0);
}

/**
 * Reads one array of rows.
 *
 * @param doc The document object.
 * @param name The array member name.
 * @param rows Receives the sorted rows.
 * @param count Receives the row count.
 * @param why Receives the problem text.
 * @param capacity The size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_rows(const Com_Json *doc, const char *name, S_Cue **rows, size_t *count, char *why, size_t capacity)
{
    const Com_Json *array = Com_JsonMember(doc, name);
    if (!Com_JsonIsArray(array)) {
        if (why && capacity)
            (void)snprintf(why, capacity, "%s is missing or not an array", name);
        return MOTECH_ERR_FORMAT;
    }
    const size_t n = Com_JsonSize(array);
    S_Cue *out = n ? calloc(n, sizeof *out) : nullptr;
    if (n && !out)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < n; i++) {
        const Com_Json *row = Com_JsonAt(array, i);
        const Com_Json *id = Com_JsonMember(row, "id");
        const Com_Json *path = Com_JsonMember(row, "path");
        const Com_Json *gain = Com_JsonMember(row, "gain");
        const Com_Json *loop = Com_JsonMember(row, "loop");
        int rc = MOTECH_OK;
        if (!Com_JsonIsObject(row))
            rc = fail(why, capacity, name, i, "row", "is not an object");
        else if (!Com_JsonIsInteger(id) || Com_JsonGetInteger(id) < 0 || Com_JsonGetInteger(id) > UINT32_MAX)
            rc = fail(why, capacity, name, i, "id", "is not a uint32");
        else if (!Com_JsonIsString(path))
            rc = fail(why, capacity, name, i, "path", "is not a string");
        else if (!Com_JsonIsNumber(gain) || !isfinite(Com_JsonGetNumber(gain)) || Com_JsonGetNumber(gain) < 0.0)
            rc = fail(why, capacity, name, i, "gain", "is not a number of 0 or more");
        else if (!Com_JsonIsBool(loop))
            rc = fail(why, capacity, name, i, "loop", "is not a bool");
        if (rc == MOTECH_OK) {
            size_t length = 0;
            const char *text = Com_JsonGetString(path, &length);
            if (length == 0 || length >= S_CUE_PATH || strlen(text) != length)
                rc = fail(why, capacity, name, i, "path", "is empty, holds a NUL or does not fit");
            else
                memcpy(out[i].path, text, length + 1);
        }
        if (rc != MOTECH_OK) {
            free(out);
            return rc;
        }
        out[i].id = (uint32_t)Com_JsonGetInteger(id);
        out[i].gain = (float)Com_JsonGetNumber(gain);
        out[i].loop = Com_JsonGetBool(loop);
    }
    qsort(out, n, sizeof *out, by_id);
    for (size_t i = 1; i < n; i++) {
        if (out[i].id == out[i - 1].id) {
            if (why && capacity)
                (void)snprintf(why, capacity, "%s id %u is listed twice", name, (unsigned)out[i].id);
            free(out);
            return MOTECH_ERR_FORMAT;
        }
    }
    *rows = out;
    *count = n;
    return MOTECH_OK;
}

/**
 * Parses cues.json.
 *
 * @param json The document bytes.
 * @param length The byte count.
 * @param out Receives the table.
 * @param why Receives the problem text.
 * @param capacity The size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_CuesParse(const char *json, size_t length, S_CueTable *out, char *why, size_t capacity)
{
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = (S_CueTable){0};
    if (why && capacity)
        why[0] = '\0';
    if (!json)
        return MOTECH_ERR_INVALID;
    Com_Json *doc = Com_JsonParse(json, length);
    if (!doc || !Com_JsonIsObject(doc)) {
        Com_JsonFree(doc);
        if (why && capacity)
            (void)snprintf(why, capacity, "the document is not one JSON object");
        return MOTECH_ERR_FORMAT;
    }
    S_CueTable table = {0};
    int rc = read_rows(doc, "cues", &table.cues, &table.cue_count, why, capacity);
    if (rc == MOTECH_OK)
        rc = read_rows(doc, "tracks", &table.tracks, &table.track_count, why, capacity);
    Com_JsonFree(doc);
    if (rc != MOTECH_OK) {
        S_CuesFree(&table);
        return rc;
    }
    *out = table;
    return MOTECH_OK;
}

/**
 * Binary search over rows sorted by id.
 *
 * @param rows The rows.
 * @param count The row count.
 * @param id The id.
 * @return The row or null.
 */
static const S_Cue *find(const S_Cue *rows, size_t count, uint32_t id)
{
    size_t lo = 0;
    size_t hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (rows[mid].id == id)
            return &rows[mid];
        if (rows[mid].id < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

/**
 * Finds a sound cue.
 *
 * @param table The table.
 * @param id The cue id.
 * @return The row or null.
 */
const S_Cue *S_CuesCue(const S_CueTable *table, uint32_t id)
{
    return table ? find(table->cues, table->cue_count, id) : nullptr;
}

/**
 * Finds a music track.
 *
 * @param table The table.
 * @param id The track id.
 * @return The row or null.
 */
const S_Cue *S_CuesTrack(const S_CueTable *table, uint32_t id)
{
    return table ? find(table->tracks, table->track_count, id) : nullptr;
}

/**
 * Releases a table.
 *
 * @param table The table, may be null.
 */
void S_CuesFree(S_CueTable *table)
{
    if (!table)
        return;
    free(table->cues);
    free(table->tracks);
    *table = (S_CueTable){0};
}
