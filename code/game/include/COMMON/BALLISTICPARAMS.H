#include "PORT/PTR_OPS.H"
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

typedef struct BallisticParams BallisticParams;
struct BallisticParams { u16 gravityHi; u16 gravityLo; u16 speedHi; u16 speedLo; char pad8[8]; u16 motionSpeedHi; u16 speedLimitHi; };
/* Four u16 (8), the 8 byte pad, two u16 (4): 8 + 8 + 4 = 20. The pack reader addresses the u16 fields by these offsets. */
_Static_assert(sizeof(struct BallisticParams) == 20, "ballistic params record");
_Static_assert(__builtin_offsetof(struct BallisticParams, motionSpeedHi) == 16, "ballistic params record");
extern f32 g_particleNeighborScale;








extern f32 g_particleTrackingMinimum;











void Playerai_ApplyPlayerForces(void *, void *);
f32 Gobjinst_GetActorHeight(void *);
f32 InstHdr_GetActorBaseOffset(void *);
void Graphu64_InterpolateQuaternionWithLinearFallback(void *, f32, void *, void *);
void Graphu64_ClampMotionLength(void *, f32);
extern void MatrixFromQuaternion(f32 *, f32 *);


void Particle_UpdateSineMotion(void *, f32);
f32 native_sqrtf(f32);
CQuatern Graphu64_BuildDirectionQuaternion(f32 *);            /* extern */
#if defined(__has_include)
#endif
#endif
