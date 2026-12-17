#ifndef RESMGR_MATRIX_RECORD_VIEWS_H
#define RESMGR_MATRIX_RECORD_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
/* Matrix constructor record: four header words precede the 4x4 matrix. */
typedef struct MatrixRecord {
    u32 header[4];
    Matrix matrix;
} MatrixRecord;
struct Matrix3x4View {
    f32 m[3][4];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RESMGR_MATRIX_RECORD_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RESMGR_MATRIX_RECORD_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
