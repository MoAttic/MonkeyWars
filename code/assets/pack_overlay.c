/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Strict readers of the lighting overlay contract and the lookup of a level's pair. */
#include "assets/pack_overlay.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "overlay_table.h"
#include "qcommon/com_json.h"

/** Half a turn halved: the widest cone the contract takes. */
static constexpr double CONE_LIMIT = 1.5708;

/**
 * Tells whether an object holds only the named members.
 * @param object The object.
 * @param names The allowed member names, null terminated.
 * @return True for an object with no other member.
 */
static bool only(const Com_Json *object, const char *const *names) {
    if (!Com_JsonIsObject(object))
        return false;
    for (size_t i = 0; i < Com_JsonSize(object); ++i) {
        const char *key = Com_JsonKeyAt(object, i, nullptr);
        bool known = false;
        for (const char *const *name = names; *name && !known; ++name)
            known = strcmp(key, *name) == 0;
        if (!known)
            return false;
    }
    return true;
}

/**
 * Reads a finite number that is at least low.
 * @param value The value, or nullptr for a missing member.
 * @param low The smallest value taken.
 * @param out Receives the number.
 * @return True when the value is such a number.
 */
static bool number(const Com_Json *value, double low, float *out) {
    if (!Com_JsonIsNumber(value))
        return false;
    const double read = Com_JsonGetNumber(value);
    if (!isfinite(read) || read < low)
        return false;
    *out = (float)read;
    return isfinite(*out);
}

/**
 * Reads an array of three finite numbers.
 * @param value The value, or nullptr for a missing member.
 * @param out Receives the numbers.
 * @return True when the value is such an array.
 */
static bool vec3(const Com_Json *value, float out[3]) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 3)
        return false;
    for (size_t i = 0; i < 3; ++i)
        if (!number(Com_JsonAt(value, i), -HUGE_VAL, &out[i]))
            return false;
    return true;
}

/**
 * Tells whether a member is the named string.
 * @param value The value, or nullptr for a missing member.
 * @param text The string.
 * @return True on a match.
 */
static bool is_string(const Com_Json *value, const char *text) {
    const char *read = Com_JsonGetString(value, nullptr);
    return read && strcmp(read, text) == 0;
}

/**
 * Reads one light of a rig, its lengths turned into world units.
 * @param value The light object.
 * @param light Receives the light.
 * @return True when the light is whole: a directional light has a direction, a point light a position and a range, a
 *         spot light all of these and a cone.
 */
static bool read_light(const Com_Json *value, R_RigLight *light) {
    static const char *const names[] = {"type",      "color", "intensity", "shadow", "position",
                                        "direction", "range", "cone",      nullptr};
    *light = (R_RigLight){0};
    const Com_Json *type = Com_JsonMember(value, "type");
    const Com_Json *shadow = Com_JsonMember(value, "shadow");
    if (!only(value, names) || !vec3(Com_JsonMember(value, "color"), light->color) ||
        !number(Com_JsonMember(value, "intensity"), 0.0, &light->intensity) || !Com_JsonIsBool(shadow))
        return false;
    light->shadow = Com_JsonGetBool(shadow);
    if (is_string(type, "directional"))
        light->type = R_RIG_DIRECTIONAL;
    else if (is_string(type, "point"))
        light->type = R_RIG_POINT;
    else if (is_string(type, "spot"))
        light->type = R_RIG_SPOT;
    else
        return false;
    const bool placed = light->type != R_RIG_DIRECTIONAL;
    const bool aimed = light->type != R_RIG_POINT;
    const bool coned = light->type == R_RIG_SPOT;
    if (placed != Com_JsonContains(value, "position") || placed != Com_JsonContains(value, "range") ||
        aimed != Com_JsonContains(value, "direction") || coned != Com_JsonContains(value, "cone"))
        return false;
    if (placed) {
        if (!vec3(Com_JsonMember(value, "position"), light->position) ||
            !number(Com_JsonMember(value, "range"), 0.0, &light->range) || light->range <= 0.0f)
            return false;
        for (int axis = 0; axis < 3; ++axis)
            light->position[axis] *= (float)R_RIG_UNITS_PER_METRE;
        light->range *= (float)R_RIG_UNITS_PER_METRE;
    }
    if (aimed) {
        if (!vec3(Com_JsonMember(value, "direction"), light->direction))
            return false;
        const float length = sqrtf(light->direction[0] * light->direction[0] +
                                   light->direction[1] * light->direction[1] +
                                   light->direction[2] * light->direction[2]);
        if (!(length > 1e-6f))
            return false;
        for (int axis = 0; axis < 3; ++axis)
            light->direction[axis] /= length;
    }
    if (coned && (!number(Com_JsonMember(value, "cone"), 0.0, &light->cone) || (double)light->cone > CONE_LIMIT))
        return false;
    return true;
}

/**
 * Reads one rig: an ambient colour and its lights.
 * @param value The rig object.
 * @param ambient Receives the ambient colour.
 * @param lights Receives up to R_RIG_MAX_LIGHTS lights.
 * @param count Receives their number.
 * @return True when the rig is whole.
 */
static bool read_rig(const Com_Json *value, float ambient[3], R_RigLight *lights, uint32_t *count) {
    static const char *const names[] = {"ambient", "lights", nullptr};
    const Com_Json *list = Com_JsonMember(value, "lights");
    if (!only(value, names) || !vec3(Com_JsonMember(value, "ambient"), ambient) || !Com_JsonIsArray(list) ||
        Com_JsonSize(list) > R_RIG_MAX_LIGHTS)
        return false;
    *count = (uint32_t)Com_JsonSize(list);
    for (uint32_t i = 0; i < *count; ++i)
        if (!read_light(Com_JsonAt(list, i), &lights[i]))
            return false;
    return true;
}

/**
 * Reads a whole motech.lights/1 document, both rigs checked.
 * @param text The document.
 * @param size Its bytes.
 * @param authentic Receives the authentic rig's ambient and lights.
 * @param dynamic Receives the dynamic rig's ambient and lights.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int parse_lights(const void *text, size_t size, R_Rig *authentic, R_Rig *dynamic) {
    static const char *const names[] = {"schema", "authentic", "dynamic", nullptr};
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(text, size) : nullptr;
    const bool ok =
        only(doc, names) && is_string(Com_JsonMember(doc, "schema"), "motech.lights/1") &&
        read_rig(Com_JsonMember(doc, "authentic"), authentic->ambient, authentic->lights, &authentic->light_count) &&
        read_rig(Com_JsonMember(doc, "dynamic"), dynamic->ambient, dynamic->lights, &dynamic->light_count);
    Com_JsonFree(doc);
    return ok ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

int Pack_OverlayParseLights(const void *text, size_t size, R_Rig *rig) {
    R_Rig authentic;
    return parse_lights(text, size, &authentic, rig);
}

/**
 * Reads one fog block, its distances turned into world units.
 * @param value The fog object.
 * @param color Receives the colour.
 * @param near_at Receives the start distance.
 * @param far_at Receives the distance of full fog.
 * @return True when the block is whole and near lies before far.
 */
static bool read_fog(const Com_Json *value, float color[3], float *near_at, float *far_at) {
    static const char *const names[] = {"color", "near", "far", nullptr};
    if (!only(value, names) || !vec3(Com_JsonMember(value, "color"), color) ||
        !number(Com_JsonMember(value, "near"), 0.0, near_at) || !number(Com_JsonMember(value, "far"), 0.0, far_at) ||
        !(*near_at < *far_at))
        return false;
    *near_at *= (float)R_RIG_UNITS_PER_METRE;
    *far_at *= (float)R_RIG_UNITS_PER_METRE;
    return true;
}

int Pack_OverlayParseAtmosphere(const void *text, size_t size, R_Rig *rig) {
    static const char *const names[] = {"schema", "fog", "underwater", "sky", "sampling", nullptr};
    static const char *const sky_names[] = {"top", "horizon", nullptr};
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(text, size) : nullptr;
    const Com_Json *sky = Com_JsonMember(doc, "sky");
    const Com_Json *sampling = Com_JsonMember(doc, "sampling");
    rig->underwater = Com_JsonContains(doc, "underwater");
    memset(rig->underwater_color, 0, sizeof rig->underwater_color);
    rig->underwater_near = rig->underwater_far = 0.0f;
    bool ok = only(doc, names) && is_string(Com_JsonMember(doc, "schema"), "motech.atmosphere/1") &&
              read_fog(Com_JsonMember(doc, "fog"), rig->fog_color, &rig->fog_near, &rig->fog_far) &&
              (!rig->underwater || read_fog(Com_JsonMember(doc, "underwater"), rig->underwater_color,
                                            &rig->underwater_near, &rig->underwater_far)) &&
              only(sky, sky_names) && vec3(Com_JsonMember(sky, "top"), rig->sky_top) &&
              vec3(Com_JsonMember(sky, "horizon"), rig->sky_horizon);
    if (ok && is_string(sampling, "three-point"))
        rig->sampling = R_RIG_THREE_POINT;
    else if (ok && is_string(sampling, "bilinear"))
        rig->sampling = R_RIG_BILINEAR;
    else if (ok && is_string(sampling, "nearest"))
        rig->sampling = R_RIG_NEAREST;
    else
        ok = false;
    Com_JsonFree(doc);
    return ok ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads one overlay file of a level: from levels/NNNN, or from the directory of a pack arena.
 * @param vfs The mounted pack.
 * @param id Level id.
 * @param name The file name without its .json.
 * @param bytes Receives the file, given back with motech_vfs_free.
 * @param size Receives its bytes.
 * @return MOTECH_ERR_NOT_FOUND for a pack level id no arena has, else the status of the read.
 */
static int read_overlay(MoTechVfs *vfs, uint32_t id, const char *name, void **bytes, size_t *size) {
    char path[PACK_DIR_BYTES + 24];
    if (id < PACK_LEVEL_FIRST) {
        (void)snprintf(path, sizeof path, "levels/%04" PRIu32 "/%s.json", id, name);
    } else {
        const Pack_Arena *arena = Pack_ArenaByLevel(id);
        if (!arena)
            return MOTECH_ERR_NOT_FOUND;
        (void)snprintf(path, sizeof path, "%s/%s.json", arena->directory, name);
    }
    return motech_vfs_read(vfs, path, bytes, size);
}

int Pack_OverlayLoadAuthentic(MoTechVfs *vfs, uint32_t id, R_Rig *rig) {
    if (id < PACK_LEVEL_FIRST)
        return MOTECH_ERR_NOT_FOUND;
    void *bytes = nullptr;
    size_t size = 0;
    int status = read_overlay(vfs, id, "lights", &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    R_Rig dynamic;
    *rig = (R_Rig){0};
    status = parse_lights(bytes, size, rig, &dynamic);
    motech_vfs_free(bytes);
    return status;
}

int Pack_OverlayLoad(MoTechVfs *vfs, uint32_t id, R_Rig *rig) {
    static const char *const names[2] = {"lights", "atmosphere"};
    void *bytes[2] = {nullptr, nullptr};
    size_t size[2] = {0, 0};
    int status[2] = {MOTECH_ERR_NOT_FOUND, MOTECH_ERR_NOT_FOUND};
    for (int i = 0; i < 2 && vfs; ++i)
        status[i] = read_overlay(vfs, id, names[i], &bytes[i], &size[i]);
    const void *text[2] = {bytes[0], bytes[1]};
    int result = MOTECH_OK;
    if (status[0] == MOTECH_ERR_NOT_FOUND && status[1] == MOTECH_ERR_NOT_FOUND) {
        if (id < sizeof k_overlays / sizeof k_overlays[0]) {
            text[0] = k_overlays[id].lights;
            size[0] = k_overlays[id].lights_size;
            text[1] = k_overlays[id].atmosphere;
            size[1] = k_overlays[id].atmosphere_size;
        } else {
            result = MOTECH_ERR_NOT_FOUND;
        }
    } else if (status[0] != MOTECH_OK || status[1] != MOTECH_OK) {
        /* One file alone is a broken overlay and not a level without one. */
        const int failed = status[0] != MOTECH_OK ? status[0] : status[1];
        result = failed == MOTECH_ERR_NOT_FOUND ? MOTECH_ERR_FORMAT : failed;
    }
    if (result == MOTECH_OK) {
        *rig = (R_Rig){0};
        result = Pack_OverlayParseLights(text[0], size[0], rig);
    }
    if (result == MOTECH_OK)
        result = Pack_OverlayParseAtmosphere(text[1], size[1], rig);
    for (int i = 0; i < 2; ++i)
        if (status[i] == MOTECH_OK)
            motech_vfs_free(bytes[i]);
    return result;
}
