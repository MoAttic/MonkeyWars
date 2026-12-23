#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_TARGET_H
#define COMMON_TARGET_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Target;
struct Target {
    u8 kind;
    char pad1[3];
    u16 type;
};

struct Vec4s;
typedef struct Vec4s Vec4s;


extern float k_clipEventFlagTwentyScale;


struct ResourceManagerState;
struct Triple;


extern float k_damageSpecialScale;

struct Body;
struct Character;
struct Controller;
struct Controls;
struct Ctrl;
struct Mode;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Settings;
struct Shared_Body;
struct Shared_Hud;
struct Shared_Model;
struct Shared_Profile;
struct Shared_StateInfo;
struct Shared_Voice;
struct StateInfo;
struct TeamInfo;
struct PlayerEyePositionView;

struct ActorEventsSpawnRiderImpactEffect;

struct ResourceManagerState;
struct Triple;
typedef void ( *EventsDispatchCallbackCallback)(void *, void *, signed int, CVector3, struct ResourceManagerState);

struct EventCallbackEntry;

extern float k_clipEventDefaultScale;




struct ClipEventTargetView;
typedef struct ClipEventTargetView ClipEventTargetView;



struct s_CEventValueFormat7a;
typedef struct s_CEventValueFormat7a CEventValueFormat7a;

extern float k_damageDefaultScale;



struct ActorEventsSpawnRiderImpactEffect;
typedef struct ActorEventsSpawnRiderImpactEffect ActorEventsSpawnRiderImpactEffect;

struct Carrier;


struct EventCallbackEntry;
typedef struct EventCallbackEntry EventCallbackEntry;

struct Carrier;
typedef struct Carrier Carrier;

struct ClipEventTargetView;

struct Vec4s;

extern float k_playerEventClipHeightAndAngle[2];


struct NodeEventsStartCameraFadeAtPoint;
struct NodeEventsStartCameraFadeAtPoint {
    s32 unused;
    void *next;
#line 116
};


extern float k_damageEuropeanFalloffScale[2];

struct s_CEventValueFormat7a;


extern float k_clipEventFlagFortyScale;

struct NodeEventsStartCameraFadeAtPoint;
typedef struct NodeEventsStartCameraFadeAtPoint NodeEventsStartCameraFadeAtPoint;

extern float k_weaponHitHeightScale;

struct Target;
typedef struct Target Target;



extern void Weapon_SpawnTargetPlayerFireEffect(void *aiTarget, void *unused1, s32 effect);
#if defined(__has_include)
#endif
#endif
