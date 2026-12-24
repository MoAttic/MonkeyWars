#ifndef AI_NAV_PICKUP_H
#define AI_NAV_PICKUP_H
#include "COMMON/ACTORREC.H"
extern s32 Nav_AdvancePickupRouteSelection(AiController *sel);
extern s32 Nav_AppendDirectionalRouteStage(AiController *sel);
extern s32 Nav_InsertPickupRouteNode(AiController *sel);
#endif
