#ifndef ENGINE_GEOMETRY_GEOMETRY_DRAWMATERIALGROUPS_H
#define ENGINE_GEOMETRY_GEOMETRY_DRAWMATERIALGROUPS_H
#include "TYPES.H"

struct Pack_Model;

void Geometry_DrawMaterialGroups(void);
void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation, s32 direct);
/**
 * Finds the first variant of a model by its object index and loads it at once, as Geometry_QueueDirectModel draws it.
 * @param modelIndex The object index, as Scene_GetIndexedModelResource gives it.
 * @return The model, or null while it is not there.
 */
const struct Pack_Model *Geometry_DirectModel(s32 modelIndex);
#endif
