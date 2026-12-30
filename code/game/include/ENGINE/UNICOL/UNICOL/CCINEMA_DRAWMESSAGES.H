#ifndef ENGINE_UNICOL_UNICOL_CCINEMA_DRAWMESSAGES_H
#define ENGINE_UNICOL_UNICOL_CCINEMA_DRAWMESSAGES_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"

void CCinema_DrawMessages(void);
s32 CCinema_RequestTrackWithCallbacks(s32 requestId, ContextCallback requestContextCallback, VoidCallback completionCallback);
#endif
