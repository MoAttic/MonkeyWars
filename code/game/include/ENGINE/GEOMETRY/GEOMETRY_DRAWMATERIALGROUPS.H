#ifndef ENGINE_GEOMETRY_GEOMETRY_DRAWMATERIALGROUPS_H
#define ENGINE_GEOMETRY_GEOMETRY_DRAWMATERIALGROUPS_H
#include "TYPES.H"

void Geometry_DrawMaterialGroups(void);
void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation, s32 direct);
#endif
