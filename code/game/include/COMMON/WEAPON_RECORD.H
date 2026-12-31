#ifndef COMMON_WEAPON_RECORD_H
#define COMMON_WEAPON_RECORD_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/CALLBACK_TYPES.H"

struct Pack_AmmoPool;
struct SharedPlayer;
struct WeaponRecord;

/* The numbers a weapon record keeps for its model, resource, ammunition and animation lookups. */
typedef struct WeaponRecordFields {
    u16 model;
    u16 resourceId;
    s16 capacity;
    s16 ammunition;
    s16 alternate;
    s16 angleIndex;
    s16 idle;
    s16 ready;
} WeaponRecordFields;

/* The weapon class of the primary, alternate and third mode, and the three classes a computer player picks from. */
typedef struct WeaponRecordClasses {
    void *weaponClass;
    void *alternateClass;
    void *thirdClass;
    void *computerClasses[3];
} WeaponRecordClasses;

/* The hand offset of the weapon model and the four bounds of its scope. */
typedef struct WeaponRecordBounds {
    CVector3 handOffset;
    f32 scopeBounds[4];
} WeaponRecordBounds;

/* How the body of a fighter uses one mode of a weapon. */
typedef struct WeaponAttack {
    s32 move;    /* a Pack_Attack. 0 is a shot */
    f32 seconds; /* from one attack to the next, 0 for a weapon of the cartridge, whose own states time it */
} WeaponAttack;

/* What a weapon answers for itself. A weapon of the cartridge has none of it and is told by its number. */
typedef struct WeaponOperations {
    /* The rounds the player has for the weapon, -1 for a weapon that needs none. */
    s32 (*rounds)(const struct SharedPlayer *player, const struct WeaponRecord *record);
    /* Whether the rounds are there for one shot of the first or the second mode. */
    bool (*armed)(const struct SharedPlayer *player, const struct WeaponRecord *record, s32 mode);
    /* Draws the weapon before the eye of the player. */
    void (*drawView)(struct SharedPlayer *player, const void *lights);
    /* Draws the weapon in the hand of the body, whose gun matrix is given. */
    void (*drawHeld)(struct SharedPlayer *player, const void *hand, const void *lights);
    s32 icon, altIcon, ammoIcon, crosshair; /* picture numbers. crosshair is -1 for the one of the game */
    f32 rangeMin, rangeMax, weight, lead;   /* how a bot uses it. Ranges in world units */
    const struct Pack_AmmoPool *pool;       /* the pool it draws on, NULL for a store of the game and for none */
} WeaponOperations;

/* One weapon: of the table g_weaponInfoByType points into, or of a pack. */
typedef struct WeaponRecord {
    void *name;
    WeaponRecordFields fields;
    u32 flags; /* 1 and 2 pick the weapon from a pickup by hold mode, 8 marks a local only weapon */
    f32 chargeRate;
    f32 angle;
    WeaponRecordClasses classes;
    WeaponRecordBounds bounds;
    void *states; /* the animation table of the weapon */
    ActorPoseCallback *update; /* turns the bones of the weapon model */
    ActorStateCallback *draw; /* runs once a frame after the state of the weapon */
    const WeaponOperations *operations; /* NULL for a weapon of the cartridge */
    WeaponAttack attacks[2]; /* of the first and the second mode */
} WeaponRecord;
#endif
