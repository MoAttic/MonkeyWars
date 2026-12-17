#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MENUSELECTIONMESSAGE_H
#define COMMON_MENUSELECTIONMESSAGE_H
#include "TYPES.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"

/* The selection-message screen g_resultsModelPreviewScreen: its menu rules block, then its item and reply state. */
struct SelectionMessageScreen;

struct SoundOptionsScreen;
struct SoundOptionsScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 14
    void *menu;
#endif
#line 15
    char pad4[0x8 - 0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr music;
#else
#line 16
    void *music;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr effects;
#else
#line 17
    void *effects;
#endif
#line 18
    char pad10[0x14 - 0x10];
    s32 target;
};




struct ActorDefinitionHeader;


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENUSELECTIONMESSAGE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENUSELECTIONMESSAGE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
