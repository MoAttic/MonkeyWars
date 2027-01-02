/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_cues.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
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
        Com_Text(why, capacity, "%s[%zu].%s %s", array, index, field, problem);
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
    if (x < y)
        return -1;
    return x > y ? 1 : 0;
}

/**
 * Reads one whole number of a row.
 *
 * @param row The row.
 * @param field The member name.
 * @param low The least value.
 * @param high The greatest value.
 * @param out Receives the value.
 * @return True when the member is an integer inside the range.
 */
static bool read_integer(const Com_Json *row, const char *field, int64_t low, int64_t high, int64_t *out)
{
    const Com_Json *member = Com_JsonMember(row, field);
    if (!Com_JsonIsInteger(member))
        return false;
    /* a number past INT64_MAX wraps negative as an integer, so the range is checked on the number as written */
    const double number = Com_JsonGetNumber(member);
    if (number < (double)low || number > (double)high)
        return false;
    *out = Com_JsonGetInteger(member);
    return true;
}

/**
 * Tells whether a member is a gain: a number from 0 that a float holds.
 *
 * @param gain The member.
 * @return True for a usable gain.
 */
static bool gain_usable(const Com_Json *gain)
{
    if (!Com_JsonIsNumber(gain))
        return false;
    const double value = Com_JsonGetNumber(gain);
    return isfinite(value) && value >= 0.0 && value <= (double)FLT_MAX;
}

/**
 * Reads the path, gain and loop flag of a row.
 *
 * @param row The row.
 * @param out Receives the three members.
 * @return Null, or the name of the first member that is missing or out of range.
 */
static const char *read_sound(const Com_Json *row, S_Cue *out)
{
    const Com_Json *path = Com_JsonMember(row, "path");
    const Com_Json *gain = Com_JsonMember(row, "gain");
    const Com_Json *loop = Com_JsonMember(row, "loop");
    if (!Com_JsonIsString(path))
        return "path";
    size_t length = 0;
    const char *text = Com_JsonGetString(path, &length);
    if (length == 0 || length >= S_CUE_PATH || strlen(text) != length)
        return "path";
    if (!gain_usable(gain))
        return "gain";
    if (!Com_JsonIsBool(loop))
        return "loop";
    memcpy(out->path, text, length + 1);
    out->gain = (float)Com_JsonGetNumber(gain);
    out->loop = Com_JsonGetBool(loop);
    return nullptr;
}

/**
 * Reads the loop points, pitch and falloff of a sound cue, after read_sound.
 *
 * @param row The row.
 * @param cue Receives the members.
 * @return Null, or the name of the first member that is missing or out of range.
 */
static const char *read_cue(const Com_Json *row, S_Cue *cue)
{
    int64_t start, end, cents, base, reach, falloff;
    if (!read_integer(row, "loop_start", 0, UINT32_MAX, &start))
        return "loop_start";
    if (!read_integer(row, "loop_end", 0, UINT32_MAX, &end))
        return "loop_end";
    if (cue->loop && end <= start)
        return "loop_end";
    if (!read_integer(row, "cents", INT16_MIN, INT16_MAX, &cents))
        return "cents";
    if (!read_integer(row, "swing_base", INT16_MIN, INT16_MAX, &base))
        return "swing_base";
    if (!read_integer(row, "swing_reach", INT16_MIN, INT16_MAX, &reach))
        return "swing_reach";
    if (!read_integer(row, "falloff", 0, S_FALLOFF_COUNT - 1, &falloff))
        return "falloff";
    cue->loop_start = (uint32_t)start;
    cue->loop_end = (uint32_t)end;
    cue->cents = (int32_t)cents;
    cue->swing_base = (int32_t)base;
    cue->swing_reach = (int32_t)reach;
    cue->falloff = (S_CueFalloff)falloff;
    return nullptr;
}

/**
 * Reads the members only a cue of the cartridge's table has.
 *
 * @param row The row.
 * @param cue The cue.
 * @return Null, or the name of the first member that is missing or out of range.
 */
static const char *read_cartridge_cue(const Com_Json *row, S_Cue *cue)
{
    int64_t release, priority;
    const char *bad = read_cue(row, cue);
    if (bad)
        return bad;
    if (!read_integer(row, "release_us", 0, S_CUE_RELEASE_MOST_US, &release))
        return "release_us";
    cue->release_us = (uint32_t)release;
    if (!read_integer(row, "priority", 0, UINT8_MAX, &priority))
        return "priority";
    cue->priority = (uint8_t)priority;
    return nullptr;
}

/**
 * Reads the members only a music track has.
 *
 * @param row The row.
 * @param track The track.
 * @return Null, or the name of the first member that is missing or out of range.
 */
static const char *read_track(const Com_Json *row, S_Cue *track)
{
    int64_t fade;
    if (!read_integer(row, "fade_ms", 0, UINT32_MAX, &fade))
        return "fade_ms";
    track->fade_ms = (uint32_t)fade;
    return nullptr;
}

/**
 * Reads one row of an array.
 *
 * @param row The row.
 * @param name The array member name.
 * @param index The row index.
 * @param extra Reads the members only this kind of row has.
 * @param out Receives the row.
 * @param why Receives the problem text.
 * @param capacity The size of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int read_row(const Com_Json *row, const char *name, size_t index, const char *(*extra)(const Com_Json *, S_Cue *),
                    S_Cue *out, char *why, size_t capacity)
{
    const Com_Json *id = Com_JsonMember(row, "id");
    if (!Com_JsonIsObject(row))
        return fail(why, capacity, name, index, "row", "is not an object");
    if (!Com_JsonIsInteger(id) || Com_JsonGetInteger(id) < 0 || Com_JsonGetInteger(id) >= S_CUE_PACK_FIRST)
        return fail(why, capacity, name, index, "id", "is not below the pack numbers");
    out->id = (uint32_t)Com_JsonGetInteger(id);
    const char *bad = read_sound(row, out);
    if (!bad)
        bad = extra(row, out);
    if (bad)
        return fail(why, capacity, name, index, bad, "is missing or out of range");
    return MOTECH_OK;
}

/**
 * Sorts rows by id and refuses an id that is listed twice.
 *
 * @param rows The rows.
 * @param count The row count.
 * @param name The array member name.
 * @param why Receives the problem text.
 * @param capacity The size of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int sort_rows(S_Cue *rows, size_t count, const char *name, char *why, size_t capacity)
{
    if (count > 1)
        qsort(rows, count, sizeof *rows, by_id);
    for (size_t i = 1; i < count; i++) {
        if (rows[i].id == rows[i - 1].id) {
            if (why && capacity)
                Com_Text(why, capacity, "%s id %u is listed twice", name, (unsigned)rows[i].id);
            return MOTECH_ERR_FORMAT;
        }
    }
    return MOTECH_OK;
}

/**
 * Reads one array of rows.
 *
 * @param doc The document object.
 * @param name The array member name.
 * @param extra Reads the members only this kind of row has.
 * @param rows Receives the sorted rows.
 * @param count Receives the row count.
 * @param why Receives the problem text.
 * @param capacity The size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_rows(const Com_Json *doc, const char *name, const char *(*extra)(const Com_Json *, S_Cue *), S_Cue **rows,
                     size_t *count, char *why, size_t capacity)
{
    const Com_Json *array = Com_JsonMember(doc, name);
    if (!Com_JsonIsArray(array)) {
        if (why && capacity)
            Com_Text(why, capacity, "%s is missing or not an array", name);
        return MOTECH_ERR_FORMAT;
    }
    const size_t n = Com_JsonSize(array);
    S_Cue *out = n ? calloc(n, sizeof *out) : nullptr;
    if (n && !out)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < n; i++) {
        const Com_Json *row = Com_JsonAt(array, i);
        const int rc = read_row(row, name, i, extra, &out[i], why, capacity);
        if (rc != MOTECH_OK) {
            free(out);
            return rc;
        }
    }
    const int sorted = sort_rows(out, n, name, why, capacity);
    if (sorted != MOTECH_OK) {
        free(out);
        return sorted;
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
            Com_Text(why, capacity, "the document is not one JSON object");
        return MOTECH_ERR_FORMAT;
    }
    S_CueTable table = {0};
    int rc = read_rows(doc, "cues", read_cartridge_cue, &table.cues, &table.cue_count, why, capacity);
    if (rc == MOTECH_OK)
        rc = read_rows(doc, "tracks", read_track, &table.tracks, &table.track_count, why, capacity);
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
 * Tells whether the game asks for a sound id that no cartridge has.
 *
 * @param id The cue id.
 * @return True for one of the listed ids.
 */
bool S_CuesAbsent(uint32_t id)
{
    static const uint32_t absent[] = {0,    1,    350,  351,  352,  353,  354,  355,  356,
                                      357,  358,  359,  360,  361,  362,  416,  420,  454,
                                      513,  540,  552,  810,  905,  1032, 1120, 1610, 1622,
                                      1840, 1930, 2423, 2510, 2524, 2622, 2960, 2995, 3120, 3130, 6805, 6815};
    for (size_t i = 0; i < sizeof absent / sizeof absent[0]; i++) {
        if (absent[i] == id)
            return true;
    }
    return false;
}

bool S_CuesVoice(uint32_t id)
{
    return id >= 5000 && id < 7000;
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
