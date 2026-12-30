/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of motech.light-profile/1. */
#include "assets/pack_light_profile.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_json.h"
#include "qcommon/com_game.h"
#include "qcommon/com_sha256.h"
#include "renderer/r_rig.h"

enum { SUNS_MAX = 2, LAMPS_MAX = 64, LAMP_KIND_MAX = 48, LIVE_MAX = 8, GLOWS_MAX = 32, NAMES_MAX = SUNS_MAX + LAMPS_MAX };

static constexpr float PI = 3.14159265358979f;
static constexpr float UNITS = (float)R_RIG_UNITS_PER_METRE;
static constexpr float RADIANS = PI / 180.0f;

/** A profile under way. */
typedef struct Reading {
    Pack_LightProfile *out;
    const char *names[NAMES_MAX]; /* of every sun and lamp, live or not */
    uint32_t name_count;
    uint32_t lamp_count, live_count;
    bool listed; /* a live lamp is placed from a list of its level */
    char *why;
    size_t capacity;
} Reading;

/** Notes the first fault of a profile. Always false, so a check can return it. */
static bool fault(Reading *in, const char *who, const char *what) {
    const bool wanted = in->why && in->capacity && !in->why[0];
    /* A long reason may be cut. */
    if (wanted && snprintf(in->why, in->capacity, "light profile: %s: %s", who, what) < 0)
        in->why[0] = '\0';
    return false;
}

/** Reads a number between two limits. */
static bool between(const Com_Json *object, const char *name, double low, double high, float *out) {
    return Pack_JsonFloat(Com_JsonMember(object, name), low, out) && (double)*out <= high;
}

/** Reads a whole number between two limits. */
static bool whole(const Com_Json *object, const char *name, double low, double high) {
    const Com_Json *value = Com_JsonMember(object, name);
    return Com_JsonIsInteger(value) && Com_JsonGetNumber(value) >= low && Com_JsonGetNumber(value) <= high;
}

/** Reads a colour: each channel from 0 to 1, and not black. */
static bool color(const Com_Json *object, MoTechVec3 *out) {
    float rgb[3];
    if (!Pack_JsonVec3(Com_JsonMember(object, "color"), rgb))
        return false;
    for (int k = 0; k < 3; ++k)
        if (rgb[k] < 0.0f || rgb[k] > 1.0f)
            return false;
    *out = (MoTechVec3){rgb[0], rgb[1], rgb[2]};
    return rgb[0] > 0.0f || rgb[1] > 0.0f || rgb[2] > 0.0f;
}

/** Reads a direction of the length 1. */
static bool direction(const Com_Json *object, MoTechVec3 *out) {
    float xyz[3];
    if (!Pack_JsonVec3(Com_JsonMember(object, "direction"), xyz))
        return false;
    *out = (MoTechVec3){xyz[0], xyz[1], xyz[2]};
    return fabsf(motech_vec3_length(*out) - 1.0f) < 1e-3f;
}

/** Tells whether a name of a light has the form: small letters, digits, underscores and hyphens. */
static bool name_formed(const char *name) {
    if (!name || !name[0] || strlen(name) >= PACK_LIGHT_NAME_BYTES)
        return false;
    return strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(name);
}

/** Reads the name of a sun or lamp, which no other light of the level may have. Returns nullptr after a fault. */
static const char *named(Reading *in, const Com_Json *object) {
    const char *name = Com_JsonGetString(Com_JsonMember(object, "name"), nullptr);
    if (!name_formed(name) || in->name_count == NAMES_MAX) {
        (void)fault(in, "a light", "it has no name of the form");
        return nullptr;
    }
    for (uint32_t i = 0; i < in->name_count; ++i)
        if (strcmp(in->names[i], name) == 0) {
            (void)fault(in, name, "two lights have this name");
            return nullptr;
        }
    in->names[in->name_count++] = name;
    return name;
}

/** Adds a light that shines while the game runs. */
static void shine(Reading *in, const char *name, const MoTechLight *light) {
    Pack_LightProfile *out = in->out;
    memcpy(out->names[out->light_count], name, strlen(name) + 1);
    out->lights[out->light_count++] = *light;
}

/** Reads a sun. It always casts shadows. */
static bool read_sun(Reading *in, const Com_Json *value) {
    static const char *const names[] = {"name", "color", "intensity", "direction", "angle", nullptr};
    MoTechLight sun = {.type = MOTECH_LIGHT_DIRECTIONAL};
    float angle = 0.0f;
    const char *name = named(in, value);
    if (!name)
        return false;
    const bool bright = Pack_JsonOnly(value, names) && color(value, &sun.color) &&
                        between(value, "intensity", 0.001, 100.0, &sun.intensity);
    if (!bright || !direction(value, &sun.direction) || !between(value, "angle", 0.0, 10.0, &angle))
        return fault(in, name, "the sun breaks the form");
    sun.intensity *= PI;
    /* MoTech takes the size of a sun as the tangent of half the angle across it. */
    sun.source_radius = tanf(angle * 0.5f * RADIANS);
    shine(in, name, &sun);
    return true;
}

/**
 * Reads the place of a lamp in metres.
 * @param at The member at.
 * @param cartridge True for a level of the cartridge, whose lamps are placed from its origin.
 * @param out Receives the move from the place that the list names.
 * @return True for a place of the form.
 */
static bool placed(const Com_Json *at, bool cartridge, float out[3]) {
    static const char *const names[] = {"list", "number", "move", nullptr};
    static const char *const lists[] = {"starts", "pickups", "instances", "nav"};
    const Com_Json *list = Com_JsonMember(at, "list");
    if (!Pack_JsonOnly(at, names) || !Pack_JsonVec3(Com_JsonMember(at, "move"), out))
        return false;
    if (cartridge)
        return Pack_JsonIs(list, "level") && whole(at, "number", 0.0, 0.0);
    bool known = false;
    for (size_t i = 0; i < sizeof lists / sizeof lists[0]; ++i)
        known = known || Pack_JsonIs(list, lists[i]);
    return known && whole(at, "number", 0.0, UINT32_MAX);
}

/** What a lamp says beside its light. */
typedef struct LampForm {
    float move[3], radius, range;
    bool shadow, live;
} LampForm;

/** Reads the members that a point lamp and a spot lamp share. */
static bool read_lamp_form(const Com_Json *value, bool spot, bool cartridge, MoTechLight *lamp, LampForm *form) {
    static const char *const point_names[] = {"name", "at", "color", "intensity", "radius", "range", "shadow", "live", nullptr};
    static const char *const spot_names[] = {"name",   "at",   "color",     "intensity", "radius", "range",
                                             "shadow", "live", "direction", "inner",     "outer",  nullptr};
    const Com_Json *shadow = Com_JsonMember(value, "shadow"), *live = Com_JsonMember(value, "live");
    if (!Pack_JsonOnly(value, spot ? spot_names : point_names) || !Com_JsonIsBool(shadow) || !Com_JsonIsBool(live))
        return false;
    form->shadow = Com_JsonGetBool(shadow);
    form->live = Com_JsonGetBool(live);
    if (!placed(Com_JsonMember(value, "at"), cartridge, form->move) || !color(value, &lamp->color) ||
        !between(value, "intensity", 0.001, 10000.0, &lamp->intensity))
        return false;
    return between(value, "radius", 0.01, 5.0, &form->radius) && between(value, "range", 0.1, 200.0, &form->range) &&
           form->radius < form->range;
}

/** Reads the beam of a spot lamp. */
static bool read_beam(const Com_Json *value, MoTechLight *lamp) {
    float inner = 0.0f, outer = 0.0f;
    if (!direction(value, &lamp->direction) || !between(value, "inner", 0.0, 89.0, &inner) ||
        !between(value, "outer", 1.0, 89.0, &outer))
        return false;
    lamp->inner_cone = inner * RADIANS;
    lamp->outer_cone = outer * RADIANS;
    lamp->right = fabsf(lamp->direction.y) < 0.9f ? (MoTechVec3){0.0f, 1.0f, 0.0f} : (MoTechVec3){1.0f, 0.0f, 0.0f};
    return inner < outer;
}

/** Reads a point lamp or a spot lamp and keeps it when it is live. */
static bool read_lamp(Reading *in, const Com_Json *value, bool spot, bool cartridge) {
    MoTechLight lamp = {.type = spot ? MOTECH_LIGHT_SPOT : MOTECH_LIGHT_POINT};
    LampForm form = {0};
    const char *name = named(in, value);
    if (!name)
        return false;
    if (!read_lamp_form(value, spot, cartridge, &lamp, &form))
        return fault(in, name, "the lamp breaks the form");
    if (spot && !read_beam(value, &lamp))
        return fault(in, name, "the beam breaks the form");
    if (++in->lamp_count > LAMPS_MAX)
        return fault(in, name, "the level has more than 64 lamps");
    lamp.flags = form.shadow ? 0u : (uint32_t)MOTECH_LIGHT_NO_SHADOW;
    lamp.position = (MoTechVec3){form.move[0] * UNITS, form.move[1] * UNITS, form.move[2] * UNITS};
    lamp.intensity *= PI * UNITS * UNITS;
    lamp.attenuation = motech_attenuation_inverse_square(form.range * UNITS);
    lamp.source_radius = form.radius * UNITS;
    if (!form.live) {
        /* A lamp that is placed from a list of its level has no place here. */
        if (cartridge)
            in->out->baked_lights[in->out->baked_light_count++] = lamp;
        return true;
    }
    if (++in->live_count > LIVE_MAX)
        return fault(in, name, "the level has more than 8 live lamps");
    in->listed = in->listed || !cartridge;
    shine(in, name, &lamp);
    return true;
}

/** Reads a texture that gives light. Only the baker uses it. */
static bool read_glow(Reading *in, const Com_Json *value) {
    static const char *const names[] = {"texture", "color", "intensity", nullptr};
    const char *texture = Com_JsonGetString(Com_JsonMember(value, "texture"), nullptr);
    MoTechVec3 tint;
    float intensity;
    const bool formed = Pack_JsonOnly(value, names) && texture && texture[0];
    if (formed && color(value, &tint) && between(value, "intensity", 0.001, 1000.0, &intensity))
        return true;
    return fault(in, "a glow", "it breaks the form");
}

/** Reads a colour with its intensity as one light. */
static bool weak(Reading *in, const Com_Json *scene, const char *name, const char *const *names, MoTechVec3 *out) {
    const Com_Json *value = Com_JsonMember(scene, name);
    float intensity;
    if (!Pack_JsonOnly(value, names) || !color(value, out) || !between(value, "intensity", 0.0, 100.0, &intensity))
        return fault(in, name, "it breaks the form");
    *out = motech_vec3_scale(*out, intensity);
    return true;
}

/** Tells whether a member is a list of no more than so many items. */
static bool list_within(const Com_Json *list, size_t most) {
    return Com_JsonIsArray(list) && Com_JsonSize(list) <= most;
}

/** Reads the weak light of the level: the sky, the ground, the tint of the shadows and the rim. */
static bool read_weak(Reading *in, const Com_Json *scene) {
    static const char *const sky_names[] = {"color", "intensity", "reach", "contact", nullptr};
    static const char *const plain_names[] = {"color", "intensity", nullptr};
    static const char *const rim_names[] = {"color", "intensity", "direction", nullptr};
    const Com_Json *sky = Com_JsonMember(scene, "sky");
    MoTechLevelLight *level = &in->out->level;
    float reach, contact;
    if (!weak(in, scene, "sky", sky_names, &level->sky) || !weak(in, scene, "ground", plain_names, &level->ground))
        return false;
    if (!weak(in, scene, "shadow_tint", plain_names, &level->shadow_tint) || !weak(in, scene, "rim", rim_names, &level->rim))
        return false;
    if (!between(sky, "reach", 0.1, 50.0, &reach) || !between(sky, "contact", 0.0, 1.0, &contact) ||
        !direction(Com_JsonMember(scene, "rim"), &level->rim_direction))
        return fault(in, "sky or rim", "it breaks the form");
    /* The tint stands in for a sun, so it takes the scale of one. */
    level->shadow_tint = motech_vec3_scale(level->shadow_tint, PI);
    return true;
}

/** Reads the lamps of one kind. */
static bool read_lamps(Reading *in, const Com_Json *lamps, bool spot, bool cartridge) {
    for (size_t i = 0; i < Com_JsonSize(lamps); ++i)
        if (!read_lamp(in, Com_JsonAt(lamps, i), spot, cartridge))
            return false;
    return true;
}

/** Reads what gives light in the level. */
static bool read_scene(Reading *in, const Com_Json *scene, bool cartridge) {
    static const char *const names[] = {"suns", "sky", "ground", "shadow_tint", "rim", "points", "spots", "glows", nullptr};
    const Com_Json *suns = Com_JsonMember(scene, "suns"), *points = Com_JsonMember(scene, "points"),
                   *spots = Com_JsonMember(scene, "spots"), *glows = Com_JsonMember(scene, "glows");
    const bool lamps = list_within(points, LAMP_KIND_MAX) && list_within(spots, LAMP_KIND_MAX);
    const bool others = list_within(suns, SUNS_MAX) && list_within(glows, GLOWS_MAX);
    if (!Pack_JsonOnly(scene, names) || !lamps || !others)
        return fault(in, "scene", "a list is absent or too long, or a member is unknown");
    if (Com_JsonSize(suns) + Com_JsonSize(points) + Com_JsonSize(spots) + Com_JsonSize(glows) == 0)
        return fault(in, "scene", "nothing gives light");
    if (!read_weak(in, scene))
        return false;
    /* The bake solves the exposure, so a profile alone changes none of the light. */
    in->out->level.exposure = 1.0f;
    for (size_t i = 0; i < Com_JsonSize(suns); ++i)
        if (!read_sun(in, Com_JsonAt(suns, i)))
            return false;
    if (!read_lamps(in, points, false, cartridge) || !read_lamps(in, spots, true, cartridge))
        return false;
    for (size_t i = 0; i < Com_JsonSize(glows); ++i)
        if (!read_glow(in, Com_JsonAt(glows, i)))
            return false;
    return true;
}

/** Checks the settings of the baker, which the game does not use. */
static bool read_baked(Reading *in, const Com_Json *baked) {
    static const char *const names[] = {"texels_per_metre", "rays", "bounces", nullptr};
    float density;
    const bool counted = whole(baked, "rays", 16.0, 1024.0) && whole(baked, "bounces", 0.0, 8.0);
    if (counted && Pack_JsonOnly(baked, names) && between(baked, "texels_per_metre", 0.25, 16.0, &density))
        return true;
    return fault(in, "baked", "it breaks the form");
}

/** Reads the style that the level opens with and the limits of its bake. */
static bool read_look(Reading *in, const Com_Json *look) {
    static const char *const names[] = {"style", "floor", "ceiling", "key_to_fill", nullptr};
    static const char *const floor_names[] = {"percentile", "match", nullptr};
    static const char *const ratio_names[] = {"least", "most", nullptr};
    const Com_Json *floor = Com_JsonMember(look, "floor"), *ratio = Com_JsonMember(look, "key_to_fill");
    MoTechLevelLight *level = &in->out->level;
    float percentile, match, least = 0.0f, most = 0.0f;
    const bool members = Pack_JsonOnly(look, names) && Pack_JsonOnly(floor, floor_names) && Pack_JsonOnly(ratio, ratio_names);
    const bool darkest = between(floor, "percentile", 1.0, 50.0, &percentile) && between(floor, "match", 0.25, 2.0, &match);
    const bool ratios = between(ratio, "least", 1.0, 1000.0, &least) && between(ratio, "most", 1.0, 1000.0, &most) && least < most;
    if (!members || !darkest || !ratios)
        return fault(in, "look", "it breaks the form");
    if (!between(look, "ceiling", 0.2, 1.0, &level->ceiling))
        return fault(in, "look", "it breaks the form");
    if (!motech_light_style_find(Com_JsonGetString(Com_JsonMember(look, "style"), nullptr), &level->style))
        return fault(in, "look", "the style is none that MoTech has");
    return true;
}

/** Reads the document of a level. */
static bool read_profile(Reading *in, const Com_Json *doc, const char *level) {
    static const char *const names[] = {"schema", "level", "scene", "baked", "look", nullptr};
    if (!doc)
        return fault(in, "document", "it is no JSON");
    if (!Pack_JsonOnly(doc, names) || !Pack_JsonIs(Com_JsonMember(doc, "schema"), "motech.light-profile/1") ||
        !Pack_JsonIs(Com_JsonMember(doc, "level"), level))
        return fault(in, "document", "it is no motech.light-profile/1 of this level");
    const bool cartridge = strncmp(level, COM_GAME_LEVEL_PREFIX, sizeof COM_GAME_LEVEL_PREFIX - 1) == 0;
    return read_scene(in, Com_JsonMember(doc, "scene"), cartridge) &&
           read_baked(in, Com_JsonMember(doc, "baked")) && read_look(in, Com_JsonMember(doc, "look"));
}

/** Asks MoTech whether it takes the lights that were read. */
static bool lights_taken(Reading *in) {
    const Pack_LightProfile *out = in->out;
    if (!motech_level_light_valid(&out->level))
        return fault(in, "scene", "MoTech refuses the light of the level");
    for (uint32_t i = 0; i < out->light_count; ++i)
        if (!motech_light_valid(&out->lights[i]))
            return fault(in, out->names[i], "MoTech refuses the light");
    for (uint32_t i = 0; i < out->baked_light_count; ++i)
        if (!motech_light_valid(&out->baked_lights[i]))
            return fault(in, "a lamp of the bake", "MoTech refuses the light");
    return true;
}

int Pack_LightProfileParse(const void *text, size_t size, const char *level, Pack_LightProfile *out, char *why,
                           size_t capacity) {
    if (why && capacity)
        why[0] = '\0';
    if (!text || !level || !out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_LightProfile){0};
    Reading in = {.out = out, .why = why, .capacity = capacity};
    Com_Json *doc = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(text, size) : nullptr;
    const bool read = read_profile(&in, doc, level);
    Com_JsonFree(doc);
    const bool ok = read && lights_taken(&in);
    int status = ok ? MOTECH_OK : MOTECH_ERR_FORMAT;
    if (ok && in.listed) {
        (void)fault(&in, "a live lamp", "the game cannot place it from a list of the level yet");
        status = MOTECH_ERR_UNSUPPORTED;
    }
    if (status != MOTECH_OK) {
        *out = (Pack_LightProfile){0};
        return status;
    }
    Com_SHA256(text, size, out->digest);
    return MOTECH_OK;
}

int Pack_LightProfileLoad(MoTechVfs *vfs, uint32_t level, Pack_LightProfile *out, char *why, size_t capacity) {
    if (why && capacity)
        why[0] = '\0';
    if (!vfs || !out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_LightProfile){0};
    char path[PACK_DIR_BYTES + 32], name[PACK_NAME_BYTES];
    bool fits;
    if (level < PACK_LEVEL_FIRST) {
        fits = snprintf(path, sizeof path, COM_GAME_LEVEL_LIGHT PRIu32 "/light-profile.json", level) <
                   (int)sizeof path &&
               snprintf(name, sizeof name, COM_GAME_LEVEL_NAME PRIu32, level) < (int)sizeof name;
    } else {
        const Pack_Arena *arena = Pack_ArenaByLevel(level);
        if (!arena)
            return MOTECH_ERR_NOT_FOUND;
        fits = snprintf(path, sizeof path, "%s/light-profile.json", arena->directory) < (int)sizeof path &&
               snprintf(name, sizeof name, "%s", arena->name) < (int)sizeof name;
    }
    if (!fits)
        return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status != MOTECH_OK) {
        if (why && capacity && snprintf(why, capacity, "%s: the file cannot be read", path) < 0)
            why[0] = '\0';
        return status;
    }
    status = Pack_LightProfileParse(bytes, size, name, out, why, capacity);
    motech_vfs_free(bytes);
    return status;
}
