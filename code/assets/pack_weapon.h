/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The document of one pack weapon, data/<pack>/<weapon>/weapon.json (monkeywars.weapon/1). The schema is
 * code/assets/schemas/monkeywars.weapon.1.schema.json. Lengths are metres, times seconds, angles degrees and damage health points.
 */
#ifndef PACK_WEAPON_H
#define PACK_WEAPON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_attack.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PACK_WEAPON_PATH_BYTES = 160, PACK_WEAPON_NAME_BYTES = 65, PACK_WEAPON_JOINTS = 256, PACK_WEAPON_MODES = 2 };

/** The keys of the wheel a weapon goes to: 1 and 2, 5 and 6, 4, 3 and 7, and 0. A weapon of 3 and 7 is in no loadout: it lies in the
 * arena. One of 0 takes the place of the Warhammer. */
typedef enum Pack_Keys {
    PACK_KEYS_BULLETS, PACK_KEYS_ENERGY, PACK_KEYS_EXPLOSIVES, PACK_KEYS_POWER, PACK_KEYS_MELEE, PACK_KEYS_COUNT
} Pack_Keys;

/** The order of the groups that share keys: that of the game, then the pools, then what is thrown. What is swung has a key alone. */
typedef enum Pack_GroupRank { PACK_RANK_GAME, PACK_RANK_POOL, PACK_RANK_THROWN, PACK_RANK_MELEE } Pack_GroupRank;

/** The first person clips. Those before PACK_VIEW_REQUIRED are in every weapon. */
typedef enum Pack_ViewClipId {
    PACK_VIEW_IDLE, PACK_VIEW_RAISE, PACK_VIEW_LOWER, PACK_VIEW_FIRE, PACK_VIEW_RELOAD, PACK_VIEW_EMPTY, PACK_VIEW_ALT_FIRE,
    PACK_VIEW_SPIN_UP, PACK_VIEW_CHARGE, PACK_VIEW_CLIPS
} Pack_ViewClipId;
enum { PACK_VIEW_REQUIRED = PACK_VIEW_ALT_FIRE };

typedef enum Pack_ViewTagId { PACK_VIEW_MUZZLE, PACK_VIEW_EJECT, PACK_VIEW_TAGS } Pack_ViewTagId;

/** Where a weapon draws its rounds from: nowhere, one of the three stores of the game or a pool that pack.json declares. */
typedef enum Pack_AmmoStore { PACK_AMMO_NONE, PACK_AMMO_BULLETS, PACK_AMMO_ENERGY, PACK_AMMO_EXPLOSIVES, PACK_AMMO_POOL } Pack_AmmoStore;

/** The ammunition of an arena fills a shared pool. The rounds of a power pool come with its weapons alone. */
typedef enum Pack_PoolKind { PACK_POOL_SHARED, PACK_POOL_POWER_PICKUP, PACK_POOL_KINDS } Pack_PoolKind;

/** One entry of ammo_pools in pack.json. The weapons of all packs that name one id share its rounds. */
typedef struct Pack_AmmoPool {
    char id[PACK_WEAPON_NAME_BYTES], title[40];
    Pack_PoolKind kind;
    uint32_t max, start, pickup_amount;
    Pack_AmmoStore fallback; /* the store of the game whose ammunition fills a shared pool, PACK_AMMO_NONE for a power pool */
} Pack_AmmoPool;

/** The details a first person view is drawn in, as the option g_weaponModels names them. */
typedef enum Pack_ViewDetail { PACK_DETAIL_HIGH, PACK_DETAIL_LOW, PACK_DETAILS } Pack_ViewDetail;

typedef enum Pack_FireKind {
    PACK_FIRE_HITSCAN, PACK_FIRE_PROJECTILE, PACK_FIRE_BEAM, PACK_FIRE_MELEE, PACK_FIRE_HOMING, PACK_FIRE_EXPLOSIVE,
    PACK_FIRE_COUNT
} Pack_FireKind;

typedef enum Pack_Trigger {
    PACK_TRIGGER_SINGLE, PACK_TRIGGER_AUTO, PACK_TRIGGER_SPIN, PACK_TRIGGER_CHARGE, PACK_TRIGGER_DRAW, PACK_TRIGGER_COUNT
} Pack_Trigger;

/** What the second button does with a weapon of two modes. PACK_SECOND_NONE is a weapon of one mode. */
typedef enum Pack_SecondButton {
    PACK_SECOND_NONE,
    PACK_SECOND_MODE_SWAP, /* a press turns the fire button to the other mode */
    PACK_SECOND_FIRE,      /* holding it fires the second mode, the fire button the first one */
    PACK_SECOND_AMMO_SWAP  /* a press turns to the other ammunition, which the second mode names */
} Pack_SecondButton;

/** A place, a unit turn x y z w and a size, in the space of the pack. */
typedef struct Pack_WeaponPose {
    float position[3], rotation[4], scale;
} Pack_WeaponPose;

typedef struct Pack_WeaponJoint {
    char name[PACK_WEAPON_NAME_BYTES];
    int32_t parent; /* the place of an earlier joint, -1 for a root */
} Pack_WeaponJoint;

typedef struct Pack_ViewTag {
    uint32_t joint;
    float position[3], rotation[4]; /* in the space of the joint */
} Pack_ViewTag;

/** Where a clip lies in the tracks. frames is 0 for a clip the weapon does not bring. */
typedef struct Pack_ViewClip {
    uint32_t frames, offset;
    float rate; /* frames in a second */
    bool loop;
} Pack_ViewClip;

/** How the turning model stands in a menu bay. */
typedef struct Pack_MenuPreview {
    float scale, yaw, pitch, y_offset, spin_speed;
} Pack_MenuPreview;

typedef struct Pack_WeaponAmmo {
    Pack_AmmoStore store;
    const Pack_AmmoPool *pool; /* with PACK_AMMO_POOL alone, an entry of the list that the reader got */
    uint32_t start, pickup;    /* of a store of the game, 0 with a pool, which has its own */
    uint32_t magazine;
    float reload_seconds;
} Pack_WeaponAmmo;

/** A coloured line: a trail, a beam or a tracer. seconds is 0 for none. */
typedef struct Pack_WeaponLine {
    float color[4], width, seconds;
} Pack_WeaponLine;

/** A model shown for a while. seconds is 0 for none. */
typedef struct Pack_WeaponFx {
    char model[PACK_WEAPON_PATH_BYTES];
    float scale, seconds;
} Pack_WeaponFx;

/** A point light. radius is 0 for none, and seconds is 0 for the light a projectile carries. */
typedef struct Pack_WeaponLight {
    float color[3], intensity, radius, seconds;
} Pack_WeaponLight;

/** The style of a weapon smoke, muzzle wisp, impact dust or energy vapor profile. */
typedef enum Pack_SmokeStyle {
    PACK_SMOKE_UNSET = 0,
    PACK_SMOKE_NONE,
    PACK_SMOKE_BLAST,
    PACK_SMOKE_WISP,
    PACK_SMOKE_DUST,
    PACK_SMOKE_VAPOR
} Pack_SmokeStyle;

/** Optional authored smoke profile on a weapon mode (modes[].fx.muzzle_smoke or impact_smoke). */
typedef struct Pack_WeaponSmoke {
    Pack_SmokeStyle style;
    uint32_t puffs; /* 0 uses style default */
    float scale, alpha, life, spread, rise;
    float color[3], dark_color[3];
    bool has_dark_color, has_spread, has_rise;
} Pack_WeaponSmoke;

typedef struct Pack_Projectile {
    char model[PACK_WEAPON_PATH_BYTES]; /* empty when the mode throws none */
    float scale, speed, gravity, life, radius, turn_rate;
    uint32_t bounces;
    Pack_WeaponLine trail;
    Pack_WeaponLight light;
} Pack_Projectile;

typedef struct Pack_WeaponMode {
    Pack_FireKind kind;
    Pack_Trigger trigger;
    Pack_Attack attack; /* the move that the body of the fighter makes */
    float damage, head, limb; /* the two factors for a hit on the head and on an arm or a leg */
    float interval, windup, spread, range;
    uint32_t pellets, cost;
    float recoil_pitch, recoil_yaw, recoil_kick;
    float splash_damage, splash_radius; /* a radius of 0 for none */
    Pack_Projectile projectile;
    Pack_WeaponLine beam;
    Pack_WeaponFx muzzle_fx, impact_fx;
    Pack_WeaponLight muzzle_light, impact_light;
    Pack_WeaponSmoke muzzle_smoke, impact_smoke;
    Pack_AmmoStore store;      /* what its rounds come from: that of the weapon, but for the second mode of an ammo swap */
    const Pack_AmmoPool *pool; /* with PACK_AMMO_POOL alone */
} Pack_WeaponMode;

typedef struct Pack_WeaponBot {
    float range_min, range_max, weight, lead;
} Pack_WeaponBot;

/** The weapon before the eye in one detail: its model, the rig that carries it and the clips that move it. */
typedef struct Pack_WeaponView {
    char model[PACK_WEAPON_PATH_BYTES], tracks[PACK_WEAPON_PATH_BYTES];
    Pack_WeaponJoint *joints;
    uint32_t joint_count; /* 0 for a detail the weapon does not bring */
    Pack_ViewTag tags[PACK_VIEW_TAGS];
    Pack_WeaponPose place; /* before the eye */
    Pack_ViewClip clips[PACK_VIEW_CLIPS];
} Pack_WeaponView;

/** A weapon. How it is used follows from the kind of its first mode. */
typedef struct Pack_WeaponSpec {
    char slot_group[PACK_WEAPON_NAME_BYTES]; /* the weapons of a group stand together in a menu */
    Pack_GroupRank rank;
    Pack_Keys keys;
    bool suppressed; /* no flash and no tracer gives its shot away */
    Pack_WeaponView views[PACK_DETAILS]; /* both bring the same clips */
    char model_world[PACK_WEAPON_PATH_BYTES]; /* in the hand of a body and at a pickup */
    char menu_model[PACK_WEAPON_PATH_BYTES]; /* model_world when the document names none */
    char icon[PACK_WEAPON_PATH_BYTES], alt_icon[PACK_WEAPON_PATH_BYTES], ammo_icon[PACK_WEAPON_PATH_BYTES]; /* the last two are icon when it names none */
    char alt_ammo_icon[PACK_WEAPON_PATH_BYTES]; /* of the second ammunition of an ammo swap, else ammo_icon */
    char crosshair[PACK_WEAPON_PATH_BYTES]; /* empty for the crosshair of the game */
    float muzzle_world[3];
    Pack_WeaponPose pickup;
    Pack_MenuPreview preview;
    Pack_WeaponAmmo ammo;
    Pack_WeaponMode modes[PACK_WEAPON_MODES];
    uint32_t mode_count;
    Pack_SecondButton second_button;
    Pack_WeaponBot bot;
} Pack_WeaponSpec;

/**
 * Chooses the detail of the first person view.
 * @param spec The weapon.
 * @param high Whether the game draws its weapons in high detail.
 * @return The low detail when it is asked for and the weapon brings it, else the high one.
 */
static inline Pack_ViewDetail Pack_WeaponDetail(const Pack_WeaponSpec *spec, bool high) {
    return !high && spec->views[PACK_DETAIL_LOW].joint_count != 0 ? PACK_DETAIL_LOW : PACK_DETAIL_HIGH;
}

/**
 * Tells whether what the weapon throws comes back to the hand.
 * @param spec The weapon.
 * @return True for a first mode of the kind projectile that turns.
 */
static inline bool Pack_WeaponReturns(const Pack_WeaponSpec *spec) {
    return spec->modes[0].kind == PACK_FIRE_PROJECTILE && spec->modes[0].projectile.turn_rate > 0.0f;
}

/** Tells whether the pack holds a file. */
typedef bool (*Pack_WeaponHasFn)(void *user, const char *path);

/** What the document of a weapon is read against. */
typedef struct Pack_WeaponSource {
    Pack_WeaponHasFn has;
    void *user;                 /* handed to has */
    const Pack_AmmoPool *pools; /* those of the pack, which outlive the weapon */
    size_t pool_count;
} Pack_WeaponSource;

/**
 * Finds a store of the game by its word.
 * @param word "bullets", "energy" or "explosives".
 * @return The store, PACK_AMMO_NONE for any other word.
 */
Pack_AmmoStore Pack_AmmoStoreOf(const char *word);

/**
 * Finds a clip of the first person view by its word.
 * @param word The word, without an end mark.
 * @param size Its bytes.
 * @return The clip, PACK_VIEW_CLIPS for any other word.
 */
Pack_ViewClipId Pack_ViewClipOf(const char *word, size_t size);

/**
 * Tells whether the contract keeps an id for itself, so that no pool may take it.
 * @param id The id.
 * @return True for none, bullets, energy, explosives, power, thrown and melee.
 */
bool Pack_AmmoReserved(const char *id);

/**
 * Reads the document of a weapon. Every field is checked against the schema and the rules its descriptions state.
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
                     char *why, size_t capacity);

/**
 * Releases what a weapon holds and empties it.
 * @param spec The weapon.
 */
void Pack_WeaponFree(Pack_WeaponSpec *spec);

#ifdef __cplusplus
}
#endif

#endif
