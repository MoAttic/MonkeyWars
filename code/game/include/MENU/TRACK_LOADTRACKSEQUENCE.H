#ifndef MENU_TRACK_LOADTRACKSEQUENCE_H
#define MENU_TRACK_LOADTRACKSEQUENCE_H
#include "COMMON/ENTRYRECAT8V4.H"
extern s32 Track_LoadTrackSequence(s32 resource);

#include "TYPES.H"
#include "COMMON/VECTOR3.H"
CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
#endif
