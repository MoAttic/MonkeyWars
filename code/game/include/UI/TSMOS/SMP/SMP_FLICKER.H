#ifndef UI_TSMOS_SMP_SMP_FLICKER_H
#define UI_TSMOS_SMP_SMP_FLICKER_H
#include "COMMON/ANIMATION.H"

extern void SmpFlicker_RegisterFlickerClass(void);

extern void SmpFlicker_InitFlicker(FlickerUpdateState*flicker, s32 sampleCount);
#endif
