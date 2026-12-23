#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_TARGET_H
#define COMMON_TARGET_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

struct Vec4s;
typedef struct Vec4s Vec4s;


extern float k_clipEventFlagTwentyScale;


struct ResourceManagerState;
struct Triple;


extern float k_damageSpecialScale;

struct Body;
struct Character;
struct Controls;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;

struct ResourceManagerState;
struct Triple;
typedef void ( *EventsDispatchCallbackCallback)(void *, void *, signed int, CVector3, struct ResourceManagerState);

struct EventCallbackEntry;

extern float k_clipEventDefaultScale;







struct s_CEventValueFormat7a;
typedef struct s_CEventValueFormat7a CEventValueFormat7a;

extern float k_damageDefaultScale;



struct Carrier;


struct EventCallbackEntry;
typedef struct EventCallbackEntry EventCallbackEntry;

struct Carrier;
typedef struct Carrier Carrier;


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



extern void Weapon_SpawnTargetPlayerFireEffect(void *aiTarget, void *unused1, s32 effect);
#if defined(__has_include)
#endif
#endif
