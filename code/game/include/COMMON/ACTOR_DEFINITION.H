#ifndef COMMON_ACTOR_DEFINITION_H
#define COMMON_ACTOR_DEFINITION_H
#include "TYPES.H"
typedef struct ActorDefinitionHeader {
    s32 kind;
    s32 gate;
    u8 pad8[4];
    s16 character;
    s8 first;
    u8 padF;
    s8 second;
    u8 pad11;
    s8 send;
    u8 pad13;
    s32 flags;
} ActorDefinitionHeader;

/* The bounded variant extends the common definition with two bound values. */
typedef struct EffectDefinitionBounds {
    ActorDefinitionHeader header;
    f32 boundsA;
    f32 boundsB;
} EffectDefinitionBounds;

extern ActorDefinitionHeader g_defaultEffectDefinition;
extern EffectDefinitionBounds g_boundedEffectDefinition;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTOR_DEFINITION_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTOR_DEFINITION_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
