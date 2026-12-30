#ifndef AI_NAV_WHEEL_H
#define AI_NAV_WHEEL_H
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"
extern int Wheel_PreviousDirectionSector(int sector);
extern int Wheel_AdvanceWheelProbe(AiController *p);
extern int Wheel_NextDirectionSector(int sector);

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
s32 Wheel_GetDirectionSector(f32 angle);
void Wheel_MeasureWheelClearance(SharedPlayer *player, s32 wheel);
void Wheel_MeasureWheelReach(SharedPlayer *player, s32 wheel);
void Wheel_PrepareProbeSegments(AiController *controller);
#endif
