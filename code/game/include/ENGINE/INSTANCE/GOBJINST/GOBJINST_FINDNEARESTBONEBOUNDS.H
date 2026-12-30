#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_FINDNEARESTBONEBOUNDS_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_FINDNEARESTBONEBOUNDS_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

struct Shield;

void Gobjinst_DispatchActorTypeUpdate(char *actor);
s32 Gobjinst_FindNearestBoneBounds(char *obj, CVector3 point, struct Shield *out);
#endif
