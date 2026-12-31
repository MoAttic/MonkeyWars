/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of camera-tour.json and the flight between its keys. */
#include "level/level_tour.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "level/level_build.h"
#include "qcommon/com_json.h"

/** One key, its points already in game units. */
typedef struct TourKey {
    float seconds, eye[3], target[3];
} TourKey;

struct LevelTour {
    bool loop;
    size_t count;
    TourKey keys[];
};

/**
 * Reads three finite metres as game units.
 * @param value The array.
 * @param out Receives the point.
 * @return True when the value is such an array.
 */
static bool point(const Com_Json *value, float out[3]) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 3)
        return false;
    float metres[3];
    for (size_t i = 0; i < 3; ++i) {
        const Com_Json *item = Com_JsonAt(value, i);
        metres[i] = (float)Com_JsonGetNumber(item);
        if (!Com_JsonIsNumber(item))
            return false;
    }
    Level_ToUnits(metres, out);
    return isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]);
}

/** True for the JSON value true. */
static bool is_true(const Com_Json *value) {
    return Com_JsonIsBool(value) && Com_JsonGetBool(value);
}

/** Whether the time of key i does not follow the keys before it: the first is at 0, a cut keeps the time. */
static bool time_breaks(const TourKey *key, size_t i, bool cut) {
    if (i == 0)
        return cut || key->seconds != 0.0f;
    return cut ? key->seconds != key[-1].seconds : key->seconds <= key[-1].seconds;
}

/**
 * Reads the keys into a tour of the right size and checks that time runs forward.
 * @param keys The key array.
 * @param tour Receives the keys.
 * @return Null, or why the keys are refused.
 */
static const char *read_keys(const Com_Json *keys, LevelTour *tour) {
    for (size_t i = 0; i < tour->count; ++i) {
        const Com_Json *value = Com_JsonAt(keys, i);
        const Com_Json *seconds = Com_JsonMember(value, "seconds");
        const Com_Json *cut = Com_JsonMember(value, "cut");
        TourKey *key = &tour->keys[i];
        if (cut && !is_true(cut))
            return "cut is not true";
        const bool timed = Com_JsonSize(value) == (cut ? 4u : 3u) && Com_JsonIsNumber(seconds);
        const bool placed = timed && point(Com_JsonMember(value, "position"), key->eye) &&
                            point(Com_JsonMember(value, "target"), key->target);
        if (!placed)
            return "a key is not seconds, position, target and at most cut";
        key->seconds = (float)Com_JsonGetNumber(seconds);
        if (!isfinite(key->seconds))
            return "seconds is not finite";
        if (time_breaks(key, i, cut != nullptr))
            return "the keys start at 0, go forward and a cut keeps the seconds before it";
    }
    return tour->keys[tour->count - 1].seconds > 0.0f ? nullptr : "the tour takes no time";
}

const char *LevelTour_Read(const Com_Json *doc, LevelTour **out, int *status) {
    const char *schema = Com_JsonGetString(Com_JsonMember(doc, "schema"), nullptr);
    const Com_Json *loop = Com_JsonMember(doc, "loop");
    const Com_Json *keys = Com_JsonMember(doc, "keys");
    *status = MOTECH_ERR_FORMAT;
    const bool named = Com_JsonSize(doc) == 3 && schema && strcmp(schema, "motech.camera-tour/1") == 0;
    const bool listed = named && Com_JsonIsBool(loop) && Com_JsonIsArray(keys);
    if (!listed || Com_JsonSize(keys) < 2)
        return "not a motech.camera-tour/1 document with loop and two keys or more";
    const size_t count = Com_JsonSize(keys);
    LevelTour *tour = malloc(sizeof *tour + count * sizeof tour->keys[0]);
    if (!tour) {
        *status = MOTECH_ERR_NOMEM;
        return "out of memory";
    }
    tour->loop = Com_JsonGetBool(loop);
    tour->count = count;
    const char *reason = read_keys(keys, tour);
    if (reason)
        free(tour);
    else
        *out = tour;
    return reason;
}

/** Says why the tour of a path is refused. */
static void refuse(char *why, size_t capacity, const char *where, const char *reason) {
    if (snprintf(why, capacity, "%s: %s", where, reason) < 0 && capacity)
        why[0] = '\0';
}

int LevelTour_Load(MoTechVfs *vfs, const char *directory, LevelTour **out, char *why, size_t capacity) {
    char path[192];
    *out = nullptr;
    if (snprintf(path, sizeof path, "%s/camera-tour.json", directory) >= (int)sizeof path) {
        refuse(why, capacity, directory, "the path is too long");
        return MOTECH_ERR_INVALID;
    }
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status == MOTECH_ERR_NOT_FOUND)
        return MOTECH_OK;
    if (status != MOTECH_OK) {
        refuse(why, capacity, path, "cannot be read");
        return status;
    }
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(bytes, size) : nullptr;
    motech_vfs_free(bytes);
    const char *reason = LevelTour_Read(doc, out, &status);
    Com_JsonFree(doc);
    if (!reason)
        return MOTECH_OK;
    refuse(why, capacity, path, reason);
    return status;
}

bool LevelTour_At(const LevelTour *tour, float seconds, float eye[3], float target[3]) {
    const float end = LevelTour_Seconds(tour);
    float time = seconds > 0.0f ? seconds : 0.0f;
    if (time > end) {
        if (!tour->loop)
            return false;
        time = fmodf(time, end);
    }
    /* The last key that has started. Past a cut it is the cut key, so no flight ever spans a jump. */
    size_t at = 0;
    while (at + 1 < tour->count && tour->keys[at + 1].seconds <= time)
        ++at;
    const TourKey *from = &tour->keys[at];
    const TourKey *to = at + 1 < tour->count ? from + 1 : from;
    const float span = to->seconds - from->seconds;
    const float mix = span > 0.0f ? (time - from->seconds) / span : 0.0f;
    for (int i = 0; i < 3; ++i) {
        eye[i] = from->eye[i] + (to->eye[i] - from->eye[i]) * mix;
        target[i] = from->target[i] + (to->target[i] - from->target[i]) * mix;
    }
    return true;
}

void LevelTour_Free(LevelTour *tour) { free(tour); }

float LevelTour_Seconds(const LevelTour *tour) { return tour->keys[tour->count - 1].seconds; }

bool LevelTour_Loops(const LevelTour *tour) { return tour->loop; }
