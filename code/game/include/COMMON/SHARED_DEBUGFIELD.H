#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SHARED_DEBUGFIELD_H
#define COMMON_SHARED_DEBUGFIELD_H
#include "COMMON/SHARED_MENUSELECTION.H"
#include "TYPES.H"
typedef struct Shared_DebugField Shared_DebugField;
struct Shared_DebugField {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr name;
#else
#line 7
    char *name;
#endif
#line 8
    u32 type;
    u32 unknown08[3];
    f32 scale;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr get;
#else
#line 11
    void *(*get)(void);
#endif
#line 12
};
typedef struct Shared_DebugWidget Shared_DebugWidget;
struct PlayerRankInner;
struct Shared_DebugWidget {
    u32 unknown00;
    s16 type;
    u16 unknown06;
    u32 unknown08[3];
    union {
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr field;
#else
#line 21
        Shared_DebugField *field;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr text;
#else
#line 22
        char **text;
#endif
#line 23
    };
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr inner;
#else
#line 24
    struct PlayerRankInner *inner;
#endif
#line 25
};





#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileSelectionResources[];
#else
#line 63
extern Shared_DebugField *g_profileSelectionResources[];
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_DEBUGFIELD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_DEBUGFIELD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
