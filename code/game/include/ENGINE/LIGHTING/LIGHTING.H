#ifndef ENGINE_LIGHTING_LIGHTING_H
#define ENGINE_LIGHTING_LIGHTING_H
#include "TYPES.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/VECTOR3.H"

typedef struct Bounds {
    f32 minX;
    f32 minY;
    f32 minZ;
    f32 maxX;
    f32 maxY;
    f32 maxZ;
} Bounds;

/** The most light volumes one query returns. */
enum { LIGHT_HIT_LIMIT = 64 };

void Lighting_DecodeBoxTransform(u8 *self, u8 *src);
s32 Lighting_EvaluateLocalVolume(SceneLightVolume *lightVolume, CVector3 localPosition, CVector3 *vectorComponents, f32 *intensity);
s32 Lighting_QueryLightVolumes(Bounds *bounds, void *table, void **out, s32 *countOut, u8 *wanted);
s32 Lighting_QueryWorldLightVolumes(Bounds *box, void **out, s32 *outCount);
#endif
