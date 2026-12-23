#ifndef AI_NAV_WHEEL_H
#define AI_NAV_WHEEL_H
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"
extern int Wheel_PreviousDirectionSector(int sector);
extern int Wheel_AdvanceWheelProbe(AiController *p);
extern int Wheel_NextDirectionSector(int sector);
#endif
