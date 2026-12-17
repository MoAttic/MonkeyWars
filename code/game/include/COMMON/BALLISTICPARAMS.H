#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_BALLISTICPARAMS_H
#define COMMON_BALLISTICPARAMS_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/APPROACHLOCATION.H"

/* Complete records from origin/legacy shared headers and source; historical gaps retained. */
typedef struct ParticleAttractionActorView ParticleAttractionActorView;
struct ParticleAttractionActorView {
    char pad0[0x8];
    CVector3 pos; /* +0x8: src/Particle_UpdateTypedMotion_Ballisticparams.c */
    char pad14[0x5C];
    f32 baseHeightOffset; /* +0x70: src/Particle_UpdateTypedMotion_Ballisticparams.c */
    char pad74[0x166C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 18
    void * next; /* +0x16E0: src/Particle_UpdateTypedMotion_Ballisticparams.c */
#endif
#line 19
};

typedef struct ParticleAttractionPositionView ParticleAttractionPositionView;
struct ParticleAttractionPositionView {
    char pad0[0x8];
    CVector3 pos; /* +0x8: src/Particle_UpdateTypedMotion_Ballisticparams.c */
};

typedef struct BallisticParams BallisticParams;
struct BallisticParams { u16 gravityHi; u16 gravityLo; u16 speedHi; u16 speedLo; char pad8[8]; u16 motionSpeedHi; u16 speedLimitHi; };

typedef struct BallisticParamsHolder BallisticParamsHolder;
#if __SIZEOF_POINTER__ > 4
struct BallisticParamsHolder { u32 flags; char pad4[0xA]; s16 steeringAngleLimit; char pad10[0x20]; N64cGuestPtr parameters; char pad34[8]; };
#else
#line 31
struct BallisticParamsHolder { u32 flags; char pad4[0xA]; s16 steeringAngleLimit; char pad10[0x20]; BallisticParams *parameters; char pad34[8]; };
#endif
#line 32

/* Phase-1 candidate; target/descriptor layouts and helper ABI remain unresolved. */
typedef struct ParticleAttractionActorView ParticleNearbyActorView;
typedef struct ParticleAttractionPositionView ParticleAttractionTargetView;
extern f32 g_particleNeighborScale;








extern f32 g_particleTrackingMinimum;











void Playerai_ApplyPlayerForces(void *, void *);
f32 Gobjinst_GetActorHeight(void *);
f32 InstHdr_GetActorBaseOffset(void *);
void Graphu64_InterpolateQuaternionWithLinearFallback(void *, f32, void *, void *);
void Graphu64_ClampMotionLength(void *, f32);
extern void MatrixFromQuaternion(f32 *, f32 *);


void Particle_UpdateSineMotion(void *, f32);
f32 Gu_Sqrtf(f32);
CQuatern Graphu64_BuildDirectionQuaternion(f32 *);            /* extern */
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, Shared_MenuData)
extern GUEST_PTR_FIELD(void *) g_transientPlayerList;
#define g_transientPlayerList STORAGE_VIEW(g_transientPlayerList, Shared_GlobalRuntimeState)
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_BALLISTICPARAMS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_BALLISTICPARAMS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
