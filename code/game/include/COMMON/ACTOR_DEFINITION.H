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
