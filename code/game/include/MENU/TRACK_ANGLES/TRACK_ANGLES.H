#ifndef MENU_TRACK_ANGLES_TRACK_ANGLES_H
#define MENU_TRACK_ANGLES_TRACK_ANGLES_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

s32 Menu_GetTrackSplineStorageSize(void *object);
CVector3 Menu_GetTrackStartAngles(void);
void Menu_TriggerTrackEvent(int event);
#endif
