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
/* 4 kind + 4 gate + 4 pad8 + 2 character + 1 first + 1 padF + 1 second + 1 pad11 + 1 send + 1 pad13 + 4 flags = 24. */
_Static_assert(sizeof(ActorDefinitionHeader) == 24, "actor definition header record");

/* The model keyed definition read straight from the pack, little endian, no pointer member. */
typedef struct ActorDefinitionModelRecord {
    s32 kind;
    s32 flags;
    u8 unusedBytes[0x20];
    s16 modelIndex;
} ActorDefinitionModelRecord;
_Static_assert(sizeof(ActorDefinitionModelRecord) == 0x2C, "model keyed actor definition size");

/* The bounded variant extends the common definition with two bound values. */
typedef struct EffectDefinitionBounds {
    ActorDefinitionHeader header;
    f32 boundsA;
    f32 boundsB;
} EffectDefinitionBounds;

extern ActorDefinitionHeader g_defaultEffectDefinition;
extern EffectDefinitionBounds g_boundedEffectDefinition;
#if defined(__has_include)
#endif
#endif
