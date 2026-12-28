#ifndef FRONTEND_JOIN_RANDOMIZEJOINREQUESTENTRIES_H
#define FRONTEND_JOIN_RANDOMIZEJOINREQUESTENTRIES_H
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern void Join_RandomizeJoinRequestEntries(s32, s32);

/**
 * Deals count join requests, 1 to 3, with the difficulty tiers spread evenly: no tier comes twice, and each request is as
 * likely to hold one tier as another. Any other count deals nothing.
 */
extern void Join_SpreadJoinRequestEntries(s32 count);
#endif
