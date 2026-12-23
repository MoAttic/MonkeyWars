#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SELF_H
#define COMMON_SELF_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
extern float g_wheelNegativeAngleWrap;






extern float g_wheelMinimumSectorAngle;


extern float g_wheelSectorConversionLimits[2];


extern float g_wheelPositiveAngleWrap;

extern float g_wheelMaximumSectorAngle;


struct LevelActor;











extern float g_wheelAngleToSectorScale;




extern float g_wheelSectorAngleOffset;

struct LevelActor;







extern float g_behaviorInitialPlayerLevel;

extern float g_behaviorInitialPlayerDistance;






extern s32 Graphu64_NextRandom(void);

struct CNavData_t;
extern s32 Portal_CollectIncidentLinks(struct CNavData_t *, s32, s32 *, s32 *);
#if defined(__has_include)
#endif
#endif
