/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of data/<pack>/pickups.json and the registry that answers for the game and for every pack alike. */
#include "assets/pack_pickup.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

static const char *const k_roles[PACK_ROLE_COUNT] = {"health", "armor", "powerup", "ammo", "weapon", "flag", "key"};
static const char *const k_modes[PACK_PICKUP_MODES] = {"base", "singleplayer", "multiplayer"};
static const char *const k_none[] = {nullptr};

static Pack_PickupSet *s_sets; /* the set of the game first, then those of the packs as they came */
static size_t s_count;
static uint32_t s_looks;

/** Where the reader stands and where its reason goes. */
typedef struct Reader {
    const MoTechVfs *vfs;
    const char *pack, *id, *part;
    char *why;
    size_t capacity;
} Reader;

/** Writes the reason of a refusal. @return MOTECH_ERR_FORMAT. */
[[gnu::format(printf, 3, 4)]] static int refuse(char *why, size_t capacity, const char *format, ...)
{
    if (!why || !capacity) return MOTECH_ERR_FORMAT;
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(why, capacity, format, args);
    va_end(args);
    if (length < 0) why[0] = '\0';
    return MOTECH_ERR_FORMAT;
}

/**
 * Names a role as pickups.json does.
 * @param role The role.
 * @return The word.
 */
const char *Pack_PickupRoleName(Pack_PickupRole role)
{
    return k_roles[role];
}

/* ---- the reader ---- */

/**
 * Compares the keys of an object with those it may hold.
 * @param object The object.
 * @param required The keys it must hold, ended by null.
 * @param optional The keys it may hold, ended by null.
 * @return True for an object with each required key and no unknown one.
 */
static bool members(const Com_Json *object, const char *const *required, const char *const *optional)
{
    if (!Com_JsonIsObject(object)) return false;
    size_t known = 0;
    for (; required[known]; ++known)
        if (!Com_JsonContains(object, required[known])) return false;
    for (size_t i = 0; optional[i]; ++i) known += Com_JsonContains(object, optional[i]) ? 1 : 0;
    return Com_JsonSize(object) == known;
}

/**
 * Copies a text that is not empty.
 * @param object The object.
 * @param key The member.
 * @param out Receives the value.
 * @param capacity Size of out.
 * @return True when it is there and in form.
 */
static bool text(const Com_Json *object, const char *key, char *out, size_t capacity)
{
    size_t length = 0;
    const char *value = Com_JsonGetString(Com_JsonMember(object, key), &length);
    if (!value || strlen(value) != length) return false;
    if (length == 0 || length >= capacity) return false;
    memcpy(out, value, length + 1);
    return true;
}

/**
 * Reads a number.
 * @param object The object.
 * @param key The member.
 * @param out Receives the value.
 * @return True when it is there and in form.
 */
static bool number(const Com_Json *object, const char *key, float *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsNumber(value)) return false;
    *out = (float)Com_JsonGetNumber(value);
    return true;
}

/**
 * Copies a path that names a file of the pack.
 * @param r The reader.
 * @param object The object.
 * @param key The member.
 * @param kind The kind of the file.
 * @param out Receives the path.
 * @return True when the pack holds it.
 */
static bool file(const Reader *r, const Com_Json *object, const char *key, MoTechAssetKind kind, char *out)
{
    return text(object, key, out, PACK_PICKUP_PATH_BYTES) && motech_pack_classify(out) == kind &&
           motech_vfs_exists(r->vfs, out);
}

/**
 * Reads the animation of a look.
 * @param item The value.
 * @param out Receives the value.
 * @return True when it is there and in form.
 */
static bool read_motion(const Com_Json *item, Pack_PickupMotion *out)
{
    static const char *const keys[] = {"spin", "bob_height", "bob_seconds", "scale", "pulse", "pulse_seconds", nullptr};
    float *const values[] = {&out->spin, &out->bob_height, &out->bob_seconds, &out->scale, &out->pulse, &out->pulse_seconds};
    if (!members(item, keys, k_none)) return false;
    for (size_t i = 0; keys[i]; ++i)
        if (!number(item, keys[i], values[i])) return false;
    return true;
}

/**
 * Reads the light of a look.
 * @param item The value.
 * @param out Receives the value.
 * @return True when it is there and in form.
 */
static bool read_light(const Com_Json *item, Pack_PickupLight *out)
{
    static const char *const keys[] = {"color", "radius", "intensity", nullptr};
    const Com_Json *color = Com_JsonMember(item, "color");
    if (!members(item, keys, k_none)) return false;
    if (!Com_JsonIsArray(color) || Com_JsonSize(color) != 3) return false;
    for (size_t i = 0; i < 3; ++i) {
        if (!Com_JsonIsNumber(Com_JsonAt(color, i))) return false;
        out->color[i] = (float)Com_JsonGetNumber(Com_JsonAt(color, i));
    }
    /* A pickup that throws no light leaves the member out, so a light of no size is a slip. */
    return number(item, "radius", &out->radius) && number(item, "intensity", &out->intensity) && out->radius > 0;
}

/**
 * Names the part of a pickup that is wrong.
 * @param r The reader.
 * @param what What is wrong.
 * @return MOTECH_ERR_FORMAT.
 */
static int bad(const Reader *r, const char *what)
{
    return refuse(r->why, r->capacity, "data/%s/pickups.json: pickup %s, %s: %s", r->pack, r->id, r->part, what);
}

/**
 * Reads one look.
 * @param r The reader.
 * @param item The value.
 * @param out Receives the value.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT with the reason.
 */
static int read_look(const Reader *r, const Com_Json *item, Pack_PickupLook *out)
{
    static const char *const required[] = {"model", "animation", nullptr};
    static const char *const optional[] = {"icon", "light", nullptr};
    if (!members(item, required, optional)) return bad(r, "lacks a member or holds an unknown one");
    if (!file(r, item, "model", MOTECH_ASSET_MODEL, out->model)) return bad(r, "the model is no .glb of this pack");
    if (Com_JsonContains(item, "icon") && !file(r, item, "icon", MOTECH_ASSET_IMAGE, out->icon))
        return bad(r, "the icon is no .png of this pack");
    if (!read_motion(Com_JsonMember(item, "animation"), &out->motion)) return bad(r, "the animation is malformed");
    if (Com_JsonContains(item, "light") && !read_light(Com_JsonMember(item, "light"), &out->light))
        return bad(r, "the light is malformed");
    out->there = true;
    return MOTECH_OK;
}

/**
 * Reads the word of a role.
 * @param item The entry of the pickup.
 * @return The role, PACK_ROLE_COUNT for no such word.
 */
static Pack_PickupRole read_role(const Com_Json *item)
{
    char word[16] = "";
    int role = 0;
    if (!text(item, "role", word, sizeof word)) return PACK_ROLE_COUNT;
    while (role < PACK_ROLE_COUNT && strcmp(word, k_roles[role]) != 0) ++role;
    return (Pack_PickupRole)role;
}

/**
 * Reads one entry of the list.
 * @param r The reader.
 * @param item The value.
 * @param out Receives the value.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT with the reason.
 */
static int read_pickup(Reader *r, const Com_Json *item, Pack_PickupDef *out)
{
    static const char *const required[] = {"id", "role", "base", nullptr};
    static const char *const optional[] = {"singleplayer", "multiplayer", nullptr};
    const bool named = text(item, "id", out->id, sizeof out->id);
    r->id = named ? out->id : "without a valid id";
    r->part = "entry";
    if (!named || !members(item, required, optional)) return bad(r, "lacks a member or holds an unknown one");
    out->role = read_role(item);
    if (out->role == PACK_ROLE_COUNT) return bad(r, "the role is unknown");
    for (int mode = 0; mode < PACK_PICKUP_MODES; ++mode) {
        if (!Com_JsonContains(item, k_modes[mode])) continue;
        r->part = k_modes[mode];
        Pack_PickupLook *look = &out->looks[mode];
        const int status = read_look(r, Com_JsonMember(item, k_modes[mode]), look);
        if (status != MOTECH_OK) return status;
        /* An id holds no dot, so the owner of a mode never meets another pickup. */
        static_assert((int)PACK_PICKUP_ID_BYTES + (int)sizeof ".singleplayer" - 1 <= (int)PACK_ID_BYTES);
        if (mode == PACK_PICKUP_BASE)
            Com_Text(look->voice, sizeof look->voice, "%s", out->id);
        else
            Com_Text(look->voice, sizeof look->voice, "%s.%s", out->id, k_modes[mode]);
    }
    return MOTECH_OK;
}

/**
 * Reads the whole document.
 * @param r The reader.
 * @param root The document, null for a text that is no JSON.
 * @param out Receives the pickups.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT with the reason, or MOTECH_ERR_NOMEM.
 */
static int read_document(Reader *r, const Com_Json *root, Pack_PickupSet *out)
{
    static const char *const keys[] = {"schema", "pack", "pickups", nullptr};
    char schema[32], pack[PACK_ID_BYTES];
    const Com_Json *list = Com_JsonMember(root, "pickups");
    const bool known = text(root, "schema", schema, sizeof schema) && strcmp(schema, PACK_PICKUP_SCHEMA) == 0;
    const bool own = text(root, "pack", pack, sizeof pack) && strcmp(pack, r->pack) == 0;
    const size_t listed = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    const bool fits = listed > 0 && listed <= PACK_PICKUPS_MOST;
    const bool whole = members(root, keys, k_none) && fits;
    if (!known || !own || !whole) {
        return refuse(r->why, r->capacity, "data/%s/pickups.json: not a " PACK_PICKUP_SCHEMA " document of this pack",
                      r->pack);
    }
    out->defs = calloc(listed, sizeof *out->defs);
    if (!out->defs) return MOTECH_ERR_NOMEM;
    int status = MOTECH_OK;
    for (; status == MOTECH_OK && out->count < listed; ++out->count)
        status = read_pickup(r, Com_JsonAt(list, out->count), &out->defs[out->count]);
    return status;
}

/* ---- the check, one for the game and for every pack ---- */

/**
 * Compares a number with its span.
 * @param value The number.
 * @param low The least.
 * @param high The most.
 * @return True for a finite number inside it.
 */
static bool within(float value, float low, float high)
{
    return isfinite(value) && value >= low && value <= high;
}

/**
 * Checks a movement that comes and goes.
 * @param reach How far it goes.
 * @param most The farthest it may go.
 * @param seconds The time it takes.
 * @return True when both are in their span and a movement names its time.
 */
static bool swing(float reach, float most, float seconds)
{
    const bool timed = reach == 0 || seconds >= 0.1f;
    return timed && within(reach, 0, most) && within(seconds, 0, 60);
}

/**
 * Checks one look.
 * @param look The look.
 * @param game Whether it is one of the game.
 * @return What is wrong with it, or nullptr.
 */
static const char *look_fault(const Pack_PickupLook *look, bool game)
{
    const Pack_PickupMotion *motion = &look->motion;
    const Pack_PickupLight *light = &look->light;
    if (game != (look->native.model != 0) || game != (look->model[0] == '\0')) return "names no model of its own";
    if (!within(motion->spin, -720, 720)) return "spin is out of range";
    if (!swing(motion->bob_height, 2, motion->bob_seconds)) return "the bob is out of range";
    if (!within(motion->scale, 0.01f, 100)) return "scale is out of range";
    if (!swing(motion->pulse, 0.9f, motion->pulse_seconds)) return "the pulse is out of range";
    if (!within(light->radius, 0, 32) || !within(light->intensity, 0, 6)) return "the light is out of range";
    for (int i = 0; i < 3; ++i)
        if (!within(light->color[i], 0, 1)) return "the colour of the light is out of range";
    return nullptr;
}

/**
 * Finds a pickup of a set.
 * @param set The set, or null.
 * @param id The pickup.
 * @return The pickup, or nullptr.
 */
static Pack_PickupDef *find(const Pack_PickupSet *set, const char *id)
{
    for (size_t i = 0; set && i < set->count; ++i)
        if (!strcmp(set->defs[i].id, id)) return &set->defs[i];
    return nullptr;
}

/**
 * Checks the item id of a pickup.
 * @param set The set.
 * @param at The place of the pickup in it.
 * @return What is wrong with it, or nullptr.
 */
static const char *item_fault(const Pack_PickupSet *set, size_t at)
{
    const uint32_t item = set->defs[at].item;
    if ((set->pack[0] == '\0') != (item != 0)) return "only the game names an item id, and for each pickup";
    for (size_t i = 0; item && i < at; ++i)
        if (set->defs[i].item == item) return "the item id stands twice";
    return nullptr;
}

/**
 * Checks a pickup against those before it and those of the game.
 * @param set The set.
 * @param at The place of the pickup in it.
 * @param base The set of the game, null while that one is checked.
 * @return What is wrong with it, or nullptr.
 */
static const char *def_fault(const Pack_PickupSet *set, size_t at, const Pack_PickupSet *base)
{
    const Pack_PickupDef *def = &set->defs[at];
    const bool game = set->pack[0] == '\0';
    if (!motech_pack_name_valid(def->id) || def->id[0] == '_' || def->id[0] == '-') return "the id is malformed";
    if (find(set, def->id) != def) return "the id stands twice";
    const char *fault = item_fault(set, at);
    if (fault) return fault;
    const Pack_PickupDef *placed = game ? nullptr : find(base, def->id);
    if (placed && placed->role != def->role) return "the role is not that of this pickup in the game";
    if (!def->looks[PACK_PICKUP_BASE].there) return "it has no base look";
    for (int mode = 0; !fault && mode < PACK_PICKUP_MODES; ++mode)
        if (def->looks[mode].there) fault = look_fault(&def->looks[mode], game);
    return fault;
}

/**
 * Checks a whole set.
 * @param set The set.
 * @param base The set of the game, null while that one is checked.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int check(const Pack_PickupSet *set, const Pack_PickupSet *base, char *why, size_t capacity)
{
    for (size_t i = 0; i < set->count; ++i) {
        const char *fault = def_fault(set, i, base);
        if (fault)
            return refuse(why, capacity, "data/%s/pickups.json: pickup %s: %s", set->pack, set->defs[i].id, fault);
    }
    return MOTECH_OK;
}

/* ---- the registry ---- */

/**
 * Finds a registered set.
 * @param pack The pack id, empty for the game.
 * @return The set, or nullptr.
 */
static const Pack_PickupSet *set_of(const char *pack)
{
    for (size_t i = 0; i < s_count; ++i)
        if (!strcmp(s_sets[i].pack, pack)) return &s_sets[i];
    return nullptr;
}

/**
 * Checks a set and moves it into the registry.
 * @param set The set.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @return The answers of Pack_PickupsRegister.
 */
static int take(Pack_PickupSet *set, char *why, size_t capacity)
{
    if (set_of(set->pack)) return MOTECH_ERR_EXISTS;
    const int status = check(set, set_of(""), why, capacity);
    if (status != MOTECH_OK) return status;
    Pack_PickupSet *grown = realloc(s_sets, (s_count + 1) * sizeof *grown);
    if (!grown) return MOTECH_ERR_NOMEM;
    s_sets = grown;
    for (size_t i = 0; i < set->count; ++i)
        for (int mode = 0; mode < PACK_PICKUP_MODES; ++mode) set->defs[i].looks[mode].number = s_looks++;
    s_sets[s_count++] = *set;
    *set = (Pack_PickupSet){0};
    return MOTECH_OK;
}

/**
 * Gives the set of the game, registered on the first question like any other. The program cannot run without it.
 * @return The set.
 */
static const Pack_PickupSet *base_set(void)
{
    if (!s_count) {
        char why[256] = "no memory";
        Pack_PickupSet base;
        if (Pack_PickupsBase(&base) != MOTECH_OK || take(&base, why, sizeof why) != MOTECH_OK) {
            (void)fprintf(stderr, "pickups: the set of the game is refused: %s\n", why);
            abort();
        }
    }
    return &s_sets[0];
}

/**
 * Reads data/<pack>/pickups.json.
 * @param vfs Where the pack is mounted.
 * @param pack The pack id, empty for the game.
 * @param out Receives the set, empty for a pack without the file.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of the refusal.
 */
int Pack_PickupsRead(const MoTechVfs *vfs, const char *pack, Pack_PickupSet *out, char *why, size_t capacity)
{
    char path[PACK_ID_BYTES + 32];
    void *bytes = nullptr;
    size_t size = 0;
    *out = (Pack_PickupSet){0};
    Com_Text(out->pack, sizeof out->pack, "%s", pack);
    Com_Text(path, sizeof path, "data/%s/pickups.json", pack);
    if (!motech_vfs_exists(vfs, path)) return MOTECH_OK;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status != MOTECH_OK) {
        (void)refuse(why, capacity, "%s: cannot be read", path);
        return status;
    }
    Com_Json *root = Com_JsonParse(bytes, size);
    motech_vfs_free(bytes);
    Reader reader = {.vfs = vfs, .pack = pack, .why = why, .capacity = capacity};
    status = read_document(&reader, root, out);
    Com_JsonFree(root);
    if (status == MOTECH_OK) status = check(out, base_set(), why, capacity);
    if (status != MOTECH_OK) Pack_PickupsFree(out);
    return status;
}

/**
 * Releases a set that was not registered.
 * @param set The set.
 */
void Pack_PickupsFree(Pack_PickupSet *set)
{
    free(set->defs);
    *set = (Pack_PickupSet){0};
}

/**
 * Checks a set and takes it into the registry.
 * @param set The set.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of the refusal.
 */
int Pack_PickupsRegister(Pack_PickupSet *set, char *why, size_t capacity)
{
    (void)base_set();
    return take(set, why, capacity);
}

/**
 * Empties the registry, then takes the set of every additive pack.
 * @param vfs Where the packs are mounted.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of the refusal.
 */
int Pack_PickupsOpen(const MoTechVfs *vfs, char *why, size_t capacity)
{
    int status = MOTECH_OK;
    Pack_PickupsClose();
    for (size_t i = 0; status == MOTECH_OK && i < Pack_AdditiveCount(); ++i) {
        Pack_PickupSet set;
        status = Pack_PickupsRead(vfs, Pack_AdditiveAt(i)->id, &set, why, capacity);
        if (status == MOTECH_OK && set.count) status = Pack_PickupsRegister(&set, why, capacity);
        Pack_PickupsFree(&set);
    }
    return status;
}

/**
 * Empties the registry.
 */
void Pack_PickupsClose(void)
{
    for (size_t i = 0; i < s_count; ++i) free(s_sets[i].defs);
    free(s_sets);
    s_sets = nullptr;
    s_count = 0;
    s_looks = 0;
}

/**
 * Finds the set of a pack.
 * @param pack The pack id, empty for the game.
 * @return The set, or nullptr.
 */
const Pack_PickupSet *Pack_PickupsOf(const char *pack)
{
    (void)base_set();
    return set_of(pack);
}

/**
 * Finds the pickup that the game places under an item id.
 * @param item The item id.
 * @return The pickup, or nullptr.
 */
const Pack_PickupDef *Pack_PickupByItem(uint32_t item)
{
    const Pack_PickupSet *base = base_set();
    for (size_t i = 0; i < base->count; ++i)
        if (base->defs[i].item == item) return &base->defs[i];
    return nullptr;
}

/**
 * Finds how a pickup shows.
 * @param theme The pack that dresses it, empty for the game.
 * @param id The pickup.
 * @param mode The mode in play.
 * @param out Receives the answer.
 * @return False when no set has the pickup.
 */
bool Pack_PickupResolve(const char *theme, const char *id, Pack_PickupMode mode, Pack_PickupView *out)
{
    const Pack_PickupSet *set = Pack_PickupsOf(theme);
    const Pack_PickupDef *def = find(set, id);
    if (!def || def->hidden) {
        set = base_set();
        def = find(set, id);
    }
    if (!def) return false;
    *out = (Pack_PickupView){set->pack, def, &def->looks[def->looks[mode].there ? mode : PACK_PICKUP_BASE]};
    return true;
}

/**
 * Hides a pickup of a pack whose model does not load.
 * @param view The pickup as the registry answered.
 * @param why The reason.
 */
void Pack_PickupHide(const Pack_PickupView *view, const char *why)
{
    Pack_PickupDef *def = view->pack[0] ? find(set_of(view->pack), view->def->id) : nullptr;
    if (!def || def->hidden) return;
    def->hidden = true;
    (void)fprintf(stderr, "pickups: %s:%s is hidden: %s\n", view->pack, def->id, why);
}
