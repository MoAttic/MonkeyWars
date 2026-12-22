#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LOADOUT_H
#define COMMON_LOADOUT_H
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
struct PlayerWeaponsGetAmmoCapacity;
struct PlayerWeaponsGetAmmoCapacity {
    char pad0[0x18];
    void *loadout;
#line 17
    char pad1C[0x5D4 - 0x1C];
    int character;
    char pad5D8[0x1450 - 0x5D8];
    int isBot;
};



struct Entry190;
struct Entry190 {
    s32 value;
    u8 pad[0x18C];
};

struct CacheResourceBlockView;





struct Entry190;
typedef struct Entry190 Entry190;

struct CacheResourceBlockView;


struct PlayerSequenceFadeView;
typedef struct PlayerSequenceFadeView PlayerSequenceFadeView;

struct PlayerSequenceFadeView;
struct PlayerSequenceFadeView {
    char pad0[0x840];
    f32 value;
    char pad844[4];
    s32 override;
};

extern f32 Playerai_GetSequenceFade(PlayerSequenceFadeView *rampState);

struct PlayerViewListNode;
struct PlayerViewListNode {
    char pad0[0x5DC];
    void *view;
#line 80
    char pad5DC[0x16E0 - 0x5DC - sizeof(void *)];
#line 81
    void *next;
#line 82
};


struct IntegerStateD4;
typedef struct IntegerStateD4 IntegerStateD4;



extern float g_playerOwnerHeightScale;

struct PlayerWeaponsGetAmmoCapacity;
typedef struct PlayerWeaponsGetAmmoCapacity PlayerWeaponsGetAmmoCapacity;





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




struct GlobalState;
typedef struct GlobalState GlobalState;






struct TrackedRecordValueView;
struct TrackedRecordValueView {
    char pad0[0x4];
    int value;
    char pad4[0xB4 - 0x4 - sizeof(int)];
    int repeatedValue;
};










struct PlayerViewListNode;
typedef struct PlayerViewListNode PlayerViewListNode;


struct GlobalState;
struct GlobalState {
    u8 pad0[0x1C];
    s32 reservedWordFirst;
    s32 primaryFireMode;
    s32 alternateFireMode;
    s32 reservedWordSecond;
    u8 pad2C[0x28];
    s32 restricted; /* 0x54 */
    u8 pad58[0x10];
    s32 restrictionActive; /* 0x68 */
};




extern float g_playerDefaultOwnerHeight;
#if defined(__has_include)
#endif
#endif
