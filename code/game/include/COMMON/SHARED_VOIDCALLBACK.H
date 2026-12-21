#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SHARED_VOIDCALLBACK_H
#define COMMON_SHARED_VOIDCALLBACK_H
#include "TYPES.H"
typedef void (*Shared_VoidCallback)(void);
typedef struct Shared_CallbackHook Shared_CallbackHook;
struct Shared_CallbackHook {
    u32 unknown00[2];
    void *callback;
#line 9
};
typedef struct Shared_CallbackOwner Shared_CallbackOwner;
struct Shared_CallbackOwner {
    u32 unknown00[12];
    void *hook;
#line 14
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
