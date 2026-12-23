#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_ROUND_RULES_H
#define COMMON_GAMEPLAY_ROUND_RULES_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"




typedef struct FragTagSelectionProfileView FragTagSelectionProfileView;
struct FragTagSelectionProfileView {
    char pad0[0x80];
    s8 team; /* +0x80: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
    char pad81[0xF];
    u8 assigned; /* +0x90: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
    char pad91[0x3];
    u8 selected; /* +0x94: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
};





typedef struct FragTagActiveProfileView FragTagActiveProfileView;
struct FragTagActiveProfileView {
    char pad0[0x8F];
    s8 fragTagEnabled; /* +0x8F: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
};


typedef struct FragTagTeamProfileView FragTagTeamProfileView;
struct FragTagTeamProfileView {
    char pad0[0x80];
    s8 team; /* +0x80: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
    char pad81[0xE];
    u8 fragTagEnabled; /* +0x8F: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
    char pad90[0x4];
    u8 selected; /* +0x94: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
};


typedef struct FragTagAssignmentProfileView FragTagAssignmentProfileView;
struct FragTagAssignmentProfileView {
    char pad0[0x8F];
    u8 fragTagEnabled; /* +0x8F: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
    s8 assigned; /* +0x90: src/Player_UpdateFragTagSelection_GameplayRoundRules.c */
};


#if defined(__has_include)
#endif
#endif
