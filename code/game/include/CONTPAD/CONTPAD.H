#ifndef CONTPAD_CONTPAD_H
#define CONTPAD_CONTPAD_H
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT5F14.H"
#include "FX/CONTROLLER_INPUT.H"
#include "FX/CONTPAD_INITCONTROLLERINPUT.H"
extern void ContPad_BuildControllerState(ControllerInput *input, struct SharedPlayer *player);
extern void ContPad_PlaceController(void *input, CVector3 position);
extern s32 ContPad_SwapButtonPairs(s32);

int ContPad_NativeWeaponWheelHeld(const void *player);
#endif
