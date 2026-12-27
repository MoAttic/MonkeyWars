/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The placement and the shadow of an item that turns on the spot.
 */
#include "WORLD/SPINNING_ITEM.H"

#include "RENDER/GEOMETRY_DRAWPARTS.H"

extern void BuildYawMatrix(void *matrix, f32 yaw);
extern void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
extern void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z);
extern void SwapMatrixUpForward(void *matrix);
extern void Graphu64_ConvertMatrixToFixed(void *matrix, void *record);
extern s32 Graphu64_LimitVectorLength(void *vector, f32 longest);

/** The longest position the packed matrix takes. */
static constexpr f32 POSITION_REACH = 20000.0f;
/** What the shadow loses of its size for one unit of height. */
static constexpr f32 SHADOW_SHRINK = 0.1f;
/** The core of a shadow and the middle of a floor pool, as red, green, blue and alpha. */
static const u8 k_shadow[4] = {6, 8, 10, 132};
static const u8 k_pool[4] = {58, 63, 72, 255};

void Item_Place(void *record, CVector3 *position, f32 raised, f32 yaw, f32 scale) {
    f32 matrix[16];
    BuildYawMatrix(matrix, yaw);
    ScaleMatrixLocal(matrix, scale, scale, scale);
    (void)Graphu64_LimitVectorLength(position, POSITION_REACH);
    TranslateMatrix(matrix, position->x, position->y + raised, position->z);
    SwapMatrixUpForward(matrix);
    Graphu64_ConvertMatrixToFixed(matrix, record);
}

/**
 * Draws a soft disc on level ground.
 * @param centre Centre of the disc.
 * @param radius Its radius.
 * @param color Red, green, blue and alpha of its middle.
 */
static void draw_disc(CVector3 centre, f32 radius, const u8 color[4]) {
    f32 matrix[16];
    _Alignas(8) u8 record[64];
    (void)Graphu64_LimitVectorLength(&centre, POSITION_REACH);
    BuildYawMatrix(matrix, 0.0f);
    ScaleMatrixLocal(matrix, radius, 1.0f, radius);
    TranslateMatrix(matrix, centre.x, centre.y, centre.z);
    Graphu64_ConvertMatrixToFixed(matrix, record);
    Geometry_DrawSoftDisc(record, color, false);
}

void Item_DrawShadow(CVector3 ground, f32 radius, f32 height) {
    const f32 size = height > 0.0f ? radius - height * SHADOW_SHRINK : radius;
    if (size > 0.0f)
        draw_disc(ground, size, k_shadow);
}

void Item_DrawFloorPool(CVector3 ground, f32 radius) {
    if (radius > 0.0f)
        draw_disc(ground, radius, k_pool);
}
