/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The document of one pack weapon, data/<pack>/<weapon>/weapon.json (motech.weapon/1). The schema is
 * code/assets/schemas/motech.weapon.v1.schema.json. Lengths are metres, times seconds, angles degrees and damage health points.
 */
#ifndef PACK_WEAPON_H
#define PACK_WEAPON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { PACK_WEAPON_PATH_BYTES = 160, PACK_WEAPON_NAME_BYTES = 65, PACK_WEAPON_JOINTS = 256, PACK_WEAPON_MODES = 2 };

/** Where a weapon stands in a loadout. A power weapon is never in one: it lies in the arena. */
typedef enum Pack_WeaponSlot { PACK_SLOT_MAIN, PACK_SLOT_SPECIAL, PACK_SLOT_HEAVY, PACK_SLOT_POWER, PACK_SLOT_COUNT } Pack_WeaponSlot;

/** The first person clips. Those before PACK_VIEW_REQUIRED are in every weapon. */
typedef enum Pack_ViewClipId {
    PACK_VIEW_IDLE, PACK_VIEW_RAISE, PACK_VIEW_LOWER, PACK_VIEW_FIRE, PACK_VIEW_RELOAD, PACK_VIEW_EMPTY, PACK_VIEW_ALT_FIRE,
    PACK_VIEW_SPIN_UP, PACK_VIEW_CHARGE, PACK_VIEW_CLIPS
} Pack_ViewClipId;
enum { PACK_VIEW_REQUIRED = PACK_VIEW_ALT_FIRE };

typedef enum Pack_ViewTagId { PACK_VIEW_MUZZLE, PACK_VIEW_EJECT, PACK_VIEW_TAGS } Pack_ViewTagId;

/** The store a weapon draws its rounds from. The three shared ones are those of the game. */
typedef enum Pack_AmmoClass { PACK_AMMO_NONE, PACK_AMMO_OWN, PACK_AMMO_BULLETS, PACK_AMMO_ENERGY, PACK_AMMO_EXPLOSIVES, PACK_AMMO_COUNT } Pack_AmmoClass;

typedef enum Pack_FireKind {
    PACK_FIRE_HITSCAN, PACK_FIRE_PROJECTILE, PACK_FIRE_BEAM, PACK_FIRE_MELEE, PACK_FIRE_HOMING, PACK_FIRE_EXPLOSIVE,
    PACK_FIRE_COUNT
} Pack_FireKind;

typedef enum Pack_Trigger { PACK_TRIGGER_SINGLE, PACK_TRIGGER_AUTO, PACK_TRIGGER_SPIN, PACK_TRIGGER_CHARGE, PACK_TRIGGER_COUNT } Pack_Trigger;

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
    Pack_AmmoClass store;
    uint32_t capacity, start, pickup, magazine;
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
    float damage, head, limb; /* the two factors for a hit on the head and on an arm or a leg */
    float interval, windup, spread, range;
    uint32_t pellets, cost;
    float recoil_pitch, recoil_yaw, recoil_kick;
    float splash_damage, splash_radius; /* a radius of 0 for none */
    Pack_Projectile projectile;
    Pack_WeaponLine beam;
    Pack_WeaponFx muzzle_fx, impact_fx;
    Pack_WeaponLight muzzle_light, impact_light;
} Pack_WeaponMode;

typedef struct Pack_WeaponBot {
    float range_min, range_max, weight, lead;
} Pack_WeaponBot;

typedef struct Pack_WeaponSpec {
    Pack_WeaponSlot slot;
    char model_1p[PACK_WEAPON_PATH_BYTES], tracks[PACK_WEAPON_PATH_BYTES], model_3p[PACK_WEAPON_PATH_BYTES];
    char menu_model[PACK_WEAPON_PATH_BYTES]; /* model_3p when the document names none */
    char icon[PACK_WEAPON_PATH_BYTES], alt_icon[PACK_WEAPON_PATH_BYTES], ammo_icon[PACK_WEAPON_PATH_BYTES]; /* the last two are icon when it names none */
    char crosshair[PACK_WEAPON_PATH_BYTES]; /* empty for the crosshair of the game */
    Pack_WeaponJoint *joints;
    uint32_t joint_count;
    Pack_ViewTag tags[PACK_VIEW_TAGS];
    Pack_WeaponPose view;
    Pack_ViewClip clips[PACK_VIEW_CLIPS];
    float muzzle_3p[3];
    Pack_WeaponPose pickup;
    Pack_MenuPreview preview;
    Pack_WeaponAmmo ammo;
    Pack_WeaponMode modes[PACK_WEAPON_MODES];
    uint32_t mode_count;
    Pack_WeaponBot bot;
} Pack_WeaponSpec;

/** Tells whether the pack holds a file. */
typedef bool (*Pack_WeaponHasFn)(void *user, const char *path);

/**
 * Reads the document of a weapon. Every field is checked against the schema and the rules its descriptions state.
 * @param json The document bytes.
 * @param size Their count.
 * @param id The id the document must carry.
 * @param has Tells whether a named file is there.
 * @param user Handed to has.
 * @param out Receives the weapon, empty on failure.
 * @param why Receives the field that is wrong.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int Pack_WeaponParse(const void *json, size_t size, const char *id, Pack_WeaponHasFn has, void *user, Pack_WeaponSpec *out,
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
