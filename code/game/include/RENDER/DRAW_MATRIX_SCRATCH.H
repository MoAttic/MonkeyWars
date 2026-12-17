#ifndef RENDER_DRAW_MATRIX_SCRATCH_H
#define RENDER_DRAW_MATRIX_SCRATCH_H
#include "TYPES.H"
typedef struct { char padding[144]; f32 matrix[7]; } DrawMatrixScratch;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_DRAW_MATRIX_SCRATCH_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_DRAW_MATRIX_SCRATCH_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
