#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SHARED_VOIDCALLBACK_H
#define COMMON_SHARED_VOIDCALLBACK_H
#include "TYPES.H"
typedef void (*Shared_VoidCallback)(void);
typedef struct Shared_CallbackHook Shared_CallbackHook;
struct Shared_CallbackHook {
    u32 unknown00[2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 8
    Shared_VoidCallback callback;
#endif
#line 9
};
typedef struct Shared_CallbackOwner Shared_CallbackOwner;
struct Shared_CallbackOwner {
    u32 unknown00[12];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr hook;
#else
#line 13
    Shared_CallbackHook *hook;
#endif
#line 14
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_VOIDCALLBACK_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_VOIDCALLBACK_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
