#ifndef FRONTEND_JOIN_JOIN_CYCLEJOINREQUESTRANK_H
#define FRONTEND_JOIN_JOIN_CYCLEJOINREQUESTRANK_H
#include "TYPES.H"

s32 Join_GetJoinRankThreshold(s32 column, s32 row);
s32 Join_RequestJoinOptionsExit(void);
s32 Join_RequestJoinOptionsExitAlternate(void);
void Join_ResetJoinRequestEntries(void);
#endif
