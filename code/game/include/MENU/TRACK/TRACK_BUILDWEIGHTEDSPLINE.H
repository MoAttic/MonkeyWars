#ifndef MENU_TRACK_TRACK_BUILDWEIGHTEDSPLINE_H
#define MENU_TRACK_TRACK_BUILDWEIGHTEDSPLINE_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/ENTRYRECAT8V4.H"

void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
#endif
