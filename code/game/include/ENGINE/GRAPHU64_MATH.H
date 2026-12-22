#ifndef ENGINE_GRAPHU64_MATH_H
#define ENGINE_GRAPHU64_MATH_H
/**
 * @module Random direction, affine matrix and fixed matrix helpers of ENGINE/GRAPHU64.
 */
#include <math.h>

#include "PORT/STORAGE_VIEW.H"
#include "COMMON/OBJRECAT4V7.H"

extern CVector3 *Graphu64_BlendRandomZDirection(CVector3 *out, CVector3 *in, f32 amount);
extern void Graphu64_InvertAffineMatrix(f32 *out, f32 *m);
extern unsigned char g_directionMatrixUnitConstants_de[];
#define g_directionMatrixUnitConstants_de STORAGE_VIEW(g_directionMatrixUnitConstants_de, f32)
extern f32 g_turretAimSine;
extern s32 Graphu64_NextRandom(void);
extern f32 k_graphu64RandomDirectionLiteralFirst_de;
extern f32 k_graphu64RandomDirectionLiteralSecond_de;
extern float g_fullFixedMatrixElement0ConversionConstants[32];

#endif
