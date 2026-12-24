#ifndef COMMON_SESSION_CALLBACKS_H
#define COMMON_SESSION_CALLBACKS_H
#include "COMMON/CALLBACK_TYPES.H"
struct SessionCallbacks {
    SessionCallback *initialize;
    SessionCallback *update;
    SessionCallback *draw;
};
extern struct SessionCallbacks g_sessionCallbacks[21];
#endif
