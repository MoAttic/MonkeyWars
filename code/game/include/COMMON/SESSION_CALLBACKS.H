#ifndef COMMON_SESSION_CALLBACKS_H
#define COMMON_SESSION_CALLBACKS_H
struct SessionCallbacks {
    void *initialize;
    void *update;
    void *draw;
};
extern struct SessionCallbacks g_sessionCallbacks[21];
#endif
