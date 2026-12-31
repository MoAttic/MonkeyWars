/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The reader of data/<pack>/<weapon>/weapon.json (monkeywars.weapon/1). A document is taken whole or refused with the
 * field that is wrong. The two fields that stand for another one when they are missing are named in the schema.
 */
#include "assets/pack_weapon.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_json.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "qcommon/com_json.h"

static constexpr float UNIT_SLACK = 0.001f;
static constexpr double PLACE_MOST = 1e6;
enum { ROUNDS_MOST = 9999, TRACK_HEADER = 16 };

static const char *const CLIPS[] = {"idle", "raise", "lower", "fire", "reload", "empty", "alt_fire", "spin_up", "charge", nullptr};
static const char *const TAGS[] = {"tag_muzzle", "tag_eject", nullptr};
static const char *const STORES[] = {"none", "bullets", "energy", "explosives", nullptr};
static const char *const KINDS[] = {"hitscan", "projectile", "beam", "melee", "homing", "explosive", nullptr};
static const char *const TRIGGERS[] = {"single", "auto", "spin", "charge", "draw", nullptr};
static const char *const SECONDS[] = {"mode_swap", "fire", "ammo_swap", nullptr}; /* from PACK_SECOND_MODE_SWAP on */
static const char *const ATTACKS[] = {"swing", "stab", "throw", nullptr}; /* a mode without the field is a shot */
static_assert(sizeof CLIPS / sizeof *CLIPS == PACK_VIEW_CLIPS + 1, "a word for each clip");
static_assert(sizeof TAGS / sizeof *TAGS == PACK_VIEW_TAGS + 1, "a word for each tag");
static_assert(sizeof STORES / sizeof *STORES == PACK_AMMO_POOL + 1, "a word for each store that is no pool");
static_assert(sizeof KINDS / sizeof *KINDS == PACK_FIRE_COUNT + 1, "a word for each kind");
static_assert(sizeof TRIGGERS / sizeof *TRIGGERS == PACK_TRIGGER_COUNT + 1, "a word for each trigger");
static_assert(sizeof ATTACKS / sizeof *ATTACKS == PACK_ATTACK_COUNT, "a word for each attack but the shot");

/** The groups that need no pool. */
static const struct {
    const char *id;
    Pack_GroupRank rank;
    Pack_Keys keys;
} GROUPS[] = {{"bullets", PACK_RANK_GAME, PACK_KEYS_BULLETS}, {"energy", PACK_RANK_GAME, PACK_KEYS_ENERGY},
              {"explosives", PACK_RANK_GAME, PACK_KEYS_EXPLOSIVES}, {"power", PACK_RANK_GAME, PACK_KEYS_POWER},
              {"thrown", PACK_RANK_THROWN, PACK_KEYS_ENERGY}, {"melee", PACK_RANK_MELEE, PACK_KEYS_ENERGY}};

/** What a refusal calls the parts of a view. */
static const struct ViewNames {
    const char *view, *rig, *clips;
} VIEWS[] = {{"high", "high.rig", "high.clips"}, {"low", "low.rig", "low.clips"}};
static_assert(sizeof VIEWS / sizeof *VIEWS == PACK_DETAILS, "a name for each detail");

typedef struct Reader {
    const Pack_WeaponSource *source;
    char *why;
    size_t capacity;
} Reader;

/** One number member: its name, its span and where it goes. */
typedef struct Number {
    const char *key;
    double low, high;
    float *out;
} Number;

/** One whole number member. */
typedef struct Whole {
    const char *key;
    uint32_t low, high;
    uint32_t *out;
} Whole;

/**
 * Records the field that is wrong.
 * @param reader The reader.
 * @param format The reason.
 * @return False.
 */
[[gnu::format(printf, 2, 3)]] static bool wrong(const Reader *reader, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    if (reader->capacity > 0 && vsnprintf(reader->why, reader->capacity, format, arguments) < 0)
        reader->why[0] = '\0';
    va_end(arguments);
    return false;
}

/**
 * Checks the members of an object.
 * @param reader The reader.
 * @param object The object.
 * @param at What a refusal calls it.
 * @param known Every member it may hold, null terminated.
 * @param required How many of them, from the first, it must hold.
 * @return True when each required member is there and no unknown one.
 */
static bool members(const Reader *reader, const Com_Json *object, const char *at, const char *const *known, size_t required) {
    if (!Com_JsonIsObject(object))
        return wrong(reader, "%s is missing or no object", at);
    for (size_t i = 0; i < required; ++i) {
        if (!Com_JsonContains(object, known[i]))
            return wrong(reader, "%s has no %s", at, known[i]);
    }
    return Pack_JsonOnly(object, known) || wrong(reader, "%s holds an unknown field", at);
}

/**
 * Reads number members.
 * @param reader The reader.
 * @param object The object that holds them.
 * @param at What a refusal calls it.
 * @param rows The members.
 * @param count Their count.
 * @return True when each is a number in its span.
 */
static bool numbers(const Reader *reader, const Com_Json *object, const char *at, const Number *rows, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (!Pack_JsonFloat(Com_JsonMember(object, rows[i].key), rows[i].low, rows[i].out) ||
            Com_JsonGetNumber(Com_JsonMember(object, rows[i].key)) > rows[i].high)
            return wrong(reader, "%s.%s is no number from %g to %g", at, rows[i].key, rows[i].low, rows[i].high);
    }
    return true;
}

/**
 * Reads whole number members.
 * @param reader The reader.
 * @param object The object that holds them.
 * @param at What a refusal calls it.
 * @param rows The members.
 * @param count Their count.
 * @return True when each is a whole number in its span.
 */
static bool wholes(const Reader *reader, const Com_Json *object, const char *at, const Whole *rows, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *value = Com_JsonMember(object, rows[i].key);
        const long long read = Com_JsonIsInteger(value) ? Com_JsonGetInteger(value) : -1;
        if (read < (long long)rows[i].low || read > (long long)rows[i].high)
            return wrong(reader, "%s.%s is no whole number from %u to %u", at, rows[i].key, rows[i].low, rows[i].high);
        *rows[i].out = (uint32_t)read;
    }
    return true;
}

/**
 * Reads a list of numbers of one span.
 * @param value The list.
 * @param count How many it holds.
 * @param low The smallest value taken.
 * @param high The largest value taken.
 * @param out Receives them.
 * @return True for such a list.
 */
static bool row(const Com_Json *value, size_t count, double low, double high, float *out) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != count)
        return false;
    for (size_t i = 0; i < count; ++i) {
        if (!Pack_JsonFloat(Com_JsonAt(value, i), low, &out[i]) || Com_JsonGetNumber(Com_JsonAt(value, i)) > high)
            return false;
    }
    return true;
}

/**
 * Reads a turn.
 * @param value The list x y z w.
 * @param out Receives it.
 * @return True for four numbers of unit length.
 */
static bool turn(const Com_Json *value, float out[4]) {
    if (!row(value, 4, -1.0, 1.0, out))
        return false;
    const float length = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
    return fabsf(length - 1.0f) <= UNIT_SLACK;
}

/**
 * Finds a word of a list.
 * @param list The words, null terminated.
 * @param value The string.
 * @return Its place, or -1.
 */
static int word(const char *const *list, const Com_Json *value) {
    for (int i = 0; list[i]; ++i) {
        if (Pack_JsonIs(value, list[i]))
            return i;
    }
    return -1;
}

/**
 * Reads a file member.
 * @param reader The reader.
 * @param object The object that holds it.
 * @param key The member.
 * @param kind The kind of file it names.
 * @param out Receives the path.
 * @return True when it names a file of the kind that is there.
 */
static bool file(const Reader *reader, const Com_Json *object, const char *key, MoTechAssetKind kind,
                 char out[PACK_WEAPON_PATH_BYTES]) {
    size_t length = 0;
    const char *path = Com_JsonGetString(Com_JsonMember(object, key), &length);
    const bool fits = path && length < PACK_WEAPON_PATH_BYTES && strlen(path) == length;
    if (!fits || motech_pack_classify(path) != kind)
        return wrong(reader, "%s is no path of its kind", key);
    if (!reader->source->has(reader->source->user, path))
        return wrong(reader, "%s names %s, which is not there", key, path);
    memcpy(out, path, length + 1);
    return true;
}

/**
 * Reads a file member that stands for another one when it is missing.
 * @param reader The reader.
 * @param object The object that holds it.
 * @param key The member.
 * @param kind The kind of file it names.
 * @param other The path a document without the member takes.
 * @param out Receives the path.
 * @return True when the member is missing or good.
 */
static bool file_or(const Reader *reader, const Com_Json *object, const char *key, MoTechAssetKind kind, const char *other,
                    char out[PACK_WEAPON_PATH_BYTES]) {
    if (Com_JsonContains(object, key))
        return file(reader, object, key, kind, out);
    memcpy(out, other, strlen(other) + 1);
    return true;
}

/**
 * Reads a place, a turn and a size.
 * @param reader The reader.
 * @param object The object that holds the three.
 * @param at What a refusal calls it.
 * @param out Receives them.
 * @return True when all three are good.
 */
static bool pose(const Reader *reader, const Com_Json *object, const char *at, Pack_WeaponPose *out) {
    if (!row(Com_JsonMember(object, "position"), 3, -PLACE_MOST, PLACE_MOST, out->position) ||
        !turn(Com_JsonMember(object, "rotation"), out->rotation))
        return wrong(reader, "%s has no good position and unit rotation", at);
    const Number size = {"scale", 0.001, 1000, &out->scale};
    return numbers(reader, object, at, &size, 1);
}

/**
 * Finds a joint.
 * @param view The view.
 * @param name The name.
 * @return Its place, or -1.
 */
static int joint_of(const Pack_WeaponView *view, const Com_Json *name) {
    for (uint32_t i = 0; i < view->joint_count; ++i) {
        if (Pack_JsonIs(name, view->joints[i].name))
            return (int)i;
    }
    return -1;
}

/**
 * Reads one joint behind the ones before it.
 * @param view The view, whose joint_count is the place of the joint.
 * @param item The joint.
 * @return True for a new name with an earlier parent.
 */
static bool joint(Pack_WeaponView *view, const Com_Json *item) {
    static const char *const keys[] = {"name", "parent", nullptr};
    const Com_Json *parent = Com_JsonMember(item, "parent");
    const char *name = Com_JsonGetString(Com_JsonMember(item, "name"), nullptr);
    const bool named = Pack_JsonOnly(item, keys) && name && motech_pack_name_valid(name);
    if (!named || name[0] == '_' || name[0] == '-')
        return false;
    if (!Com_JsonIsInteger(parent) || joint_of(view, Com_JsonMember(item, "name")) >= 0)
        return false;
    const long long above = Com_JsonGetInteger(parent);
    if (above < -1 || above >= (long long)view->joint_count)
        return false;
    Pack_WeaponJoint *out = &view->joints[view->joint_count++];
    memcpy(out->name, name, strlen(name) + 1); /* a valid name fits these bytes */
    out->parent = (int32_t)above;
    return true;
}

/**
 * Reads the two tags of the first person model.
 * @param reader The reader.
 * @param list The list.
 * @param at What a refusal calls the rig.
 * @param view The view with its joints.
 * @return True when each tag stands once on a joint.
 */
static bool tags(const Reader *reader, const Com_Json *list, const char *at, Pack_WeaponView *view) {
    static const char *const keys[] = {"tag", "joint", "position", "rotation", nullptr};
    bool held[PACK_VIEW_TAGS] = {};
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != PACK_VIEW_TAGS)
        return wrong(reader, "%s.tags does not hold tag_muzzle and tag_eject", at);
    for (size_t i = 0; i < PACK_VIEW_TAGS; ++i) {
        const Com_Json *item = Com_JsonAt(list, i);
        const int tag = word(TAGS, Com_JsonMember(item, "tag"));
        const int on = joint_of(view, Com_JsonMember(item, "joint"));
        const bool known = Pack_JsonOnly(item, keys) && tag >= 0 && on >= 0;
        const bool placed = known && !held[tag] &&
                            row(Com_JsonMember(item, "position"), 3, -PLACE_MOST, PLACE_MOST, view->tags[tag].position);
        if (!placed || !turn(Com_JsonMember(item, "rotation"), view->tags[tag].rotation))
            return wrong(reader, "%s.tags[%zu] is malformed, stands twice or names no joint", at, i);
        held[tag] = true;
        view->tags[tag].joint = (uint32_t)on;
    }
    return true;
}

/**
 * Reads the rig of a view.
 * @param reader The reader.
 * @param rig The object.
 * @param at What a refusal calls it.
 * @param view Receives the joints, the tags and the place before the eye.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_rig(const Reader *reader, const Com_Json *rig, const char *at, Pack_WeaponView *view) {
    static const char *const keys[] = {"joints", "tags", "position", "rotation", "scale", nullptr};
    if (!members(reader, rig, at, keys, 5))
        return MOTECH_ERR_FORMAT;
    const Com_Json *list = Com_JsonMember(rig, "joints");
    const size_t count = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (count == 0 || count > PACK_WEAPON_JOINTS) {
        (void)wrong(reader, "%s.joints needs 1 to %d joints", at, PACK_WEAPON_JOINTS);
        return MOTECH_ERR_FORMAT;
    }
    view->joints = calloc(count, sizeof *view->joints);
    if (!view->joints)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < count; ++i) {
        if (!joint(view, Com_JsonAt(list, i))) {
            (void)wrong(reader, "%s.joints[%zu] is malformed, has a taken name or no earlier parent", at, i);
            return MOTECH_ERR_FORMAT;
        }
    }
    const bool good = tags(reader, Com_JsonMember(rig, "tags"), at, view) && pose(reader, rig, at, &view->place);
    return good ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads the clips of a view.
 * @param reader The reader.
 * @param clips The object.
 * @param at What a refusal calls it.
 * @param view Receives the tracks and the clips.
 * @return True when every required clip is there and each stands once.
 */
static bool read_clips(const Reader *reader, const Com_Json *clips, const char *at, Pack_WeaponView *view) {
    static const char *const keys[] = {"tracks", "clips", nullptr};
    static const char *const fields[] = {"name", "frames", "rate", "loop", "offset", nullptr};
    if (!members(reader, clips, at, keys, 2) || !file(reader, clips, "tracks", MOTECH_ASSET_BINARY, view->tracks))
        return false;
    const Com_Json *list = Com_JsonMember(clips, "clips");
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        const Com_Json *item = Com_JsonAt(list, i);
        const int name = word(CLIPS, Com_JsonMember(item, "name"));
        if (!members(reader, item, "a clip", fields, 5))
            return false;
        if (name < 0 || view->clips[name].frames != 0 || !Com_JsonIsBool(Com_JsonMember(item, "loop")))
            return wrong(reader, "%s.clips[%zu] has no good name and loop or stands twice", at, i);
        Pack_ViewClip *clip = &view->clips[name];
        const Whole rows[] = {{"frames", 1, 8192, &clip->frames}, {"offset", TRACK_HEADER, INT32_MAX, &clip->offset}};
        const Number rate = {"rate", 1, 240, &clip->rate};
        if (!wholes(reader, item, CLIPS[name], rows, 2) || !numbers(reader, item, CLIPS[name], &rate, 1))
            return false;
        clip->loop = Com_JsonGetBool(Com_JsonMember(item, "loop"));
    }
    for (int name = 0; name < PACK_VIEW_REQUIRED; ++name) {
        if (view->clips[name].frames == 0)
            return wrong(reader, "%s has no clip %s", at, CLIPS[name]);
    }
    return true;
}

/**
 * Reads the weapon before the eye in one detail.
 * @param reader The reader.
 * @param doc The document.
 * @param detail The detail.
 * @param view Receives it.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_view(const Reader *reader, const Com_Json *doc, Pack_ViewDetail detail, Pack_WeaponView *view) {
    static const char *const keys[] = {"model", "rig", "clips", nullptr};
    const struct ViewNames *names = &VIEWS[detail];
    const Com_Json *value = Com_JsonMember(doc, names->view);
    if (!members(reader, value, names->view, keys, 3))
        return MOTECH_ERR_FORMAT;
    const int status = read_rig(reader, Com_JsonMember(value, "rig"), names->rig, view);
    if (status != MOTECH_OK)
        return status;
    const bool good = file(reader, value, "model", MOTECH_ASSET_MODEL, view->model) &&
                      read_clips(reader, Com_JsonMember(value, "clips"), names->clips, view);
    return good ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Reads the view in high detail and the optional one in low detail. The hands may turn from one to the other in the middle of a clip,
 * so both bring the same clips.
 * @param reader The reader.
 * @param doc The document.
 * @param spec Receives them.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_views(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    Pack_WeaponView *high = &spec->views[PACK_DETAIL_HIGH], *low = &spec->views[PACK_DETAIL_LOW];
    int status = read_view(reader, doc, PACK_DETAIL_HIGH, high);
    if (status != MOTECH_OK || !Com_JsonContains(doc, VIEWS[PACK_DETAIL_LOW].view))
        return status;
    status = read_view(reader, doc, PACK_DETAIL_LOW, low);
    for (size_t i = 0; status == MOTECH_OK && i < PACK_VIEW_CLIPS; ++i) {
        if ((high->clips[i].frames != 0) == (low->clips[i].frames != 0))
            continue;
        (void)wrong(reader, "the clip %s is not in both high.clips and low.clips", CLIPS[i]);
        status = MOTECH_ERR_FORMAT;
    }
    return status;
}

/**
 * Reads the optional line of an object.
 * @param reader The reader.
 * @param object The object that may hold it.
 * @param key The member.
 * @param out Receives it.
 * @return True when it is missing or good.
 */
static bool line(const Reader *reader, const Com_Json *object, const char *key, Pack_WeaponLine *out) {
    static const char *const keys[] = {"color", "width", "seconds", nullptr};
    if (!Com_JsonContains(object, key))
        return true;
    const Com_Json *value = Com_JsonMember(object, key);
    const Number rows[] = {{"width", 0.001, 5, &out->width}, {"seconds", 0.01, 5, &out->seconds}};
    if (!members(reader, value, key, keys, 3) || !numbers(reader, value, key, rows, 2))
        return false;
    return row(Com_JsonMember(value, "color"), 4, 0, 1, out->color) || wrong(reader, "%s.color is no colour", key);
}

/**
 * Reads the optional light of an object.
 * @param reader The reader.
 * @param object The object that may hold it.
 * @param key The member.
 * @param timed Whether it lasts for a time of its own.
 * @param out Receives it.
 * @return True when it is missing or good.
 */
static bool light(const Reader *reader, const Com_Json *object, const char *key, bool timed, Pack_WeaponLight *out) {
    static const char *const timed_keys[] = {"color", "intensity", "radius", "seconds", nullptr};
    static const char *const carried_keys[] = {"color", "intensity", "radius", nullptr};
    if (!Com_JsonContains(object, key))
        return true;
    const Com_Json *value = Com_JsonMember(object, key);
    const Number rows[] = {{"intensity", 0, 6, &out->intensity}, {"radius", 0.1, 32, &out->radius}, {"seconds", 0.01, 10, &out->seconds}};
    const char *const *keys = timed ? timed_keys : carried_keys;
    const size_t count = timed ? 4 : 3; /* the numbers and the colour */
    if (!members(reader, value, key, keys, count) || !numbers(reader, value, key, rows, count - 1))
        return false;
    return row(Com_JsonMember(value, "color"), 3, 0, 1, out->color) || wrong(reader, "%s.color is no colour", key);
}

/**
 * Reads the optional effect model of a mode.
 * @param reader The reader.
 * @param mode The mode.
 * @param key The member.
 * @param out Receives it.
 * @return True when it is missing or good.
 */
static bool effect(const Reader *reader, const Com_Json *mode, const char *key, Pack_WeaponFx *out) {
    static const char *const keys[] = {"model", "scale", "seconds", nullptr};
    if (!Com_JsonContains(mode, key))
        return true;
    const Com_Json *value = Com_JsonMember(mode, key);
    const Number rows[] = {{"scale", 0.001, 1000, &out->scale}, {"seconds", 0.01, 10, &out->seconds}};
    return members(reader, value, key, keys, 3) && numbers(reader, value, key, rows, 2) &&
           file(reader, value, "model", MOTECH_ASSET_MODEL, out->model);
}

/**
 * Reads the projectile of a mode.
 * @param reader The reader.
 * @param value The object.
 * @param out Receives it.
 * @return True when it is good.
 */
static bool read_projectile(const Reader *reader, const Com_Json *value, Pack_Projectile *out) {
    static const char *const keys[] = {"model", "scale", "speed", "gravity", "life", "radius", "bounces", "turn_rate", "trail",
                                       "light", nullptr};
    const Number rows[] = {{"scale", 0.001, 1000, &out->scale}, {"speed", 0.1, 1000, &out->speed}, {"gravity", 0, 100, &out->gravity},
                           {"life", 0.05, 60, &out->life}, {"radius", 0, 5, &out->radius}, {"turn_rate", 0, 1440, &out->turn_rate}};
    const Whole bounces = {"bounces", 0, 32, &out->bounces};
    const bool flies = members(reader, value, "projectile", keys, 8) &&
                       file(reader, value, "model", MOTECH_ASSET_MODEL, out->model) &&
                       numbers(reader, value, "projectile", rows, sizeof rows / sizeof *rows);
    if (!flies || !wholes(reader, value, "projectile", &bounces, 1))
        return false;
    return line(reader, value, "trail", &out->trail) && light(reader, value, "light", false, &out->light);
}

/**
 * Tells whether a mode throws a projectile.
 * @param kind The kind of the mode.
 * @return True for projectile, homing and explosive.
 */
static bool throws(Pack_FireKind kind) {
    return kind == PACK_FIRE_PROJECTILE || kind == PACK_FIRE_HOMING || kind == PACK_FIRE_EXPLOSIVE;
}

/**
 * Tells whether a mode shows a flash, a light or a beam.
 * @param mode The mode.
 * @return True when it shows one of them.
 */
static bool flashes(const Pack_WeaponMode *mode) {
    const bool smoke = mode->muzzle_smoke.style != PACK_SMOKE_UNSET && mode->muzzle_smoke.style != PACK_SMOKE_NONE;
    const bool flash = mode->muzzle_fx.seconds > 0.0f || mode->muzzle_light.radius > 0.0f;
    const bool beam = mode->beam.seconds > 0.0f;
    return flash || beam || smoke;
}

/**
 * Checks that the windup and the projectile of a mode fit its trigger.
 * @param reader The reader.
 * @param mode The mode.
 * @return True when they fit.
 */
static bool trigger_fits(const Reader *reader, const Pack_WeaponMode *mode) {
    const bool draws = mode->trigger == PACK_TRIGGER_DRAW;
    const bool waits = draws || mode->trigger == PACK_TRIGGER_SPIN || mode->trigger == PACK_TRIGGER_CHARGE;
    if (waits != (mode->windup > 0.0f))
        return wrong(reader, "windup does not fit the trigger %s", TRIGGERS[mode->trigger]);
    return !draws || throws(mode->kind) || wrong(reader, "draw is for a mode that throws a projectile");
}

/**
 * Checks what the kind and the trigger of a mode ask of its other fields.
 * @param reader The reader.
 * @param mode The mode, which stands in the weapon.
 * @param spec The weapon with its first mode and its ammunition.
 * @return True when they fit.
 */
static bool mode_fits(const Reader *reader, const Pack_WeaponMode *mode, const Pack_WeaponSpec *spec) {
    const bool flies = throws(mode->kind);
    const bool turns = mode->kind == PACK_FIRE_HOMING || Pack_WeaponReturns(spec);
    if (flies != (mode->projectile.model[0] != '\0'))
        return wrong(reader, "%s and projectile do not fit", KINDS[mode->kind]);
    if (mode->kind == PACK_FIRE_EXPLOSIVE && !(mode->splash_radius > 0.0f))
        return wrong(reader, "explosive has no splash");
    if (mode->kind == PACK_FIRE_BEAM && !(mode->beam.seconds > 0.0f))
        return wrong(reader, "beam has no beam");
    if (turns != (mode->projectile.turn_rate > 0.0f))
        return wrong(reader, "turn_rate is over 0 for homing and for a boomerang alone");
    if (!trigger_fits(reader, mode))
        return false;
    if (spec->suppressed && flashes(mode))
        return wrong(reader, "a suppressed weapon has no muzzle_fx, no muzzle_light and no beam");
    return spec->ammo.store != PACK_AMMO_NONE || mode->cost == 0 || wrong(reader, "cost is over 0 without ammunition");
}

/**
 * Reads the class of the attack of a mode.
 * @param reader The reader.
 * @param item The mode.
 * @param out Receives it. A mode without the field is a shot.
 * @return True when it is missing or a known word.
 */
static bool read_attack(const Reader *reader, const Com_Json *item, Pack_WeaponMode *out) {
    if (!Com_JsonContains(item, "attack"))
        return true;
    const int attack = word(ATTACKS, Com_JsonMember(item, "attack"));
    if (attack < 0)
        return wrong(reader, "attack is no swing, no stab and no throw");
    out->attack = (Pack_Attack)(PACK_ATTACK_SWING + attack);
    return true;
}

/**
 * Checks the class of the attack against the kind of its mode. A melee mode always says how it strikes, and what comes back to the
 * hand was thrown.
 * @param reader The reader.
 * @param mode The mode, which stands in the weapon.
 * @param spec The weapon with its first mode.
 * @return True when they fit.
 */
static bool attack_fits(const Reader *reader, const Pack_WeaponMode *mode, const Pack_WeaponSpec *spec) {
    const bool strikes = mode->attack == PACK_ATTACK_SWING || mode->attack == PACK_ATTACK_STAB;
    const bool thrown = mode->attack == PACK_ATTACK_THROW;
    if (strikes != (mode->kind == PACK_FIRE_MELEE))
        return wrong(reader, "attack is swing or stab for melee and for melee alone");
    if (thrown && !throws(mode->kind))
        return wrong(reader, "attack is throw without a projectile");
    return thrown || !Pack_WeaponReturns(spec) || wrong(reader, "attack is throw for a boomerang");
}

/**
 * Tells whether every mode of a weapon is of one kind.
 * @param spec The weapon with its modes.
 * @param kind The kind.
 * @return True when no mode is of another one.
 */
static bool all_are(const Pack_WeaponSpec *spec, Pack_FireKind kind) {
    bool all = true;
    for (uint32_t i = 0; i < spec->mode_count; ++i)
        all = all && spec->modes[i].kind == kind;
    return all;
}

/**
 * Checks the modes against the first one, which says how the weapon is used. What is swung and what comes back to the hand has no mode
 * of another kind.
 * @param reader The reader.
 * @param spec The weapon with its modes.
 * @return True when they fit.
 */
static bool kinds_fit(const Reader *reader, const Pack_WeaponSpec *spec) {
    const Pack_FireKind first = spec->modes[0].kind;
    const bool alone = first == PACK_FIRE_MELEE || Pack_WeaponReturns(spec);
    return !alone || all_are(spec, first) || wrong(reader, "the modes are not all %s as the first one is", KINDS[first]);
}

/**
 * Reads the optional splash of a mode.
 * @param reader The reader.
 * @param item The mode.
 * @param out Receives it.
 * @return True when it is missing or good.
 */
static bool splash(const Reader *reader, const Com_Json *item, Pack_WeaponMode *out) {
    static const char *const keys[] = {"damage", "radius", nullptr};
    const Number rows[] = {{"damage", 0, 1000, &out->splash_damage}, {"radius", 0.1, 100, &out->splash_radius}};
    if (!Com_JsonContains(item, "splash"))
        return true;
    const Com_Json *value = Com_JsonMember(item, "splash");
    return members(reader, value, "splash", keys, 2) && numbers(reader, value, "splash", rows, 2);
}

/**
 * Reads optional shape and shadow overrides of a smoke profile.
 * @param reader The reader.
 * @param value The smoke object.
 * @param key Either muzzle_smoke or impact_smoke.
 * @param out Receives optional fields.
 * @return True when every present optional field is valid.
 */
static bool read_smoke_optional(const Reader *reader, const Com_Json *value, const char *key, Pack_WeaponSmoke *out) {
    if (Com_JsonContains(value, "dark_color")) {
        if (!row(Com_JsonMember(value, "dark_color"), 3, 0.0, 1.0, out->dark_color))
            return wrong(reader, "%s.dark_color is no colour", key);
        out->has_dark_color = true;
    }
    if (Com_JsonContains(value, "puffs")) {
        const Whole count = {"puffs", 1, 6, &out->puffs};
        if (!wholes(reader, value, key, &count, 1))
            return false;
    }
    if (Com_JsonContains(value, "spread")) {
        const Number spread = {"spread", 0.0, 5.0, &out->spread};
        if (!numbers(reader, value, key, &spread, 1))
            return false;
        out->has_spread = true;
    }
    if (Com_JsonContains(value, "rise")) {
        const Number rise = {"rise", -3.0, 5.0, &out->rise};
        if (!numbers(reader, value, key, &rise, 1))
            return false;
        out->has_rise = true;
    }
    return true;
}

/**
 * Reads one smoke profile inside a mode's fx block.
 * @param reader The reader.
 * @param fx The fx object.
 * @param key Either muzzle_smoke or impact_smoke.
 * @param out Receives the profile.
 * @return True when it is missing or valid.
 */
static bool read_smoke(const Reader *reader, const Com_Json *fx, const char *key, Pack_WeaponSmoke *out) {
    static const char *const styles[] = {"none", "blast", "wisp", "dust", "vapor", nullptr};
    static const char *const none_keys[] = {"style", nullptr};
    static const char *const full_keys[] = {"style", "scale", "alpha", "life", "color", "dark_color", "puffs", "spread", "rise", nullptr};
    if (!Com_JsonContains(fx, key))
        return true;
    const Com_Json *value = Com_JsonMember(fx, key);
    if (!Com_JsonIsObject(value) || !Com_JsonContains(value, "style"))
        return wrong(reader, "%s is no object with style", key);
    const int style = word(styles, Com_JsonMember(value, "style"));
    if (style < 0)
        return wrong(reader, "%s.style is unknown", key);
    out->style = (Pack_SmokeStyle)(PACK_SMOKE_NONE + style);
    if (out->style == PACK_SMOKE_NONE)
        return members(reader, value, key, none_keys, 1);
    if (!members(reader, value, key, full_keys, 5))
        return false;
    const Number req[] = {{"scale", 0.05, 5.0, &out->scale}, {"alpha", 0.01, 1.0, &out->alpha}, {"life", 0.05, 10.0, &out->life}};
    if (!numbers(reader, value, key, req, 3))
        return false;
    if (!row(Com_JsonMember(value, "color"), 3, 0.0, 1.0, out->color))
        return wrong(reader, "%s.color is no colour", key);
    return read_smoke_optional(reader, value, key, out);
}

/**
 * Reads the optional fx block of a mode.
 * @param reader The reader.
 * @param item The mode.
 * @param out Receives muzzle and impact smoke profiles.
 * @return True when it is missing or valid.
 */
static bool read_fx(const Reader *reader, const Com_Json *item, Pack_WeaponMode *out) {
    static const char *const keys[] = {"muzzle_smoke", "impact_smoke", nullptr};
    if (!Com_JsonContains(item, "fx"))
        return true;
    const Com_Json *fx = Com_JsonMember(item, "fx");
    return members(reader, fx, "fx", keys, 0) && read_smoke(reader, fx, "muzzle_smoke", &out->muzzle_smoke) &&
           read_smoke(reader, fx, "impact_smoke", &out->impact_smoke);
}

/**
 * Reads what a mode shows: its line, its effects, its lights and its optional smoke fx profiles.
 * @param reader The reader.
 * @param item The mode.
 * @param out Receives them.
 * @return True when each one is missing or good.
 */
static bool read_looks(const Reader *reader, const Com_Json *item, Pack_WeaponMode *out) {
    if (!line(reader, item, "beam", &out->beam))
        return false;
    if (!effect(reader, item, "muzzle_fx", &out->muzzle_fx) || !effect(reader, item, "impact_fx", &out->impact_fx))
        return false;
    if (!light(reader, item, "muzzle_light", true, &out->muzzle_light) ||
        !light(reader, item, "impact_light", true, &out->impact_light))
        return false;
    return read_fx(reader, item, out);
}

/**
 * Reads one mode.
 * @param reader The reader.
 * @param item The mode.
 * @param spec The weapon with its first mode and its ammunition.
 * @param out Receives it, in its place in the weapon.
 * @return True when it is good.
 */
static bool read_mode(const Reader *reader, const Com_Json *item, const Pack_WeaponSpec *spec, Pack_WeaponMode *out) {
    static const char *const keys[] = {"kind", "trigger", "damage", "head_multiplier", "limb_multiplier", "interval", "windup",
                                       "pellets", "spread", "range", "cost", "recoil", "splash", "projectile", "beam",
                                       "muzzle_fx", "impact_fx", "muzzle_light", "impact_light", "fx", "attack", "ammo_pool", nullptr};
    static const char *const recoil_keys[] = {"pitch", "yaw", "kick", nullptr};
    if (!members(reader, item, "a mode", keys, 12))
        return false;
    const int kind = word(KINDS, Com_JsonMember(item, "kind")), trigger = word(TRIGGERS, Com_JsonMember(item, "trigger"));
    if (kind < 0 || trigger < 0)
        return wrong(reader, "a mode has no known kind and trigger");
    out->kind = (Pack_FireKind)kind;
    out->trigger = (Pack_Trigger)trigger;
    const Number rows[] = {{"damage", 0, 1000, &out->damage}, {"head_multiplier", 0, 10, &out->head}, {"limb_multiplier", 0, 10, &out->limb},
                           {"interval", 0.02, 30, &out->interval}, {"windup", 0, 30, &out->windup}, {"spread", 0, 90, &out->spread},
                           {"range", 0.1, 1000, &out->range}};
    const Whole counts[] = {{"pellets", 1, 64, &out->pellets}, {"cost", 0, ROUNDS_MOST, &out->cost}};
    const Number kicks[] = {{"pitch", 0, 45, &out->recoil_pitch}, {"yaw", 0, 45, &out->recoil_yaw}, {"kick", 0, 1, &out->recoil_kick}};
    const Com_Json *recoil = Com_JsonMember(item, "recoil");
    if (!numbers(reader, item, KINDS[kind], rows, sizeof rows / sizeof *rows) || !wholes(reader, item, KINDS[kind], counts, 2))
        return false;
    if (!members(reader, recoil, "recoil", recoil_keys, 3) || !numbers(reader, recoil, "recoil", kicks, 3))
        return false;
    if (!splash(reader, item, out))
        return false;
    if (Com_JsonContains(item, "projectile") && !read_projectile(reader, Com_JsonMember(item, "projectile"), &out->projectile))
        return false;
    if (!read_attack(reader, item, out) || !read_looks(reader, item, out))
        return false;
    return mode_fits(reader, out, spec) && attack_fits(reader, out, spec);
}

/**
 * Finds a pool of the pack.
 * @param source The pack.
 * @param id Its id.
 * @return The pool, nullptr for an id that pack.json does not declare.
 */
static const Pack_AmmoPool *pool_of(const Pack_WeaponSource *source, const Com_Json *id) {
    for (size_t i = 0; i < source->pool_count; ++i) {
        if (Pack_JsonIs(id, source->pools[i].id))
            return &source->pools[i];
    }
    return nullptr;
}

/**
 * Checks the members of ammo. A weapon fed from a store of the game also names its start and pickup rounds.
 * @param reader The reader.
 * @param value The ammo object.
 * @param of_game Whether a store of the game feeds the weapon.
 * @return True when they are the ones asked.
 */
static bool ammo_members(const Reader *reader, const Com_Json *value, bool of_game) {
    static const char *const fed_keys[] = {"magazine", "reload_seconds", "start", "pickup", nullptr};
    static const char *const keys[] = {"magazine", "reload_seconds", nullptr};
    if (of_game)
        return members(reader, value, "ammo", fed_keys, 4);
    return members(reader, value, "ammo", keys, 2);
}

/**
 * Reads the ammunition.
 * @param reader The reader.
 * @param doc The document.
 * @param out Receives it.
 * @return True when it is good.
 */
static bool read_ammo(const Reader *reader, const Com_Json *doc, Pack_WeaponAmmo *out) {
    const Com_Json *value = Com_JsonMember(doc, "ammo"), *id = Com_JsonMember(doc, "ammo_pool");
    const int store = word(STORES, id);
    out->pool = store < 0 ? pool_of(reader->source, id) : nullptr;
    if (store < 0 && !out->pool)
        return wrong(reader, "ammo_pool is no store of the game and no pool of the pack");
    out->store = out->pool ? PACK_AMMO_POOL : (Pack_AmmoStore)store;
    const bool of_game = out->store != PACK_AMMO_NONE && out->store != PACK_AMMO_POOL;
    if (!ammo_members(reader, value, of_game))
        return false;
    const Whole rows[] = {{"magazine", 0, ROUNDS_MOST, &out->magazine}, {"start", 0, ROUNDS_MOST, &out->start}, {"pickup", 0, ROUNDS_MOST, &out->pickup}};
    const Number reload = {"reload_seconds", 0, 30, &out->reload_seconds};
    if (!wholes(reader, value, "ammo", rows, of_game ? 3 : 1) || !numbers(reader, value, "ammo", &reload, 1))
        return false;
    const bool over = out->pool && out->magazine > out->pool->max;
    const bool unfed = out->store == PACK_AMMO_NONE && out->magazine > 0;
    if (over || unfed)
        return wrong(reader, "ammo.magazine is over what the ammo_pool holds");
    return (out->magazine > 0) == (out->reload_seconds > 0.0f) || wrong(reader, "ammo.magazine and ammo.reload_seconds do not fit");
}

/**
 * Finds the keys of a pool: those of the store it falls back to, or those of the power weapons.
 * @param pool The pool.
 * @return The keys.
 */
static Pack_Keys keys_of(const Pack_AmmoPool *pool) {
    if (pool->kind == PACK_POOL_POWER_PICKUP)
        return PACK_KEYS_POWER;
    if (pool->fallback == PACK_AMMO_BULLETS)
        return PACK_KEYS_BULLETS;
    return pool->fallback == PACK_AMMO_EXPLOSIVES ? PACK_KEYS_EXPLOSIVES : PACK_KEYS_ENERGY;
}

/**
 * Finds the group of the weapon: one that needs no pool, or a pool.
 * @param reader The reader.
 * @param id The id of the group.
 * @param spec Receives the group with its rank and its keys.
 * @return True for a known group.
 */
static bool find_group(const Reader *reader, const Com_Json *id, Pack_WeaponSpec *spec) {
    const Pack_AmmoPool *pool = pool_of(reader->source, id);
    if (pool) {
        memcpy(spec->slot_group, pool->id, sizeof spec->slot_group);
        spec->rank = PACK_RANK_POOL;
        spec->keys = keys_of(pool);
        return true;
    }
    for (size_t i = 0; i < sizeof GROUPS / sizeof *GROUPS; ++i) {
        if (!Pack_JsonIs(id, GROUPS[i].id))
            continue;
        memcpy(spec->slot_group, GROUPS[i].id, strlen(GROUPS[i].id) + 1); /* a short word */
        spec->rank = GROUPS[i].rank;
        spec->keys = GROUPS[i].keys;
        return true;
    }
    return wrong(reader, "slot_group is no group of the game and no pool of the pack");
}

/**
 * Checks what a suppressed weapon and a group ask of the first mode.
 * @param reader The reader.
 * @param spec The whole weapon.
 * @return True when it may stand there.
 */
static bool use_fits(const Reader *reader, const Pack_WeaponSpec *spec) {
    const Pack_FireKind first = spec->modes[0].kind;
    const bool power = spec->ammo.pool && spec->ammo.pool->kind == PACK_POOL_POWER_PICKUP;
    if (spec->suppressed && first != PACK_FIRE_HITSCAN)
        return wrong(reader, "suppressed is for a first mode of the kind hitscan");
    if (spec->rank == PACK_RANK_MELEE && first != PACK_FIRE_MELEE)
        return wrong(reader, "slot_group melee is for a first mode of the kind melee");
    if (spec->rank == PACK_RANK_THROWN && !throws(first))
        return wrong(reader, "slot_group thrown is for a first mode that throws a projectile");
    return !power || spec->keys == PACK_KEYS_POWER || wrong(reader, "slot_group puts a weapon of a power_pickup pool into a loadout");
}

/**
 * Reads whether the weapon is suppressed, what feeds it and where it stands.
 * @param reader The reader.
 * @param doc The document.
 * @param spec Receives them.
 * @return True when they are good.
 */
static bool read_use(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    const Com_Json *suppressed = Com_JsonMember(doc, "suppressed");
    if (!Com_JsonIsBool(suppressed))
        return wrong(reader, "suppressed is not true or false");
    spec->suppressed = Com_JsonGetBool(suppressed);
    return read_ammo(reader, doc, &spec->ammo) && find_group(reader, Com_JsonMember(doc, "slot_group"), spec);
}

/**
 * Reads what the second button does. A weapon of two modes says it and a weapon of one mode has no second button.
 * @param reader The reader.
 * @param doc The document.
 * @param spec The weapon with its count of modes, its ammunition and its pictures. Receives the second button and its picture.
 * @return True when the fields fit the count.
 */
static bool read_second(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    const bool named = Com_JsonContains(doc, "second_button");
    if (named != (spec->mode_count == 2))
        return wrong(reader, "second_button stands with two modes and with two modes alone");
    const int second = named ? word(SECONDS, Com_JsonMember(doc, "second_button")) : 0;
    if (second < 0)
        return wrong(reader, "second_button is no mode_swap, no fire and no ammo_swap");
    spec->second_button = named ? (Pack_SecondButton)(PACK_SECOND_MODE_SWAP + second) : PACK_SECOND_NONE;
    const bool swaps = spec->second_button == PACK_SECOND_AMMO_SWAP;
    if (swaps != Com_JsonContains(doc, "alt_ammo_icon"))
        return wrong(reader, "alt_ammo_icon stands with ammo_swap and with ammo_swap alone");
    const bool unfed = spec->ammo.store == PACK_AMMO_NONE || spec->ammo.magazine > 0;
    if (swaps && unfed)
        return wrong(reader, "ammo_swap needs ammunition and no magazine");
    if (swaps)
        return file(reader, doc, "alt_ammo_icon", MOTECH_ASSET_IMAGE, spec->alt_ammo_icon);
    memcpy(spec->alt_ammo_icon, spec->ammo_icon, sizeof spec->alt_ammo_icon);
    return true;
}

/**
 * Says what feeds a mode: the ammunition of the weapon, or the pool that the second mode of an ammo swap names.
 * @param reader The reader.
 * @param item The mode as written.
 * @param spec The weapon with its ammunition and its second button. Receives the feed of the mode.
 * @param place The place of the mode.
 * @return True when the mode names a pool where it has to and nowhere else.
 */
static bool read_feed(const Reader *reader, const Com_Json *item, Pack_WeaponSpec *spec, size_t place) {
    Pack_WeaponMode *mode = &spec->modes[place];
    const bool own = place == 1 && spec->second_button == PACK_SECOND_AMMO_SWAP;
    if (own != Com_JsonContains(item, "ammo_pool"))
        return wrong(reader, "ammo_pool stands in the second mode of an ammo_swap and there alone");
    if (!own) {
        mode->store = spec->ammo.store;
        mode->pool = spec->ammo.pool;
        return true;
    }
    mode->store = PACK_AMMO_POOL;
    mode->pool = pool_of(reader->source, Com_JsonMember(item, "ammo_pool"));
    if (mode->pool == nullptr || mode->pool == spec->ammo.pool)
        return wrong(reader, "the ammo_pool of the second mode is no other pool of the pack");
    return true;
}

/**
 * Reads the modes.
 * @param reader The reader.
 * @param doc The document.
 * @param spec The weapon with its ammunition and its pictures. Receives the modes and the second button.
 * @return True when one or two good modes stand there.
 */
static bool read_modes(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    const Com_Json *list = Com_JsonMember(doc, "modes");
    const size_t count = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (count == 0 || count > PACK_WEAPON_MODES)
        return wrong(reader, "modes needs 1 or 2 modes");
    spec->mode_count = (uint32_t)count;
    if (!read_second(reader, doc, spec))
        return false;
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *item = Com_JsonAt(list, i);
        Pack_WeaponMode *mode = &spec->modes[i];
        if (!read_mode(reader, item, spec, mode) || !read_feed(reader, item, spec, i))
            return false;
        if (spec->ammo.magazine > 0 && mode->cost > spec->ammo.magazine)
            return wrong(reader, "the cost of a mode is over ammo.magazine");
        if (mode->pool && mode->cost > mode->pool->max)
            return wrong(reader, "the cost of a mode is over what the ammo_pool holds");
    }
    return kinds_fit(reader, spec);
}

/**
 * Reads the files of the pictures and the models.
 * @param reader The reader.
 * @param doc The document.
 * @param spec Receives the paths.
 * @return True when every one is there.
 */
static bool read_files(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    const bool modelled = file(reader, doc, "model_world", MOTECH_ASSET_MODEL, spec->model_world) &&
                          file_or(reader, doc, "menu_model", MOTECH_ASSET_MODEL, spec->model_world, spec->menu_model);
    if (!modelled || !file(reader, doc, "icon", MOTECH_ASSET_IMAGE, spec->icon))
        return false;
    return file_or(reader, doc, "alt_icon", MOTECH_ASSET_IMAGE, spec->icon, spec->alt_icon) &&
           file_or(reader, doc, "ammo_icon", MOTECH_ASSET_IMAGE, spec->icon, spec->ammo_icon) &&
           file_or(reader, doc, "crosshair", MOTECH_ASSET_IMAGE, "", spec->crosshair);
}

/**
 * Reads how the weapon rests, turns in a menu and is picked by a bot.
 * @param reader The reader.
 * @param doc The document.
 * @param spec Receives them.
 * @return True when they are good.
 */
static bool read_placement(const Reader *reader, const Com_Json *doc, Pack_WeaponSpec *spec) {
    static const char *const pose_keys[] = {"position", "rotation", "scale", nullptr};
    static const char *const preview_keys[] = {"scale", "yaw", "pitch", "y_offset", "spin_speed", nullptr};
    static const char *const bot_keys[] = {"range_min", "range_max", "weight", "lead", nullptr};
    const Com_Json *pickup = Com_JsonMember(doc, "pickup_pose"), *preview = Com_JsonMember(doc, "menu_preview");
    const Com_Json *bot = Com_JsonMember(doc, "bot");
    const Number turning[] = {{"scale", 0.1, 10, &spec->preview.scale}, {"yaw", -180, 180, &spec->preview.yaw},
                              {"pitch", -90, 90, &spec->preview.pitch}, {"y_offset", -1, 1, &spec->preview.y_offset},
                              {"spin_speed", -720, 720, &spec->preview.spin_speed}};
    const Number tuning[] = {{"range_min", 0, 1000, &spec->bot.range_min}, {"range_max", 0.1, 1000, &spec->bot.range_max},
                             {"weight", 0, 100, &spec->bot.weight}, {"lead", 0, 1, &spec->bot.lead}};
    if (!row(Com_JsonMember(doc, "muzzle_world"), 3, -PLACE_MOST, PLACE_MOST, spec->muzzle_world))
        return wrong(reader, "muzzle_world is no place");
    if (!members(reader, pickup, "pickup_pose", pose_keys, 3) || !pose(reader, pickup, "pickup_pose", &spec->pickup))
        return false;
    if (!members(reader, preview, "menu_preview", preview_keys, 5) || !numbers(reader, preview, "menu_preview", turning, 5))
        return false;
    if (!members(reader, bot, "bot", bot_keys, 4) || !numbers(reader, bot, "bot", tuning, 4))
        return false;
    return spec->bot.range_max > spec->bot.range_min || wrong(reader, "bot.range_max is not over bot.range_min");
}

/**
 * Reads a parsed document.
 * @param reader The reader.
 * @param doc The document.
 * @param id The id it must carry.
 * @param spec Receives the weapon.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_document(const Reader *reader, const Com_Json *doc, const char *id, Pack_WeaponSpec *spec) {
    static const char *const keys[] = {"schema", "id", "ammo_pool", "slot_group", "suppressed", "high", "model_world", "muzzle_world",
                                       "pickup_pose", "menu_preview", "icon", "ammo", "modes", "bot", "low", "menu_model", "alt_icon",
                                       "ammo_icon", "crosshair", "second_button", "alt_ammo_icon", nullptr};
    if (!members(reader, doc, "the document", keys, 14))
        return MOTECH_ERR_FORMAT;
    if (!Pack_JsonIs(Com_JsonMember(doc, "schema"), "monkeywars.weapon/1") || !Pack_JsonIs(Com_JsonMember(doc, "id"), id)) {
        (void)wrong(reader, "not a monkeywars.weapon/1 document of %s", id);
        return MOTECH_ERR_FORMAT;
    }
    const int status = read_views(reader, doc, spec);
    if (status != MOTECH_OK)
        return status;
    const bool shown = read_files(reader, doc, spec) && read_placement(reader, doc, spec);
    const bool fires = shown && read_use(reader, doc, spec) && read_modes(reader, doc, spec);
    const bool good = fires && use_fits(reader, spec);
    return good ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Finds a store of the game by its word.
 * @param word "bullets", "energy" or "explosives".
 * @return The store, PACK_AMMO_NONE for any other word.
 */
Pack_AmmoStore Pack_AmmoStoreOf(const char *word) {
    for (int store = PACK_AMMO_BULLETS; store < PACK_AMMO_POOL; ++store) {
        if (strcmp(STORES[store], word) == 0)
            return (Pack_AmmoStore)store;
    }
    return PACK_AMMO_NONE;
}

/**
 * Tells whether the contract keeps an id for itself, so that no pool may take it.
 * @param id The id.
 * @return True for none, bullets, energy, explosives, power, thrown and melee.
 */
bool Pack_AmmoReserved(const char *id) {
    bool reserved = strcmp(id, STORES[PACK_AMMO_NONE]) == 0;
    for (size_t i = 0; i < sizeof GROUPS / sizeof *GROUPS; ++i)
        reserved = reserved || strcmp(id, GROUPS[i].id) == 0;
    return reserved;
}

/**
 * Reads the document of a weapon.
 * @param json The document bytes.
 * @param size Their count.
 * @param id The id the document must carry.
 * @param source The files and the pools of the pack.
 * @param out Receives the weapon, empty on failure.
 * @param why Receives the field that is wrong.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int Pack_WeaponParse(const void *json, size_t size, const char *id, const Pack_WeaponSource *source, Pack_WeaponSpec *out,
                     char *why, size_t capacity) {
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_WeaponSpec){};
    const bool named = json && id && source;
    const bool asked = named && source->has;
    if (!asked || !why || capacity == 0)
        return MOTECH_ERR_INVALID;
    why[0] = '\0';
    const Reader reader = {.source = source, .why = why, .capacity = capacity};
    Com_Json *doc = Com_JsonParse(json, size);
    const int status = read_document(&reader, doc, id, out);
    Com_JsonFree(doc);
    if (status != MOTECH_OK)
        Pack_WeaponFree(out);
    return status;
}

/**
 * Releases what a weapon holds and empties it.
 * @param spec The weapon.
 */
void Pack_WeaponFree(Pack_WeaponSpec *spec) {
    if (!spec)
        return;
    for (size_t i = 0; i < PACK_DETAILS; ++i)
        free(spec->views[i].joints);
    *spec = (Pack_WeaponSpec){};
}
