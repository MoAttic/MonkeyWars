#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ENTRYRECATE_H
#define COMMON_ENTRYRECATE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"

struct PowerupIdEntry;
typedef struct PowerupIdEntry PowerupIdEntry;






























struct PowerupIdEntry;
struct PowerupIdEntry {
    void *resource;
#line 77
    s16 id;
    s16 sound;
    s16 callback;
    s16 reservedA;
    s16 index;
    s16 argument;
};











extern float k_pickupBonusSelectionConstants[2];

/* The five 0x14-byte ammunition definitions searched at g_pickupWeaponDefinitions. */
typedef struct AmmoPickupDefinition {
    u8 reserved0[4];
    s16 kind;
    u8 reserved6[6];
    s16 slot;
    u8 reservedE[6];
} AmmoPickupDefinition;
/* The pickup definition table g_pickupWeaponDefinitions: 20 bytes a row, read from the pack. */
_Static_assert(sizeof(AmmoPickupDefinition) == 20, "ammo pickup definition record");



typedef struct PickupDefinition24 {
    PowerupIdEntry effect;
    s16 values[4];
} PickupDefinition24;

/* Three-channel pickups extend the common two-argument effect record. */
typedef struct MultiChannelItemEffect {
    PowerupIdEntry effect;
    s16 third;
} MultiChannelItemEffect;

extern f32 k_pickupApplySpecialPickupLiteralF32At00;
extern f32 k_pickupApplySpecialPickupLiteralF32At08;
extern f32 k_pickupApplySpecialPickupLiteralF32At10;
extern f32 k_pickupApplySpecialPickupLiteralF32At14;
extern f32 k_pickupApplySpecialPickupLiteralF32At1C;
extern f32 k_pickupApplySpecialPickupLiteralF32At24;
extern f32 k_pickupApplySpecialPickupLiteralF32At28;
extern f32 k_pickupApplySpecialPickupLiteralF32At2C;
extern f32 k_pickupApplySpecialPickupLiteralF32At30;
extern f32 k_pickupApplySpecialPickupLiteralF32At34;
extern f32 k_pickupApplySpecialPickupLiteralF32At38;
extern f32 k_pickupApplySpecialPickupLiteralF32At3C;
extern f32 k_pickupApplySpecialPickupLiteralF32At44;
extern f32 k_pickupApplySpecialPickupLiteralF32At4C;
#if defined(__has_include)
#endif
#endif
