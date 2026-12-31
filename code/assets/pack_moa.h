/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MoA scripts of packs: data/<pack>/scripts/weapons/<script>.wasm and data/<pack>/scripts/levels/<script>.wasm.
 * The MoA plugin of MoTech runs them. This binds the play modules of the game (code/assets/moa) to it and holds each kind of
 * script to its own modules and limits. A build without RAGE_MOA has none of it (cmake/moa.cmake).
 *
 * The caller owns the world. A query reads it and changes nothing. A command changes it, after its handler ended without a
 * fault, and what it changes belongs to the tick state of the caller.
 */
#ifndef PACK_MOA_H
#define PACK_MOA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_weapon.h"
#include "motech/pack.h"
#include "motech_moa.h"

/** What a script drives. */
typedef enum Pack_MoaKind { PACK_MOA_WEAPON, PACK_MOA_LEVEL, PACK_MOA_KINDS } Pack_MoaKind;

/** The buttons of the holder of a weapon. A holder who may not attack is barred and holds none. */
typedef struct Pack_MoaButtons {
    bool primary, second;
    bool second_pressed; /* the second button went down in this tick */
    bool is_bot;         /* a bot has the first button alone */
    bool is_barred;
} Pack_MoaButtons;

/** One shot as the script fires it. The caller owns the pellets, the aim, the flight and the hits. */
typedef struct Pack_MoaShot {
    uint32_t mode;
    float damage;      /* health points of each pellet */
    float speed_share; /* of the speed of a projectile */
} Pack_MoaShot;

/** The weapons of the game, behind play::arms. The object of a script is a weapon that a fighter holds. Every member is needed. */
typedef struct Pack_MoaArms {
    void *self;
    const Pack_WeaponSpec *(*spec)(void *self, MoaEntity weapon); /* nullptr faults the script */
    Pack_MoaButtons (*buttons)(void *self, MoaEntity weapon);
    int32_t (*rounds)(void *self, MoaEntity weapon, uint32_t mode); /* those in the magazine among them */
    void (*spend)(void *self, MoaEntity weapon, uint32_t mode, int32_t rounds);
    void (*fire)(void *self, MoaEntity weapon, const Pack_MoaShot *shot);
    void (*use_mode)(void *self, MoaEntity weapon, uint32_t mode);
    void (*show)(void *self, MoaEntity weapon, Pack_ViewClipId clip);
} Pack_MoaArms;

/** The way of a lift or a platform from its place and back. Metres, seconds and radians. */
typedef struct Pack_MoaPath {
    float rise_m, run_m, heading_rad, move_s, go_delay_s, return_delay_s;
} Pack_MoaPath;

/** A trigger zone. wait_s is the time to its next use. */
typedef struct Pack_MoaZone {
    float wait_s, damage;
    bool once;
    uint32_t light_group;
    float light_level;
} Pack_MoaZone;

/** A flashing light. runs starts it with the level. */
typedef struct Pack_MoaLamp {
    uint32_t light_group;
    float lit_level, dark_level, lit_s, dark_s;
    bool runs;
} Pack_MoaLamp;

/**
 * The objects of a level, behind play::mechanism and play::beacon. Every member is needed. A query that returns false faults
 * the script, as for an object that has no such values.
 */
typedef struct Pack_MoaObjects {
    void *self;
    bool (*path)(void *self, MoaEntity object, Pack_MoaPath *out);
    bool (*zone)(void *self, MoaEntity object, Pack_MoaZone *out);
    bool (*lamp)(void *self, MoaEntity object, Pack_MoaLamp *out);
    size_t (*links)(void *self, MoaEntity object, const MoaEntity **out); /* what a signal reaches, in the order of the ids */
} Pack_MoaObjects;

/** What a host is made with. */
typedef struct Pack_MoaConfig {
    Pack_MoaKind kind;
    const MoTechHost *host;
    uint32_t most;                /* the most objects with a script at once */
    MoTechMoaScene scene;
    MoTechMoaCues cues;
    const Pack_MoaArms *arms;       /* with PACK_MOA_WEAPON alone */
    const Pack_MoaObjects *objects; /* with PACK_MOA_LEVEL alone */
} Pack_MoaConfig;

/** The scripts of one kind. */
typedef struct Pack_Moa Pack_Moa;

/**
 * Makes the host of one kind of script.
 * @param config What it is made with. The callbacks are copied, and what they point at outlives the host.
 * @param out Receives the host.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_CONTRACT for a missing callback or a refusal of motech_moa_create.
 */
[[nodiscard]] int Pack_MoaCreate(const Pack_MoaConfig *config, Pack_Moa **out);

/**
 * Releases a host with its scripts.
 * @param moa The host, nullptr for none.
 */
void Pack_MoaDestroy(Pack_Moa *moa);

/**
 * Loads a script of a pack. A script that other packs carry byte for byte is loaded once.
 * @param moa The host.
 * @param vfs The mounted packs.
 * @param pack The pack id.
 * @param script The name of the script, without its ending.
 * @return MOTECH_OK, also for one that is loaded, MOTECH_ERR_INVALID for a bad name, MOTECH_ERR_NOT_FOUND without the file,
 *         MOTECH_ERR_FORMAT for a module that is refused, as for one outside the modules of its kind, or MOTECH_ERR_NOMEM.
 */
[[nodiscard]] int Pack_MoaLoad(Pack_Moa *moa, const MoTechVfs *vfs, const char *pack, const char *script);

/** A script of a pack at an object. */
typedef struct Pack_MoaPlace {
    const char *pack, *script;
    const char *behavior; /* the entity name in the script, such as Weapon */
    MoaEntity object;
} Pack_MoaPlace;

/**
 * Gives an object a script with a fresh state.
 * @param moa The host.
 * @param place The script and the object.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a script that is not loaded or a refusal of motech_moa_attach.
 */
[[nodiscard]] int Pack_MoaAttach(Pack_Moa *moa, const Pack_MoaPlace *place);

/**
 * Takes the scripts of an object away.
 * @param moa The host.
 * @param object The object.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND for an object without one.
 */
int Pack_MoaDetach(Pack_Moa *moa, MoaEntity object);

/**
 * Tells an object that something touches it in this tick.
 * @param moa The host.
 * @param object The object.
 * @param actor What touches it.
 * @return MOTECH_OK or a refusal of motech_moa_send.
 */
[[nodiscard]] int Pack_MoaTouch(Pack_Moa *moa, MoaEntity object, MoaEntity actor);

/**
 * Steps every script by one tick of the engine.
 * @param moa The host.
 * @return MOTECH_OK or a refusal of motech_moa_tick.
 */
[[nodiscard]] int Pack_MoaTick(Pack_Moa *moa);

/**
 * Reads one state field of a script.
 * @param moa The host.
 * @param field The object, its behavior and the field.
 * @param out Receives the value.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
[[nodiscard]] int Pack_MoaField(const Pack_Moa *moa, const MoTechMoaField *field, MoaValue *out);

/**
 * Makes the part of the tick state that saves, restores and hashes every script of the host.
 * @param moa The host. It outlives the part and has the same scripts loaded at a save and at its restore.
 * @param out Receives the part, named moa.weapons or moa.levels.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
[[nodiscard]] int Pack_MoaStatePart(Pack_Moa *moa, MoTechStatePart *out);

#endif
