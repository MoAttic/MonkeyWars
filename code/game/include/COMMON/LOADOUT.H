#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LOADOUT_H
#define COMMON_LOADOUT_H
struct SharedPlayer;
#include "TYPES.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Loadout;
struct Loadout {
    char pad0[0x108];
    int capacity[1];
};
struct Loadout;



struct Entry190;
struct Entry190 {
    s32 value;
    u8 pad[0x18C];
};

struct CacheResourceBlockView;





struct Entry190;
typedef struct Entry190 Entry190;

struct CacheResourceBlockView;




extern f32 Playerai_GetSequenceFade(SharedPlayer *rampState);



struct IntegerStateD4;
typedef struct IntegerStateD4 IntegerStateD4;



extern float g_playerOwnerHeightScale;






struct IntegerStateD4;
struct IntegerStateD4 {
    unsigned char padding_0[208];
    s32 clearedWord;
};



extern int Playerai_SetPositionAndFloor(void *player, void *newPosition);

struct Context;
extern void *Playerai_GetPlayerByViewIndex(struct Context *context, u32 viewPlayerIndex);

extern void Playerai_UpdateHeldWeaponPose(void *player);



struct TrackedRecordValueView;
typedef struct TrackedRecordValueView TrackedRecordValueView;

extern float g_playerNearestLiveDistanceLimit;




extern void Playerai_StopActiveEffect(Shared_Effect *effect);


extern void Playerai_SetAllPlayerTimeScales(char *object, f32 timeScale);

extern void Playerai_SetTrackedRecordValue(TrackedRecordValueView *record, int newValue);




extern float g_playerUndefinedActorHeight;

struct TrackedRecordValueView;
struct TrackedRecordValueView {
    char pad0[0x4];
    int value;
    char pad4[0xB4 - 0x4 - sizeof(int)];
    int repeatedValue;
};











extern float g_playerDefaultOwnerHeight;
#if defined(__has_include)
#endif
#endif
