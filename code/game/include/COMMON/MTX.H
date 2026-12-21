#ifndef COMMON_MTX_H
#define COMMON_MTX_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct Mtx;
struct Mtx {
    CVector3 right;
    f32 m03;
    CVector3 up;
    f32 m13;
    CVector3 forward;
    f32 m23;
    f32 m30;
    f32 m31;
    f32 m32;
    f32 m33;
};

extern float g_planeProjectionAndDirectionConstants[2];

extern float g_boundedApproachStepConstants[2];

extern float g_axisAngleMatrixHomogeneousScale;




extern float g_directionFallbackAxisScale;



extern float g_wrappedInterpolationPeriod;





extern float g_directionMatrixHomogeneousScale;




struct Mtx;
typedef struct Mtx Mtx;

extern float g_wrappedDifferenceUpperPeriod;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
