/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of motech.sky/1. */
#include "assets/pack_sky.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_json.h"

/** Notes why a document is refused. Always MOTECH_ERR_FORMAT, so a check can return it. */
static int refuse(Pack_Sky *out, char *why, size_t capacity, const char *what) {
    *out = (Pack_Sky){0};
    if (why && capacity && snprintf(why, capacity, "sky: %s", what) < 0)
        why[0] = '\0';
    return MOTECH_ERR_FORMAT;
}

/** Reads a number between two limits. */
static bool between(const Com_Json *value, double low, double high, float *out) {
    return Pack_JsonFloat(value, low, out) && Com_JsonGetNumber(value) <= high;
}

/** Reads an array of two numbers that are at least low. */
static bool pair(const Com_Json *value, double low, float out[2]) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 2)
        return false;
    return Pack_JsonFloat(Com_JsonAt(value, 0), low, &out[0]) && Pack_JsonFloat(Com_JsonAt(value, 1), low, &out[1]);
}

static bool path(const Com_Json *value, char out[PACK_SKY_PATH_BYTES]) {
    size_t length = 0;
    const char *text = Com_JsonGetString(value, &length);
    if (!text || length == 0 || length >= PACK_SKY_PATH_BYTES)
        return false;
    if (strlen(text) != length || text[0] == '/')
        return false;
    if (strchr(text, '\\') || strstr(text, ".."))
        return false;
    memcpy(out, text, length + 1);
    return true;
}

static bool layer_of(const Com_Json *item, Pack_SkyLayer *layer) {
    static const char *const names[] = {"height", "tile", "opacity", nullptr};
    if (!Pack_JsonOnly(item, names) || !Pack_JsonFloat(Com_JsonMember(item, "height"), -HUGE_VAL, &layer->height))
        return false;
    return between(Com_JsonMember(item, "tile"), 0.01, HUGE_VAL, &layer->tile) &&
           between(Com_JsonMember(item, "opacity"), 0.0, 1.0, &layer->opacity);
}

static bool layers(const Com_Json *value, Pack_Sky *out) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) < 1 || Com_JsonSize(value) > PACK_SKY_LAYERS)
        return false;
    for (size_t i = 0; i < Com_JsonSize(value); ++i)
        if (!layer_of(Com_JsonAt(value, i), &out->layers[out->layer_count++]))
            return false;
    return true;
}

/** Reads the members of a sky document. Gives the reason of a refusal, nullptr for a whole one. */
static const char *sky_fault(const Com_Json *doc, Pack_Sky *out) {
    static const char *const names[] = {"schema", "texture", "rise",  "slide",  "drift",
                                        "fade",   "reach",   "layers", nullptr};
    if (!Pack_JsonOnly(doc, names))
        return "it is no object of the schema's members";
    if (!Pack_JsonIs(Com_JsonMember(doc, "schema"), "motech.sky/1"))
        return "the schema is not motech.sky/1";
    if (!path(Com_JsonMember(doc, "texture"), out->texture))
        return "texture is no pack path";
    if (!between(Com_JsonMember(doc, "rise"), 0.0, 1.0, &out->rise))
        return "rise is not from 0 to 1";
    if (!between(Com_JsonMember(doc, "slide"), 0.0, 1.0, &out->slide))
        return "slide is not from 0 to 1";
    if (!pair(Com_JsonMember(doc, "drift"), -HUGE_VAL, out->drift))
        return "drift is not two numbers";
    if (!pair(Com_JsonMember(doc, "fade"), 0.0, out->fade) || !(out->fade[0] < out->fade[1]))
        return "fade is not two rising distances";
    if (!between(Com_JsonMember(doc, "reach"), 0.01, HUGE_VAL, &out->reach))
        return "reach is under 0.01";
    if (!layers(Com_JsonMember(doc, "layers"), out))
        return "layers are not one to four of height, tile and opacity";
    return nullptr;
}

int Pack_SkyParse(const char *text, size_t size, Pack_Sky *out, char *why, size_t capacity) {
    if (why && capacity)
        why[0] = '\0';
    if (!text || !out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_Sky){0};
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(text, size) : nullptr;
    if (!doc)
        return refuse(out, why, capacity, "it is no JSON");
    const char *fault = sky_fault(doc, out);
    Com_JsonFree(doc);
    return fault ? refuse(out, why, capacity, fault) : MOTECH_OK;
}

int Pack_SkyLoad(MoTechVfs *vfs, const char *directory, Pack_Sky *out, char *why, size_t capacity) {
    if (why && capacity)
        why[0] = '\0';
    if (!vfs || !directory || !out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_Sky){0};
    char file[PACK_SKY_PATH_BYTES + 16];
    const int length = snprintf(file, sizeof file, "%s/sky.json", directory);
    if (length < 0 || (size_t)length >= sizeof file)
        return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, file, &bytes, &size);
    if (status == MOTECH_ERR_NOT_FOUND)
        return status;
    if (status != MOTECH_OK) {
        if (why && capacity && snprintf(why, capacity, "%s: the file cannot be read", file) < 0)
            why[0] = '\0';
        return status;
    }
    status = Pack_SkyParse(bytes, size, out, why, capacity);
    motech_vfs_free(bytes);
    return status;
}
