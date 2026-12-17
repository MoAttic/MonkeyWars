#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_STATEPAIR_H
#define COMMON_STATEPAIR_H
#include "TYPES.H"
#include "COMMON/SELECTIONSCREENSTATE.H"

struct StatePair;
typedef struct StatePair StatePair;
extern StatePair g_frontendTimerState;





extern int g_frontendTransitionCountdown;















struct StatePair;











/* Shared object layout established by command-list consumers. */
struct LinkedCommandEntry {
    u8 padding000[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 45
    struct LinkedCommandEntry *next; /* 0x04 */
#endif
#line 46
    u8 padding008[6];
    u16 kind; /* 0x0E */
    u8 command; /* 0x10, consumers only store this byte */
};
struct CommandListMenu {
    u8 padding000[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 52
    struct LinkedCommandEntry *entries; /* 0x08 */
#endif
#line 53
    u8 padding00C[0x48];
    s32 state; /* 0x54 */
};


struct Widget;
void Tsmos_ScaleWidgetTree(struct Widget *, struct Widget *);

extern void Stage_StartConfiguredMatch(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_STATEPAIR_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_STATEPAIR_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
