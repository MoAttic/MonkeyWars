#ifndef GAME_PLAYER_RULES_H
#define GAME_PLAYER_RULES_H
#include "TYPES.H"
typedef struct Rules Rules;
struct Rules {
    char pad0[0x24];
    s32 teams;
    char pad28[0x78 - 0x28];
    s32 teamRule;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GAME_PLAYER_RULES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GAME_PLAYER_RULES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
