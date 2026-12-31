/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The registry of what fighters pick up (monkeywars.pickup/1): how each pickup looks, moves, shines and sounds.
 *
 * A set belongs to one pack. The set of the game has the empty pack id and is written in pack_pickup_base.c. An additive pack
 * brings its own in data/<pack>/pickups.json. Both pass the one check of Pack_PickupsRegister. A set never says what a pickup
 * does to a fighter. That stays a rule of the game, so a theme changes no match.
 */
#ifndef PACK_PICKUP_H
#define PACK_PICKUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"
#include "motech/pack.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The schema member of data/<pack>/pickups.json. */
#define PACK_PICKUP_SCHEMA "monkeywars.pickup/1"

enum {
    PACK_PICKUPS_MOST = 256,
    PACK_PICKUP_ID_BYTES = 49, /* leaves room in the id of a cue owner for the name of a mode */
    PACK_PICKUP_PATH_BYTES = 160
};

/** The turn of the pickups of the game in degrees a second: five in each of the fifteen time units of a second. */
constexpr float PACK_PICKUP_GAME_SPIN = 75.0f;
/** The effect that a pickup of the game comes back with. */
enum { PACK_PICKUP_GAME_RETURN = 285 };

/** What a pickup is for. */
typedef enum Pack_PickupRole {
    PACK_ROLE_HEALTH,
    PACK_ROLE_ARMOR,
    PACK_ROLE_POWERUP,
    PACK_ROLE_AMMO,
    PACK_ROLE_WEAPON,
    PACK_ROLE_FLAG,
    PACK_ROLE_KEY,
    PACK_ROLE_COUNT
} Pack_PickupRole;

/** The looks of a pickup. The base one is always there and stands in for a mode that brings none. */
typedef enum Pack_PickupMode {
    PACK_PICKUP_BASE,
    PACK_PICKUP_SINGLEPLAYER,
    PACK_PICKUP_MULTIPLAYER,
    PACK_PICKUP_MODES
} Pack_PickupMode;

/** How a pickup moves on the spot. */
typedef struct Pack_PickupMotion {
    float spin;                    /* degrees a second */
    float bob_height, bob_seconds; /* metres it rises and the time of one rise and fall */
    float scale;                   /* 1 for the size of the model */
    float pulse, pulse_seconds;    /* the share of the scale that comes and goes, and the time of one beat */
} Pack_PickupMotion;

/** The light a pickup throws. It beats with the pulse. */
typedef struct Pack_PickupLight {
    float color[3]; /* 0 to 1 */
    float radius;   /* metres, 0 for a pickup that throws none */
    float intensity;
} Pack_PickupLight;

/** What the set of the game names by number. An additive pack leaves all of it 0. */
typedef struct Pack_PickupNative {
    uint32_t model;    /* the model id */
    uint32_t sound;    /* the cue at the fighter, 0 for none */
    uint32_t announce; /* the cue with no place, 0 for none */
    uint32_t effect;   /* the effect as it comes back, 0 for none */
} Pack_PickupNative;

/** One look of a pickup. */
typedef struct Pack_PickupLook {
    bool there;
    char model[PACK_PICKUP_PATH_BYTES]; /* empty in the set of the game */
    char icon[PACK_PICKUP_PATH_BYTES];  /* empty when it has none */
    char voice[PACK_ID_BYTES];          /* the owner of its cues in cues.json, empty in the set of the game */
    uint32_t number;                    /* counts the looks of all sets, for the key of the loaded model */
    Pack_PickupMotion motion;
    Pack_PickupLight light;
    Pack_PickupNative native;
} Pack_PickupLook;

/** One pickup of a set. */
typedef struct Pack_PickupDef {
    char id[PACK_PICKUP_ID_BYTES];
    Pack_PickupRole role;
    uint32_t item; /* the item id of the game that places it, 0 in an additive pack */
    bool hidden;   /* a model of it did not load, so the set of the game stands in */
    Pack_PickupLook looks[PACK_PICKUP_MODES];
} Pack_PickupDef;

/** The pickups of one pack. */
typedef struct Pack_PickupSet {
    char pack[PACK_ID_BYTES]; /* empty for the game */
    Pack_PickupDef *defs;
    size_t count;
} Pack_PickupSet;

/** The answer of the registry for one pickup. */
typedef struct Pack_PickupView {
    const char *pack; /* the pack that dresses it, empty for the game */
    const Pack_PickupDef *def;
    const Pack_PickupLook *look;
} Pack_PickupView;

/**
 * Reads data/<pack>/pickups.json. A pack without the file has an empty set.
 * @param vfs Where the pack is mounted.
 * @param pack The pack id.
 * @param out Receives the set, which Pack_PickupsFree releases. It is empty after a failure.
 * @param why Receives the file and the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT, MOTECH_ERR_NOMEM or the status of a file that does not read.
 */
int Pack_PickupsRead(const MoTechVfs *vfs, const char *pack, Pack_PickupSet *out, char *why, size_t capacity);

/**
 * Releases a set that was not registered.
 * @param set The set, empty afterwards.
 */
void Pack_PickupsFree(Pack_PickupSet *set);

/**
 * Checks a set and takes it into the registry.
 * @param set The set. The registry owns its pickups after MOTECH_OK, and *set is empty then.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT, MOTECH_ERR_EXISTS for a pack that is registered already, or MOTECH_ERR_NOMEM.
 */
int Pack_PickupsRegister(Pack_PickupSet *set, char *why, size_t capacity);

/**
 * Empties the registry, then reads and registers the set of every accepted additive pack.
 * @param vfs Where the packs are mounted.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return The answers of Pack_PickupsRead and Pack_PickupsRegister.
 */
int Pack_PickupsOpen(const MoTechVfs *vfs, char *why, size_t capacity);

/** Empties the registry. The next question fills in the set of the game again. */
void Pack_PickupsClose(void);

/**
 * Finds the set of a pack.
 * @param pack The pack id, empty for the game.
 * @return The set, or nullptr for a pack that brings none.
 */
const Pack_PickupSet *Pack_PickupsOf(const char *pack);

/**
 * Finds the pickup that the game places under an item id.
 * @param item The item id.
 * @return The pickup of the game, or nullptr for an item that is no pickup.
 */
const Pack_PickupDef *Pack_PickupByItem(uint32_t item);

/**
 * Finds how a pickup shows. The pack of the theme comes first, then the game. In each, the look of the mode comes before the
 * base one.
 * @param theme The pack that dresses the floor or the arena, empty for the game.
 * @param id The pickup.
 * @param mode The mode in play.
 * @param out Receives the answer.
 * @return False when neither set has the pickup.
 */
bool Pack_PickupResolve(const char *theme, const char *id, Pack_PickupMode mode, Pack_PickupView *out);

/**
 * Hides a pickup of an additive pack whose model does not load, so that the set of the game stands in.
 * @param view The answer that named it.
 * @param why The reason, which goes to stderr.
 */
void Pack_PickupHide(const Pack_PickupView *view, const char *why);

/**
 * Names a role as pickups.json does.
 * @param role The role, below PACK_ROLE_COUNT.
 * @return The word.
 */
const char *Pack_PickupRoleName(Pack_PickupRole role);

/* ---- pack_pickup_base.c ---- */

/**
 * Writes the set of the game.
 * @param out Receives the set.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int Pack_PickupsBase(Pack_PickupSet *out);

#ifdef __cplusplus
}
#endif

#endif
