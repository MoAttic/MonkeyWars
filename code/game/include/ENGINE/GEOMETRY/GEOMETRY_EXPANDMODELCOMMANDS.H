#ifndef ENGINE_GEOMETRY_GEOMETRY_EXPANDMODELCOMMANDS_H
#define ENGINE_GEOMETRY_GEOMETRY_EXPANDMODELCOMMANDS_H
#include "TYPES.H"

struct CacheResourceBlockView;

void Geometry_ExpandModelCommands(uintptr_t unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel);
#endif
