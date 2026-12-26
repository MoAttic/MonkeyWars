/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The placement and the shadow of an item that turns on the spot.
 */
#include "WORLD/SPINNING_ITEM.H"

extern void BuildYawMatrix(void *matrix, f32 yaw);
extern void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
extern void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z);
extern void SwapMatrixUpForward(void *matrix);
extern void MatrixFromQuaternion(void *quaternion, void *matrix);
extern void Graphu64_ConvertMatrixToFixed(void *matrix, void *record);
extern s32 Graphu64_LimitVectorLength(void *vector, f32 longest);
extern void Geometry_DrawIntensityMask(void *record, s32 pass, u32 alpha);

/** The longest position the packed matrix takes. */
static constexpr f32 POSITION_REACH = 20000.0f;
/** What the shadow loses of its size for one unit of height. */
static constexpr f32 SHADOW_SHRINK = 0.1f;
/** How dark the shadow is, of 255. */
static constexpr u32 SHADOW_ALPHA = 150;

void Item_Place(void *record, CVector3 *position, f32 raised, f32 yaw, f32 scale) {
    f32 matrix[16];
    BuildYawMatrix(matrix, yaw);
    ScaleMatrixLocal(matrix, scale, scale, scale);
    (void)Graphu64_LimitVectorLength(position, POSITION_REACH);
    TranslateMatrix(matrix, position->x, position->y + raised, position->z);
    SwapMatrixUpForward(matrix);
    Graphu64_ConvertMatrixToFixed(matrix, record);
}

void Item_DrawShadow(void *record, CQuatern slope, CVector3 ground, f32 radius, f32 height) {
    f32 matrix[16];
    f32 size = radius * 0.5f;
    if (height > 0.0f)
        size -= height * SHADOW_SHRINK;
    if (!(size > 0.0f))
        size = 0.0f;
    (void)Graphu64_LimitVectorLength(&ground, POSITION_REACH);
    MatrixFromQuaternion(&slope, matrix);
    ScaleMatrixLocal(matrix, size, 1.0f, size);
    TranslateMatrix(matrix, ground.x, ground.y, ground.z);
    Graphu64_ConvertMatrixToFixed(matrix, record);
    Geometry_DrawIntensityMask(record, 1, SHADOW_ALPHA);
}
