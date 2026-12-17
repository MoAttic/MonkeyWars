#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ACHIEVE_ACHIEVE_MATCH_SETUP_H
#define ACHIEVE_ACHIEVE_MATCH_SETUP_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/STATERECAT91.H"
struct MatchMenuApplySlotValueGfx {
    char pad00[0xD];
    unsigned char mode;
    char pad0E[0x16];
    s8 matchQualifierFirst;
    s8 matchQualifierSecond;
    char pad26[0xAA];
    RosterSlot slots[8];
};
struct PlayerLoadoutSelectionView {
    char pad[0x5D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr info;
#else
#line 21
    struct PlayerLoadoutInfo *info;
#endif
#line 22
    char pad5DC[0x26];
    struct {
        unsigned char flag;
        unsigned char value;
    } options[22];
};
#include "WEAPONS/PLAYER_INVENTORY.H"
extern s32 Achieve_MatchQualifies(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_ACHIEVE_MATCH_SETUP_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_ACHIEVE_MATCH_SETUP_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
