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
struct CameraObjectPositionView;


struct Overlay;
typedef struct Overlay Overlay;

typedef CShakeAxis AxisWave;


extern float g_cameraShakeDistanceComplement;



struct ShakeEmitterChannelView;
typedef struct ShakeEmitterChannelView ShakeEmitterChannelView;



struct CameraObjectPositionView;
typedef struct CameraObjectPositionView CameraObjectPositionView;

extern float k_cameraInitialBobAmplitudeY;


struct Overlay;


struct ShakeEmitterChannelView;

struct CShake_t;
typedef struct CShake_t CShake;

struct CShake_t;
struct CShake_t {
    s32 m_pLast;
    void *next;
#line 51
    CVector3 m_vPos;
    f32 m_Radius;
    AxisWave x;
    AxisWave y;
    AxisWave z;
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



struct WorldCameraDrawActiveViews;
typedef struct WorldCameraDrawActiveViews WorldCameraDrawActiveViews;



struct UnitVp;
typedef struct UnitVp UnitVp;

struct WorldCameraDrawActiveViews;
struct WorldCameraDrawActiveViews {
    char pad0[0x12A5];
    u8 replay;
};

struct Race;
typedef struct RaceHeader {
    s32 music;
    char pad4[0x1C];
    IntrusiveList views;
    u32 lastMode;
    s32 layoutTimer;
    char pad3C[4];
} RaceHeader;
struct Race {
    RaceHeader header;
};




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
