#ifndef ENGINE_INSTANCE_STATINST_STATINST_H
#define ENGINE_INSTANCE_STATINST_STATINST_H
#include "TYPES.H"
#include "COMMON/PROPGEOMETRY.H"

void Statinst_DispatchAttachmentEvents(void *object, s32 all);
void Statinst_DrawDistanceFadedModel(PlacedProp *owner);
void Statinst_DrawModel(PlacedProp *owner);
s32 Statinst_UpdateDistanceFade(void *prop, void *cameraAddress);
#endif
