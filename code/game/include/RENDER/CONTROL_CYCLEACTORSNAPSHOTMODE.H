#ifndef RENDER_CONTROL_CYCLEACTORSNAPSHOTMODE_H
#define RENDER_CONTROL_CYCLEACTORSNAPSHOTMODE_H
#include "TYPES.H"
#include "COMMON/ACTORRECAT5E0.H"
extern f32 Control_SampleEffectCurve(SampledEffectCurveState *p);
extern s32 Control_GetSnapshotActorId(void);
extern void Control_InitializeCurvePlayer(SampledEffectCurveState *record, void *curve);
#endif
