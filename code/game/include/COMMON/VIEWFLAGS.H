#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_VIEWFLAGS_H
#define COMMON_VIEWFLAGS_H
#include "TYPES.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
/* The camera view fade timer, the word after the view flags g_cameraRenderFlagState (its own global: read with its own lui). */
extern f32 g_cameraFramingTransitionTimer;
struct Triple;


struct Overlay;
typedef struct Overlay Overlay;

typedef CShakeAxis AxisWave;


extern float g_cameraShakeDistanceComplement;



struct ShakeEmitterChannelView;
typedef struct ShakeEmitterChannelView ShakeEmitterChannelView;




extern float k_cameraInitialBobAmplitudeY;


struct Overlay;


struct ShakeEmitterChannelView;

struct CShake_t;
typedef struct CShake_t CShake;

struct CShake_t;
struct CShake_t {
    void *m_pLast;
    void *next;
    CVector3 m_vPos;
    f32 m_Radius;
    AxisWave x;
    AxisWave y;
    AxisWave z;
    CVector3 position; /* 0xA8 */
    f32 scale; /* 0xB4 */
    s32 firstValue; /* 0xB8 */
    f32 firstRate; /* 0xBC */
    s32 secondValue; /* 0xCC */
    f32 secondRate; /* 0xD0 */
    s32 thirdValue; /* 0xE0 */
    f32 thirdRate; /* 0xE4 */
};


struct ThreeChannels;
typedef struct ThreeChannels ThreeChannels;

extern float k_cameraInitialBobAmplitudeX;

struct LensFlareEffectState;
typedef struct LensFlareEffectState LensFlareEffectState;

struct Race;
typedef struct Race Race;


struct UnitVp;
struct UnitVp {
    s16 vscale[4];
    s16 vtrans[4];
};






struct UnitVp;
typedef struct UnitVp UnitVp;






extern float g_cameraShakeYAngleScale;

extern float k_cameraInputSurfaceDistanceScale;




struct LensFlareEffectState;




extern float g_cameraShakeXAngleScale;

extern float g_cameraShakeZAngleScale;


struct ThreeChannels;

struct GameplayCamera;




extern float k_cameraInputSurfaceLowerDistance;


extern float k_cameraInputSurfaceUpperDistance;

extern void Gsky_StartFade(struct GameplayCamera *view, s32 red, s32 green, s32 blue, s32 mode, s32 alpha, s32 duration, s32 delay);


extern f32 g_cameraViewportLeftInset;

extern Box g_cameraClipBounds;

extern s32 Cinema_IsSequenceActive(void);
#if defined(__has_include)
#endif
#endif
