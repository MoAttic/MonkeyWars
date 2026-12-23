#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_DESCRIPTORRECAT29_H
#define COMMON_DESCRIPTORRECAT29_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct CROMSkyLayer;
typedef struct CROMSkyLayer CROMSkyLayer;

extern float g_skyRotorAngleWrap;

struct ClipView;
typedef struct ClipView ClipView;



struct CROMSkyLayer;
struct CROMSkyLayer {
    s16 texture; /* +0: Sky_UpdateSceneEffects passes it to Textload_LocateTextureResource */
    u8 red, green, blue;
    u8 envRed, envGreen, envBlue;
    f32 spinRate;
    f32 textureScale;
    f32 phaseRate;
    f32 baseSpeed;
    f32 fadeDepth;
    f32 hostScale;
    f32 throttleRate;
    char pad24[4];
    u8 alpha;
    u8 flags;
};
/* The cart record CROMSkyLayer_t is "2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 1 1 1 1" in packaging/native/inst_cart_layouts.c:
 * 2 + 6 + 8 * 4 + 4 = 44. The struct holds the texture half, six bytes, seven floats and pad24 (the eighth float),
 * then alpha and flags (offset 0x2A) rounded up to its 4 byte alignment: 44. */
_Static_assert(sizeof(struct CROMSkyLayer) == 44, "sky layer record");
_Static_assert(offsetof(struct CROMSkyLayer, spinRate) == 8, "sky layer record");
_Static_assert(offsetof(struct CROMSkyLayer, alpha) == 0x28, "sky layer record");

struct SkyEffectSortValueView;
typedef struct SkyEffectSortValueView SkyEffectSortValueView;

struct SkyLayerRuntimeView;
#include "COMMON/SCENE_EFFECT_POOL.H"


extern float g_skyRotorSpinScale;


struct ClipView;
struct ClipView {
    char gap0[0x8];
    s32 index;
    char gapC[0x120 - 0xC];
    s32 hidden;
    char gap124[8];
    f32 depth;
    char gap130[0x1E0 - 0x130];
    f32 viewProjection[16];
    char gap220[0x260 - 0x220];
    CVector3 fan[5];
    char gap29C[0x74];
    f32 clipPlane[4];
};

struct SkyLayerRuntimeView;
typedef struct SkyLayerRuntimeView SkyLayerRuntimeView;

struct Scene;
typedef struct Scene Scene;

extern float g_skyRotorMaximumThrottle;

extern float g_skyRotorAngleAScale;

struct CROMSkyLayer;

struct SkyEffectSortValueView;

struct SkyLayerRuntimeView;
struct Scene;




extern void Sky_SwapEntries(void *leftRecord, void *rightRecord);
extern s32 Sky_CompareRotorSpeedsDescending(void *leftRecord, void *rightRecord);
extern int Sky_CompareRotorSpeeds(void *first, void *second);


extern void Gsky_ClearScreenMessage(void *owner);
#if defined(__has_include)
#endif
#endif
