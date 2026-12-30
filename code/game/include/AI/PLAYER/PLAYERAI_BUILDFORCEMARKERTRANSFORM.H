#ifndef AI_PLAYER_PLAYERAI_BUILDFORCEMARKERTRANSFORM_H
#define AI_PLAYER_PLAYERAI_BUILDFORCEMARKERTRANSFORM_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

void Playerai_BuildForceMarkerTransform(char *actorView, s32 unused1, CVector3 *direction);
void *Playerai_FindNearestForceMarker(CPlayerPool *forcePlayerList, void *position);
#endif
