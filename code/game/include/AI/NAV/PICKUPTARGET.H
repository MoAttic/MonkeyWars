#ifndef AI_NAV_PICKUPTARGET_H
#define AI_NAV_PICKUPTARGET_H
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
extern s32 Nav_IsPickupObjectInPairCategory(s32 objectId);
extern s32 Nav_AddInactiveObjectGoals(void);
extern s32 Nav_AddPickupGoalsByObjectIds(s32 *ids);
extern s32 Nav_IsPickupObjectInSixEntryCategory(s32 objectId);

#include "TYPES.H"
s32 Nav_GetWeaponPickupGoalClass(void **pickupHandle);
#endif
