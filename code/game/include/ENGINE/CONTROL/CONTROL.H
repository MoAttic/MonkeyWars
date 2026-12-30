#ifndef ENGINE_CONTROL_CONTROL_H
#define ENGINE_CONTROL_CONTROL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ControllerProfile;

s32 Control_AnyControllerConnected(void);
void Control_DisableAllControllerPaks(void);
void Control_DisableControllerPak(int controllerPort);
void Control_EnableControllerPak(int controllerPort);
unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);
int Control_IsNavDown(void *controllerProfile);
int Control_IsNavUp(void *controllerProfile);
int Control_IsStartPressed(struct ControllerProfile *object);
s32 Control_TakePakChange(s32 controllerPort);
void Control_UpdateControllerRumble(ControllerProfile *profile);
#endif
