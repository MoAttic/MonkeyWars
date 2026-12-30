#ifndef ENGINE_GRAPHU64_BUILDDIRECTIONMATRIX_H
#define ENGINE_GRAPHU64_BUILDDIRECTIONMATRIX_H
#include "TYPES.H"
#include "COMMON/MTX.H"
#include "COMMON/VECTOR3.H"

struct Mtx;

void BuildDirectionMatrix(Mtx *m, CVector3 *direction);
void BuildPitchMatrix(void *rest, f32 pitchAngle);
void BuildRollMatrix(void *matrix, f32 rollAngle);
void CopyMatrix(float *destinationMatrix, float *sourceMatrix);
void Graphu64_BuildPlaneProjectionMatrix(void *projection, void *projectionDirection, f32 plane);
void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOutput);
void Graphu64_GetMatrixTranslation(char *object, float *output);
void Graphu64_ScaleMatrixWorld(void *matrix, f32 sx, f32 sy, f32 sz);
void MultiplyQuaternions(void *productQuaternion, void *leftQuaternion, void *rightQuaternion);
void PitchMatrixLocal(void *matrixStorage, f32 pitchAngle);
void RollMatrix(void *matrixStorage, f32 rollAngle);
void RollMatrixLocal(void *matrix, f32 rollAngle);
void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
void SwapMatrixUpForward(struct Mtx *object);
void TranslateMatrix(char *object, float x, float y, float z);
#endif
