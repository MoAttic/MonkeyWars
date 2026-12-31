/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "assets/pack_moa.h"

#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

extern const uint8_t pack_moa_table_data[];
extern const size_t pack_moa_table_size;

static const char ARMS[] = "play::arms@1";
static const char MECHANISM[] = "play::mechanism@1";
static const char BEACON[] = "play::beacon@1";

enum { GRANTS_MOST = 5, SCRIPT_BYTES = 32, PATH_BYTES = 160, LINE_BYTES = 200 };

/** What a kind of script may use and how much of it. */
typedef struct Rule {
    const char *folder, *part;
    const char *grants[GRANTS_MOST];
    size_t grant_count;
    MoaLimits limits;
    uint32_t events; /* the most that the commands of one call may cause */
} Rule;

/* The state, the fuel and the commands are those of the contract page Games/MonkeyWars/ModExtractionTiers. The steps are the
 * instructions behind the fuel. */
static const Rule RULES[] = {
    [PACK_MOA_WEAPON] = {.folder = "weapons",
                         .part = "moa.weapons",
                         .grants = {"engine::entity@1", "engine::sound@1", ARMS},
                         .grant_count = 3,
                         .limits = {.memory_pages = 2,
                                    .state_bytes = 64,
                                    .stack_bytes = 4096,
                                    .commands_per_event = 8,
                                    .fuel_per_event = 1000,
                                    .steps_per_event = 40000},
                         .events = 1},
    [PACK_MOA_LEVEL] = {.folder = "levels",
                        .part = "moa.levels",
                        .grants = {"engine::entity@1", "engine::light@1", "engine::sound@1", MECHANISM, BEACON},
                        .grant_count = 5,
                        .limits = {.memory_pages = 2,
                                   .state_bytes = 256,
                                   .stack_bytes = 4096,
                                   .commands_per_event = 16,
                                   .fuel_per_event = 2000,
                                   .steps_per_event = 80000},
                        .events = 64}};
static_assert(sizeof RULES / sizeof *RULES == PACK_MOA_KINDS, "a rule for each kind");

/* The numbers that weapon scripts name. */
static_assert(PACK_TRIGGER_SINGLE == 0 && PACK_TRIGGER_AUTO == 1 && PACK_TRIGGER_SPIN == 2, "the triggers of play::arms");
static_assert(PACK_TRIGGER_CHARGE == 3 && PACK_TRIGGER_DRAW == 4, "the held triggers of play::arms");
static_assert(PACK_SECOND_NONE == 0 && PACK_SECOND_MODE_SWAP == 1, "the second button of play::arms");
static_assert(PACK_SECOND_FIRE == 2 && PACK_SECOND_AMMO_SWAP == 3, "the second button of play::arms");

/** The struct Mode of play::arms. */
typedef struct ScriptMode {
    uint8_t trigger;
    float damage, interval_s, windup_s;
    int32_t cost, magazine;
    float reload_s;
} ScriptMode;

/** A script of a pack and the module that runs it. */
typedef struct Script {
    char pack[PACK_WEAPON_NAME_BYTES], name[SCRIPT_BYTES];
    char unit[MOTECH_MOA_NAME_BYTES]; /* the script with a digest of its bytes, so packs that share a script share the module */
} Script;

struct Pack_Moa {
    MoTechMoa *plugin;
    const Rule *rule;
    const MoTechHost *host;
    Pack_MoaArms arms;
    Pack_MoaObjects objects;
    Script *scripts;
    size_t script_count;
    int touch, signalled;
};

/* ---- play::arms ---- */

/** Finds a mode of a weapon. @return The mode, nullptr without the weapon or the mode. */
static const Pack_WeaponMode *mode_of(const Pack_Moa *moa, const MoaValue *args) {
    const Pack_WeaponSpec *spec = moa->arms.spec(moa->arms.self, args[0].as.entity);
    return spec && args[1].as.natural < spec->mode_count ? &spec->modes[args[1].as.natural] : nullptr;
}

/** Tells whether a command names a mode of its weapon. One that does not is logged and does nothing. */
static bool has_mode(const Pack_Moa *moa, const MoaValue *args) {
    const bool there = mode_of(moa, args) != nullptr;
    if (!there)
        moa->host->log(moa->host, MOTECH_LOG_WARN, "moa: a script names a fire mode that its weapon does not have");
    return there;
}

static bool arms_buttons(void *user, const MoaValue *args, size_t, MoaValue *, void *bytes) {
    static_assert(sizeof(Pack_MoaButtons) == 5, "the struct Buttons of play::arms");
    const Pack_Moa *moa = user;
    const Pack_MoaButtons buttons = moa->arms.buttons(moa->arms.self, args[0].as.entity);
    memcpy(bytes, &buttons, sizeof buttons);
    return true;
}

static bool arms_second_button(void *user, const MoaValue *args, size_t, MoaValue *result, void *) {
    const Pack_Moa *moa = user;
    const Pack_WeaponSpec *spec = moa->arms.spec(moa->arms.self, args[0].as.entity);
    result->as.natural = spec ? (uint64_t)spec->second_button : 0;
    return spec != nullptr;
}

static bool arms_modes(void *user, const MoaValue *args, size_t, MoaValue *result, void *) {
    const Pack_Moa *moa = user;
    const Pack_WeaponSpec *spec = moa->arms.spec(moa->arms.self, args[0].as.entity);
    result->as.natural = spec ? spec->mode_count : 0;
    return spec != nullptr;
}

static bool arms_mode(void *user, const MoaValue *args, size_t, MoaValue *, void *bytes) {
    static_assert(sizeof(ScriptMode) == 28, "the struct Mode of play::arms");
    const Pack_Moa *moa = user;
    const Pack_WeaponMode *mode = mode_of(moa, args);
    if (!mode)
        return false;
    const Pack_WeaponAmmo *ammo = &moa->arms.spec(moa->arms.self, args[0].as.entity)->ammo;
    const ScriptMode out = {.trigger = (uint8_t)mode->trigger,
                            .damage = mode->damage,
                            .interval_s = mode->interval,
                            .windup_s = mode->windup,
                            .cost = ammo->store == PACK_AMMO_NONE ? 0 : (int32_t)mode->cost,
                            .magazine = (int32_t)ammo->magazine,
                            .reload_s = ammo->reload_seconds};
    memcpy(bytes, &out, sizeof out);
    return true;
}

static bool arms_rounds(void *user, const MoaValue *args, size_t, MoaValue *result, void *) {
    const Pack_Moa *moa = user;
    if (!mode_of(moa, args))
        return false;
    result->as.integer = moa->arms.rounds(moa->arms.self, args[0].as.entity, (uint32_t)args[1].as.natural);
    return true;
}

static void arms_spend(void *user, const MoaValue *args, size_t) {
    const Pack_Moa *moa = user;
    if (has_mode(moa, args))
        moa->arms.spend(moa->arms.self, args[0].as.entity, (uint32_t)args[1].as.natural, (int32_t)args[2].as.integer);
}

static void arms_fire(void *user, const MoaValue *args, size_t) {
    const Pack_Moa *moa = user;
    const Pack_MoaShot shot = {
        .mode = (uint32_t)args[1].as.natural, .damage = args[2].as.f32, .speed_share = args[3].as.f32};
    if (has_mode(moa, args))
        moa->arms.fire(moa->arms.self, args[0].as.entity, &shot);
}

static void arms_use_mode(void *user, const MoaValue *args, size_t) {
    const Pack_Moa *moa = user;
    if (has_mode(moa, args))
        moa->arms.use_mode(moa->arms.self, args[0].as.entity, (uint32_t)args[1].as.natural);
}

static void arms_show(void *user, const MoaValue *args, size_t) {
    const Pack_Moa *moa = user;
    const Pack_ViewClipId clip = Pack_ViewClipOf(args[1].bytes, args[1].size);
    if (clip == PACK_VIEW_CLIPS)
        moa->host->log(moa->host, MOTECH_LOG_WARN, "moa: a script shows a clip that no weapon has");
    else
        moa->arms.show(moa->arms.self, args[0].as.entity, clip);
}

/* ---- play::mechanism and play::beacon ---- */

static bool mechanism_path(void *user, const MoaValue *args, size_t, MoaValue *, void *bytes) {
    static_assert(sizeof(Pack_MoaPath) == 24, "the struct Path of play::mechanism");
    const Pack_Moa *moa = user;
    Pack_MoaPath path = {};
    const bool found = moa->objects.path(moa->objects.self, args[0].as.entity, &path);
    memcpy(bytes, &path, sizeof path);
    return found;
}

static bool mechanism_zone(void *user, const MoaValue *args, size_t, MoaValue *, void *bytes) {
    static_assert(sizeof(Pack_MoaZone) == 20, "the struct Zone of play::mechanism");
    const Pack_Moa *moa = user;
    Pack_MoaZone zone = {};
    const bool found = moa->objects.zone(moa->objects.self, args[0].as.entity, &zone);
    memcpy(bytes, &zone, sizeof zone);
    return found;
}

static bool beacon_lamp(void *user, const MoaValue *args, size_t, MoaValue *, void *bytes) {
    static_assert(sizeof(Pack_MoaLamp) == 24, "the struct Lamp of play::beacon");
    const Pack_Moa *moa = user;
    Pack_MoaLamp lamp = {};
    const bool found = moa->objects.lamp(moa->objects.self, args[0].as.entity, &lamp);
    memcpy(bytes, &lamp, sizeof lamp);
    return found;
}

/** Sends signalled to each link of an object. The plugin delivers them once the handler ended and logs one it has no room for. */
static void mechanism_signal(void *user, const MoaValue *args, size_t) {
    const Pack_Moa *moa = user;
    const MoTechMoaEvent event = {.event = moa->signalled, .count = 1, .args = {args[1]}};
    const MoaEntity *links = nullptr;
    const size_t count = moa->objects.links(moa->objects.self, args[0].as.entity, &links);
    for (size_t i = 0; i < count; ++i) {
        if (motech_moa_send(moa->plugin, links[i], &event) != MOTECH_OK)
            return;
    }
}

/* ---- the host ---- */

/** Binds the play modules of a kind. */
static int bind_modules(Pack_Moa *moa) {
    static const struct {
        const char *module, *name;
        MoaQuery query;
        MoaCommand command; /* for a row without a query */
    } rows[] = {{ARMS, "buttons", arms_buttons, nullptr},
                {ARMS, "second_button", arms_second_button, nullptr},
                {ARMS, "modes", arms_modes, nullptr},
                {ARMS, "mode", arms_mode, nullptr},
                {ARMS, "rounds", arms_rounds, nullptr},
                {ARMS, "spend", nullptr, arms_spend},
                {ARMS, "fire", nullptr, arms_fire},
                {ARMS, "use_mode", nullptr, arms_use_mode},
                {ARMS, "show", nullptr, arms_show},
                {MECHANISM, "path", mechanism_path, nullptr},
                {MECHANISM, "zone", mechanism_zone, nullptr},
                {MECHANISM, "signal", nullptr, mechanism_signal},
                {BEACON, "lamp", beacon_lamp, nullptr}};
    const bool weapons = moa->rule == &RULES[PACK_MOA_WEAPON];
    int status = MOTECH_OK;
    for (size_t i = 0; status == MOTECH_OK && i < sizeof rows / sizeof *rows; ++i) {
        if ((rows[i].module == ARMS) != weapons)
            continue;
        status = rows[i].query
                     ? motech_moa_bind_query(moa->plugin, rows[i].module, rows[i].name, rows[i].query, moa)
                     : motech_moa_bind_command(moa->plugin, rows[i].module, rows[i].name, rows[i].command, moa);
    }
    return status;
}

/** Tells whether the weapons of a config have every callback. */
static bool arms_whole(const Pack_MoaArms *arms) {
    if (!arms)
        return false;
    const bool asks = arms->spec && arms->buttons && arms->rounds;
    const bool acts = arms->spend && arms->fire && arms->use_mode;
    return asks && acts && arms->show;
}

/** Tells whether the objects of a config have every callback. */
static bool objects_whole(const Pack_MoaObjects *objects) {
    if (!objects)
        return false;
    const bool ways = objects->path && objects->zone;
    return ways && objects->lamp && objects->links;
}

/** Makes the plugin with the limits of the kind and binds the game to it. */
static int open_plugin(Pack_Moa *moa, const Pack_MoaConfig *config) {
    const MoTechMoaConfig plugin = {.table = MOTECH_TABLE_HEADER(MoTechMoaConfig),
                                    .host = config->host,
                                    .capabilities = (const char *)pack_moa_table_data,
                                    .capabilities_bytes = pack_moa_table_size,
                                    .limits = moa->rule->limits,
                                    .max_instances = config->most,
                                    .max_events = moa->rule->events,
                                    .max_loops = config->most,
                                    .scene = config->scene,
                                    .cues = config->cues};
    int status = motech_moa_create(&plugin, &moa->plugin);
    if (status == MOTECH_OK)
        status = bind_modules(moa);
    if (status != MOTECH_OK)
        return status;
    moa->touch = motech_moa_event(moa->plugin, "engine::entity@1", "touch");
    moa->signalled = motech_moa_event(moa->plugin, MECHANISM, "signalled");
    return moa->touch < 0 || moa->signalled < 0 ? MOTECH_ERR_VERSION : MOTECH_OK;
}

int Pack_MoaCreate(const Pack_MoaConfig *config, Pack_Moa **out) {
    if (!config || !out)
        return MOTECH_ERR_INVALID;
    if (!config->host || (unsigned)config->kind >= PACK_MOA_KINDS)
        return MOTECH_ERR_INVALID;
    const bool weapons = config->kind == PACK_MOA_WEAPON;
    if (!(weapons ? arms_whole(config->arms) : objects_whole(config->objects)))
        return MOTECH_ERR_CONTRACT;
    Pack_Moa *moa = calloc(1, sizeof *moa);
    if (!moa)
        return MOTECH_ERR_NOMEM;
    moa->rule = &RULES[config->kind];
    moa->host = config->host;
    if (weapons)
        moa->arms = *config->arms;
    else
        moa->objects = *config->objects;
    const int status = open_plugin(moa, config);
    if (status != MOTECH_OK) {
        Pack_MoaDestroy(moa);
        return status;
    }
    *out = moa;
    return MOTECH_OK;
}

void Pack_MoaDestroy(Pack_Moa *moa) {
    if (!moa)
        return;
    motech_moa_destroy(moa->plugin);
    free(moa->scripts);
    free(moa);
}

/** Finds a loaded script of a pack. */
static const Script *script_of(const Pack_Moa *moa, const char *pack, const char *name) {
    for (size_t i = 0; i < moa->script_count; ++i) {
        const Script *script = &moa->scripts[i];
        if (strcmp(script->pack, pack) == 0 && strcmp(script->name, name) == 0)
            return script;
    }
    return nullptr;
}

/** Tells whether a module runs already for a script of some pack. */
static bool runs(const Pack_Moa *moa, const char *unit) {
    size_t i = 0;
    while (i < moa->script_count && strcmp(moa->scripts[i].unit, unit) != 0)
        ++i;
    return i < moa->script_count;
}

/** Hands the bytes of a script to the plugin, unless another pack brought the same ones. */
static int load_unit(Pack_Moa *moa, Script *script, const void *wasm, size_t size) {
    const uint64_t digest = motech_state_mix(MOTECH_STATE_HASH_START, wasm, size);
    if (!Com_Format(script->unit, sizeof script->unit, "%s-%08x", script->name, (unsigned)(digest & UINT32_MAX)))
        return MOTECH_ERR_INVALID;
    if (runs(moa, script->unit))
        return MOTECH_OK;
    const MoTechMoaSource source = {.name = script->unit,
                                    .wasm = wasm,
                                    .size = size,
                                    .grants = moa->rule->grants,
                                    .grant_count = moa->rule->grant_count};
    return motech_moa_load(moa->plugin, &source);
}

/** Reads a script of a pack, loads its module and lists it. */
static int read_script(Pack_Moa *moa, const MoTechVfs *vfs, const char *path, Script *script) {
    void *wasm = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &wasm, &size);
    if (status != MOTECH_OK)
        return status;
    Script *grown = realloc(moa->scripts, (moa->script_count + 1) * sizeof *grown);
    if (grown)
        moa->scripts = grown;
    status = grown ? load_unit(moa, script, wasm, size) : MOTECH_ERR_NOMEM;
    motech_vfs_free(wasm);
    if (status == MOTECH_OK)
        moa->scripts[moa->script_count++] = *script;
    return status;
}

int Pack_MoaLoad(Pack_Moa *moa, const MoTechVfs *vfs, const char *pack, const char *name) {
    const bool named = pack && name;
    if (!moa || !vfs || !named)
        return MOTECH_ERR_INVALID;
    if (script_of(moa, pack, name))
        return MOTECH_OK;
    Script script = {};
    char path[PATH_BYTES];
    const bool fits = Com_Format(script.pack, sizeof script.pack, "%s", pack) &&
                      Com_Format(script.name, sizeof script.name, "%s", name) &&
                      Com_Format(path, sizeof path, "data/%s/scripts/%s/%s.bin", pack, moa->rule->folder, name);
    if (!fits)
        return MOTECH_ERR_INVALID;
    const int status = read_script(moa, vfs, path, &script);
    if (status != MOTECH_OK) {
        char line[LINE_BYTES];
        Com_Text(line, sizeof line, "moa: %s is refused: %s", path, motech_status_name(status));
        moa->host->log(moa->host, MOTECH_LOG_ERROR, line);
    }
    return status;
}

int Pack_MoaAttach(Pack_Moa *moa, const Pack_MoaPlace *place) {
    if (!moa || !place)
        return MOTECH_ERR_INVALID;
    if (!place->pack || !place->script)
        return MOTECH_ERR_INVALID;
    const Script *script = script_of(moa, place->pack, place->script);
    return script ? motech_moa_attach(moa->plugin, script->unit, place->behavior, place->object) : MOTECH_ERR_NOT_FOUND;
}

MoTechMoa *Pack_MoaPlugin(Pack_Moa *moa) {
    return moa->plugin;
}

int Pack_MoaTouch(Pack_Moa *moa, MoaEntity object, MoaEntity actor) {
    if (!moa || object == 0)
        return MOTECH_ERR_INVALID;
    const MoTechMoaEvent event = {.event = moa->touch, .count = 1, .args = {moa_entity(actor)}};
    return motech_moa_send(moa->plugin, object, &event);
}

int Pack_MoaStatePart(Pack_Moa *moa, MoTechStatePart *out) {
    if (!moa)
        return MOTECH_ERR_INVALID;
    const int status = motech_moa_state_part(moa->plugin, out);
    if (status == MOTECH_OK)
        out->name = moa->rule->part;
    return status;
}
