#ifndef ENGINE_INSTANCE_STATINST_STATINST_DRAWGEOMETRYVARIANT_H
#define ENGINE_INSTANCE_STATINST_STATINST_DRAWGEOMETRYVARIANT_H
#include "TYPES.H"
#include "COMMON/PROPGEOMETRY.H"
#include "LIGHTING/LIT_MODEL.H"

struct PlacedProp;

void **Statinst_CollectPropResources(void *prop, s32 model, s32 geometryVariant, void **nextResource);
void Statinst_DrawGeometryVariant(PlacedProp *owner, s32 unused, s32 variation, s32 key);
int Statinst_FindPlacedPropIndex(void *wanted, void *key);
signed char Statinst_GetPropGeometryIndex(struct PlacedProp *object);
int Statinst_GetPropModelIndex(char *object);
void Statinst_GiveWalls(PlacedProp *owner);
void Statinst_RegisterGeometryResources(void *owner);
LitModel *Statinst_RequestLight(PlacedProp *owner, void **geometry);
#endif
