/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Strict readers of the lighting overlay contract and the lookup of a level's pair. */
#include "assets/pack_overlay.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_json.h"
#include "overlay_table.h"

/** Half a turn halved: the widest cone the contract takes. */
static constexpr double CONE_LIMIT = 1.5708;

/**
 * Reads the members every light has: its colour, its intensity and whether it casts a shadow.
 * @param value The light object.
 * @param light Receives them.
 * @return True when the object holds no unknown member and all three are whole.
 */
static bool read_glow(const Com_Json *value, R_RigLight *light) {
    static const char *const names[] = {"type",      "color", "intensity", "shadow", "position",
                                        "direction", "range", "cone",      nullptr};
    const Com_Json *shadow = Com_JsonMember(value, "shadow");
    if (!Pack_JsonOnly(value, names) || !Pack_JsonVec3(Com_JsonMember(value, "color"), light->color))
        return false;
    if (!Pack_JsonFloat(Com_JsonMember(value, "intensity"), 0.0, &light->intensity) || !Com_JsonIsBool(shadow))
        return false;
    light->shadow = Com_JsonGetBool(shadow);
    return true;
}

/**
 * Reads the type of a light.
 * @param type The type member.
 * @param light Receives the type.
 * @return True for a known type.
 */
static bool read_type(const Com_Json *type, R_RigLight *light) {
    if (Pack_JsonIs(type, "directional"))
        light->type = R_RIG_DIRECTIONAL;
    else if (Pack_JsonIs(type, "point"))
        light->type = R_RIG_POINT;
    else if (Pack_JsonIs(type, "spot"))
        light->type = R_RIG_SPOT;
    else
        return false;
    return true;
}

/**
 * Tells whether a light holds exactly the members its type takes.
 * @param value The light object.
 * @param light The light with its type.
 * @return True when position, range, direction and cone fit the type.
 */
static bool members_fit(const Com_Json *value, const R_RigLight *light) {
    const bool placed = light->type != R_RIG_DIRECTIONAL;
    const bool aimed = light->type != R_RIG_POINT;
    const bool coned = light->type == R_RIG_SPOT;
    const bool place_fits =
        placed == Com_JsonContains(value, "position") && placed == Com_JsonContains(value, "range");
    const bool aim_fits = aimed == Com_JsonContains(value, "direction");
    const bool cone_fits = coned == Com_JsonContains(value, "cone");
    return place_fits && aim_fits && cone_fits;
}

/**
 * Reads the position and range of a light, turned into world units.
 * @param value The light object.
 * @param light Receives them.
 * @return True for a whole position and a range above zero.
 */
static bool read_place(const Com_Json *value, R_RigLight *light) {
    if (!Pack_JsonVec3(Com_JsonMember(value, "position"), light->position) ||
        !Pack_JsonFloat(Com_JsonMember(value, "range"), 0.0, &light->range))
        return false;
    if (light->range <= 0.0f)
        return false;
    for (int axis = 0; axis < 3; ++axis)
        light->position[axis] *= (float)R_RIG_UNITS_PER_METRE;
    light->range *= (float)R_RIG_UNITS_PER_METRE;
    return true;
}

/**
 * Reads the direction of a light and makes it of unit length.
 * @param value The light object.
 * @param light Receives the direction.
 * @return True for a direction with a length.
 */
static bool read_aim(const Com_Json *value, R_RigLight *light) {
    if (!Pack_JsonVec3(Com_JsonMember(value, "direction"), light->direction))
        return false;
    const float length =
        sqrtf(light->direction[0] * light->direction[0] + light->direction[1] * light->direction[1] +
              light->direction[2] * light->direction[2]);
    if (!(length > 1e-6f))
        return false;
    for (int axis = 0; axis < 3; ++axis)
        light->direction[axis] /= length;
    return true;
}

/**
 * Reads the cone of a spot light.
 * @param value The light object.
 * @param light Receives the cone.
 * @return True for a cone no wider than the contract takes.
 */
static bool read_cone(const Com_Json *value, R_RigLight *light) {
    if (!Pack_JsonFloat(Com_JsonMember(value, "cone"), 0.0, &light->cone))
        return false;
    return !((double)light->cone > CONE_LIMIT);
}

/**
 * Reads one light of a rig, its lengths turned into world units.
 * @param value The light object.
 * @param light Receives the light.
 * @return True when the light is whole: a directional light has a direction, a point light a position and a range, a
 *         spot light all of these and a cone.
 */
static bool read_light(const Com_Json *value, R_RigLight *light) {
    *light = (R_RigLight){0};
    const Com_Json *type = Com_JsonMember(value, "type");
    if (!read_glow(value, light) || !read_type(type, light) || !members_fit(value, light))
        return false;
    if (light->type != R_RIG_DIRECTIONAL && !read_place(value, light))
        return false;
    if (light->type != R_RIG_POINT && !read_aim(value, light))
        return false;
    return light->type != R_RIG_SPOT || read_cone(value, light);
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
    if (!Pack_JsonOnly(value, names) || !Pack_JsonVec3(Com_JsonMember(value, "ambient"), ambient))
        return false;
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) > R_RIG_MAX_LIGHTS)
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
    const bool versioned =
        Pack_JsonOnly(doc, names) && Pack_JsonIs(Com_JsonMember(doc, "schema"), "motech.lights/1");
    const bool lit = versioned && read_rig(Com_JsonMember(doc, "authentic"), authentic->ambient, authentic->lights,
                                           &authentic->light_count);
    const bool ok =
        lit && read_rig(Com_JsonMember(doc, "dynamic"), dynamic->ambient, dynamic->lights, &dynamic->light_count);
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
    if (!Pack_JsonOnly(value, names) || !Pack_JsonVec3(Com_JsonMember(value, "color"), color))
        return false;
    if (!Pack_JsonFloat(Com_JsonMember(value, "near"), 0.0, near_at) ||
        !Pack_JsonFloat(Com_JsonMember(value, "far"), 0.0, far_at))
        return false;
    if (!(*near_at < *far_at))
        return false;
    *near_at *= (float)R_RIG_UNITS_PER_METRE;
    *far_at *= (float)R_RIG_UNITS_PER_METRE;
    return true;
}

/** Reads the underwater fog of an atmosphere that has one. */
static bool read_underwater(const Com_Json *doc, R_Rig *rig) {
    if (!rig->underwater)
        return true;
    return read_fog(Com_JsonMember(doc, "underwater"), rig->underwater_color, &rig->underwater_near,
                    &rig->underwater_far);
}

/** Reads the sky colours of an atmosphere. */
static bool read_sky(const Com_Json *sky, R_Rig *rig) {
    static const char *const names[] = {"top", "horizon", nullptr};
    return Pack_JsonOnly(sky, names) && Pack_JsonVec3(Com_JsonMember(sky, "top"), rig->sky_top) &&
           Pack_JsonVec3(Com_JsonMember(sky, "horizon"), rig->sky_horizon);
}

int Pack_OverlayParseAtmosphere(const void *text, size_t size, R_Rig *rig) {
    static const char *const names[] = {"schema", "fog", "underwater", "sky", "sampling", nullptr};
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(text, size) : nullptr;
    const Com_Json *sampling = Com_JsonMember(doc, "sampling");
    rig->underwater = Com_JsonContains(doc, "underwater");
    memset(rig->underwater_color, 0, sizeof rig->underwater_color);
    rig->underwater_near = rig->underwater_far = 0.0f;
    const bool fogged = Pack_JsonOnly(doc, names) &&
                        Pack_JsonIs(Com_JsonMember(doc, "schema"), "motech.atmosphere/1") &&
                        read_fog(Com_JsonMember(doc, "fog"), rig->fog_color, &rig->fog_near, &rig->fog_far);
    const bool drowned = fogged && read_underwater(doc, rig);
    bool ok = drowned && read_sky(Com_JsonMember(doc, "sky"), rig);
    if (ok && Pack_JsonIs(sampling, "three-point"))
        rig->sampling = R_RIG_THREE_POINT;
    else if (ok && Pack_JsonIs(sampling, "bilinear"))
        rig->sampling = R_RIG_BILINEAR;
    else if (ok && Pack_JsonIs(sampling, "nearest"))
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
        if (snprintf(path, sizeof path, "levels/%04" PRIu32 "/%s.json", id, name) < 0)
            return MOTECH_ERR_INVALID;
    } else {
        const Pack_Arena *arena = Pack_ArenaByLevel(id);
        if (!arena)
            return MOTECH_ERR_NOT_FOUND;
        if (snprintf(path, sizeof path, "%s/%s.json", arena->directory, name) < 0)
            return MOTECH_ERR_INVALID;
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
