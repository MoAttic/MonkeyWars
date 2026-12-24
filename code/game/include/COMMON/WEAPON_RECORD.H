#ifndef COMMON_WEAPON_RECORD_H
#define COMMON_WEAPON_RECORD_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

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

/* One weapon of the table g_weaponInfoByType points into. */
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
} WeaponRecord;
#endif
