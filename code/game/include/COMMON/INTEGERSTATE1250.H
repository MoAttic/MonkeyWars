#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_INTEGERSTATE1250_H
#define COMMON_INTEGERSTATE1250_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern f32 g_playerDamageTimerDurationScale;

struct PlayerForceMarkerStateView;
typedef struct PlayerForceMarkerStateView PlayerForceMarkerStateView;

struct PlayerTintBlendStateView;
typedef struct PlayerTintBlendStateView PlayerTintBlendStateView;


extern int Playerai_HasForceMarker(char *object);


struct ScoredPlayerRecord;
typedef struct ScoredPlayerRecord ScoredPlayerRecord;

struct PlayerForceMarkerCounterView;

extern int Playerai_GetPlayerCount(void);





struct Timer;
typedef struct Timer Timer;

struct ScoreTable;
struct ScoreTable {
    u8 pad00[0x3C];
    short value[8];
};
struct ScoredPlayerRecord;
struct ScoreTable;
struct ScoredPlayerRecord {
    u8 pad0000[0x5D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr scores;
#else
#line 41
    struct ScoreTable *scores;
#endif
#line 42
    u8 pad05DC[0x16E0 - 0x5DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 43
    struct ScoredPlayerRecord *next;
#endif
#line 44
    u8 pad16E4[4];
};

struct PlayerTintBlendStateView;

struct PlayerForceMarkerHandleView;
typedef struct PlayerForceMarkerHandleView PlayerForceMarkerHandleView;

struct Timer;
struct Timer {
    float m_DamagePerFrame;
    float m_FramesRemaining;
    int kind;
    float m_TotalDamage;
    float m_DamageIssued;
    int m_bIsInflator;
};

struct PlayerEffectTimerSet;


struct PlayerAlternateFireStateView;


struct PlayerWeaponDelayStateView;



struct PlayerForceMarkerHandleView;


extern void Playerai_DrawForceMarker(char *player);

struct PlayerForceMarkerCounterView;
typedef struct PlayerForceMarkerCounterView PlayerForceMarkerCounterView;

struct PlayerEffectTimerSet;
typedef struct PlayerEffectTimerSet PlayerEffectTimerSet;

struct PlayerWeaponTransitionParameterView;



struct PlayerForceMarkerMatrixView;

struct PlayerForceMarkerOwnerView;

struct Context;
struct ScoredPlayerRecord;
struct Context {
    u8 pad00[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr base;
#else
#line 95
    struct ScoredPlayerRecord *base;
#endif
#line 96
    u8 pad08[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 97
    struct ScoredPlayerRecord *head;
#endif
#line 98
};


struct PlayerForceMarkerOwnerView;
typedef struct PlayerForceMarkerOwnerView PlayerForceMarkerOwnerView;

extern float g_playerImpulseScale;

struct PlayerLoopingSoundHandleView;

struct PlayerWeaponDelayStateView;
typedef struct PlayerWeaponDelayStateView PlayerWeaponDelayStateView;

struct Context;
typedef struct Context Context;

extern void *Playerai_FindHighestScoringOtherPlayer(Context *context);


struct PlayerWeaponTransitionParameterView;
typedef struct PlayerWeaponTransitionParameterView PlayerWeaponTransitionParameterView;


struct PlayerForceMarkerMatrixView;
typedef struct PlayerForceMarkerMatrixView PlayerForceMarkerMatrixView;




struct PlayerForceMarkerStateView;


struct PlayerAlternateFireStateView;
typedef struct PlayerAlternateFireStateView PlayerAlternateFireStateView;



struct PlayerLoopingSoundHandleView;
typedef struct PlayerLoopingSoundHandleView PlayerLoopingSoundHandleView;

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_INTEGERSTATE1250_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_INTEGERSTATE1250_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
