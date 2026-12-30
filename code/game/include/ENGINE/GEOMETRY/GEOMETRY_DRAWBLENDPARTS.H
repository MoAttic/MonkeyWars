#ifndef ENGINE_GEOMETRY_GEOMETRY_DRAWBLENDPARTS_H
#define ENGINE_GEOMETRY_GEOMETRY_DRAWBLENDPARTS_H
#include <stdint.h>
#include "TYPES.H"

struct LitModel;

void Geometry_QueueDeferredModel(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation);
void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation);
void Geometry_QueueModelInstance(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation, uint64_t caster);
void Geometry_SetViewEffect(int viewEffect);
#endif
