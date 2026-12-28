/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of data/<pack>/pickups.json and the registry that answers for the game and for every pack alike. */
#include "assets/pack_pickup.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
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
    va_list args;
    va_start(args, format);
    if (why && capacity) (void)vsnprintf(why, capacity, format, args);
    va_end(args);
    return MOTECH_ERR_FORMAT;
}

const char *Pack_PickupRoleName(Pack_PickupRole role)
{
    return k_roles[role];
}

/* ---- the reader ---- */

/** @return True for an object that holds each required key and no key outside of both lists. */
static bool members(const Com_Json *object, const char *const *required, const char *const *optional)
{
    if (!Com_JsonIsObject(object)) return false;
    size_t known = 0;
    for (; required[known]; ++known)
        if (!Com_JsonContains(object, required[known])) return false;
    for (size_t i = 0; optional[i]; ++i) known += Com_JsonContains(object, optional[i]) ? 1 : 0;
    return Com_JsonSize(object) == known;
}

/** Copies a text of 1 to capacity - 1 bytes. */
static bool text(const Com_Json *object, const char *key, char *out, size_t capacity)
{
    size_t length = 0;
    const char *value = Com_JsonGetString(Com_JsonMember(object, key), &length);
    if (!value || !length || length >= capacity || strlen(value) != length) return false;
    memcpy(out, value, length + 1);
    return true;
}

static bool number(const Com_Json *object, const char *key, float *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsNumber(value)) return false;
    *out = (float)Com_JsonGetNumber(value);
    return true;
}

/** Copies a path that names a file of the kind in the pack. */
static bool file(const Reader *r, const Com_Json *object, const char *key, MoTechAssetKind kind, char *out)
{
    return text(object, key, out, PACK_PICKUP_PATH_BYTES) && motech_pack_classify(out) == kind &&
           motech_vfs_exists(r->vfs, out);
}

static bool read_motion(const Com_Json *item, Pack_PickupMotion *out)
{
    static const char *const keys[] = {"spin", "bob_height", "bob_seconds", "scale", "pulse", "pulse_seconds", nullptr};
    return members(item, keys, k_none) && number(item, "spin", &out->spin) &&
           number(item, "bob_height", &out->bob_height) && number(item, "bob_seconds", &out->bob_seconds) &&
           number(item, "scale", &out->scale) && number(item, "pulse", &out->pulse) &&
           number(item, "pulse_seconds", &out->pulse_seconds);
}

static bool read_light(const Com_Json *item, Pack_PickupLight *out)
{
    static const char *const keys[] = {"color", "radius", "intensity", nullptr};
    const Com_Json *color = Com_JsonMember(item, "color");
    if (!members(item, keys, k_none) || !Com_JsonIsArray(color) || Com_JsonSize(color) != 3) return false;
    for (size_t i = 0; i < 3; ++i) {
        if (!Com_JsonIsNumber(Com_JsonAt(color, i))) return false;
        out->color[i] = (float)Com_JsonGetNumber(Com_JsonAt(color, i));
    }
    /* A pickup that throws no light leaves the member out, so a light of no size is a slip. */
    return number(item, "radius", &out->radius) && number(item, "intensity", &out->intensity) && out->radius > 0;
}

/** Names the part of a pickup that is wrong. @return MOTECH_ERR_FORMAT. */
static int bad(const Reader *r, const char *what)
{
    return refuse(r->why, r->capacity, "data/%s/pickups.json: pickup %s, %s: %s", r->pack, r->id, r->part, what);
}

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

/** Reads the word of a role. @return The role, PACK_ROLE_COUNT for no such word. */
static Pack_PickupRole read_role(const Com_Json *item)
{
    char word[16] = "";
    int role = 0;
    if (!text(item, "role", word, sizeof word)) return PACK_ROLE_COUNT;
    while (role < PACK_ROLE_COUNT && strcmp(word, k_roles[role]) != 0) ++role;
    return (Pack_PickupRole)role;
}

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
        (void)snprintf(look->voice, sizeof look->voice, "%s%s%s", out->id, mode ? "." : "", mode ? k_modes[mode] : "");
    }
    return MOTECH_OK;
}

static int read_document(Reader *r, const Com_Json *root, Pack_PickupSet *out)
{
    static const char *const keys[] = {"schema", "pack", "pickups", nullptr};
    char schema[32], pack[PACK_ID_BYTES];
    const Com_Json *list = Com_JsonMember(root, "pickups");
    if (!members(root, keys, k_none) || !text(root, "schema", schema, sizeof schema) ||
        strcmp(schema, PACK_PICKUP_SCHEMA) != 0 || !text(root, "pack", pack, sizeof pack) || strcmp(pack, r->pack) != 0 ||
        !Com_JsonIsArray(list) || !Com_JsonSize(list) || Com_JsonSize(list) > PACK_PICKUPS_MOST) {
        return refuse(r->why, r->capacity, "data/%s/pickups.json: not a " PACK_PICKUP_SCHEMA " document of this pack",
                      r->pack);
    }
    out->defs = calloc(Com_JsonSize(list), sizeof *out->defs);
    if (!out->defs) return MOTECH_ERR_NOMEM;
    int status = MOTECH_OK;
    for (; status == MOTECH_OK && out->count < Com_JsonSize(list); ++out->count)
        status = read_pickup(r, Com_JsonAt(list, out->count), &out->defs[out->count]);
    return status;
}

/* ---- the check, one for the game and for every pack ---- */

static bool within(float value, float low, float high)
{
    return isfinite(value) && value >= low && value <= high;
}

/** @return True for a swing of 0 to most that names how long it takes when it has any. */
static bool swing(float reach, float most, float seconds)
{
    return within(reach, 0, most) && within(seconds, 0, 60) && (reach == 0 || seconds >= 0.1f);
}

/** @return What is wrong with a look, or nullptr. */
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

static Pack_PickupDef *find(const Pack_PickupSet *set, const char *id)
{
    for (size_t i = 0; set && i < set->count; ++i)
        if (!strcmp(set->defs[i].id, id)) return &set->defs[i];
    return nullptr;
}

/** @return What is wrong with the item id of a pickup, or nullptr. */
static const char *item_fault(const Pack_PickupSet *set, size_t at)
{
    const uint32_t item = set->defs[at].item;
    if ((set->pack[0] == '\0') != (item != 0)) return "only the game names an item id, and for each pickup";
    for (size_t i = 0; item && i < at; ++i)
        if (set->defs[i].item == item) return "the item id stands twice";
    return nullptr;
}

/** @return What is wrong with a pickup against those before it and those of the game, or nullptr. */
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

static const Pack_PickupSet *set_of(const char *pack)
{
    for (size_t i = 0; i < s_count; ++i)
        if (!strcmp(s_sets[i].pack, pack)) return &s_sets[i];
    return nullptr;
}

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

/** The set of the game, registered on the first question like any other. The program cannot run without it. */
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

int Pack_PickupsRead(const MoTechVfs *vfs, const char *pack, Pack_PickupSet *out, char *why, size_t capacity)
{
    char path[PACK_ID_BYTES + 32];
    void *bytes = nullptr;
    size_t size = 0;
    *out = (Pack_PickupSet){0};
    (void)snprintf(out->pack, sizeof out->pack, "%s", pack);
    (void)snprintf(path, sizeof path, "data/%s/pickups.json", pack);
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

void Pack_PickupsFree(Pack_PickupSet *set)
{
    free(set->defs);
    *set = (Pack_PickupSet){0};
}

int Pack_PickupsRegister(Pack_PickupSet *set, char *why, size_t capacity)
{
    (void)base_set();
    return take(set, why, capacity);
}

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

void Pack_PickupsClose(void)
{
    for (size_t i = 0; i < s_count; ++i) free(s_sets[i].defs);
    free(s_sets);
    s_sets = nullptr;
    s_count = 0;
    s_looks = 0;
}

const Pack_PickupSet *Pack_PickupsOf(const char *pack)
{
    (void)base_set();
    return set_of(pack);
}

const Pack_PickupDef *Pack_PickupByItem(uint32_t item)
{
    const Pack_PickupSet *base = base_set();
    for (size_t i = 0; i < base->count; ++i)
        if (base->defs[i].item == item) return &base->defs[i];
    return nullptr;
}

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

void Pack_PickupHide(const Pack_PickupView *view, const char *why)
{
    Pack_PickupDef *def = view->pack[0] ? find(set_of(view->pack), view->def->id) : nullptr;
    if (!def || def->hidden) return;
    def->hidden = true;
    (void)fprintf(stderr, "pickups: %s:%s is hidden: %s\n", view->pack, def->id, why);
}
