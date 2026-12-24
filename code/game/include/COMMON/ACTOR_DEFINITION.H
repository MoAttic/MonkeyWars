#ifndef COMMON_ACTOR_DEFINITION_H
#define COMMON_ACTOR_DEFINITION_H
#include <stddef.h>
#include "TYPES.H"
typedef struct ActorDefinitionHeader {
    s32 kind;
    s32 gate;
    union {
        u8 pad8[4];
        f32 radius; /* 0x8: prop geometry radius */
    };
    s16 character;
    s8 first;
    union {
        u8 padF;
        s8 key2; /* 0xF: second key of a static model animation */
    };
    s8 second;
    u8 pad11;
    s8 send;
    u8 pad13;
    s32 flags;
} ActorDefinitionHeader;
/* 4 kind + 4 gate + 4 pad8 + 2 character + 1 first + 1 padF + 1 second + 1 pad11 + 1 send + 1 pad13 + 4 flags = 24. */
_Static_assert(sizeof(ActorDefinitionHeader) == 24, "actor definition header record");
_Static_assert(offsetof(ActorDefinitionHeader, radius) == 8, "actor definition header record");
_Static_assert(offsetof(ActorDefinitionHeader, key2) == 0xF, "actor definition header record");
_Static_assert(offsetof(ActorDefinitionHeader, flags) == 0x14, "actor definition header record");
/* The model keyed definition read straight from the pack, little endian, no pointer member. */
typedef struct ActorDefinitionModelRecord {
    s32 kind;
    s32 flags;
    u8 unusedBytes[0x20];
    s16 modelIndex;
} ActorDefinitionModelRecord;
_Static_assert(sizeof(ActorDefinitionModelRecord) == 0x2C, "model keyed actor definition size");

/* The definition of a scene effect, a kind 8 definition: the header, then the sizes that Gobjinst_GetActorRadius and
 * Gobjinst_GetActorHeight read. Effect_InitEffectPool fills both shared definitions. It writes the sizes of the bounded one
 * only, so an effect with the default definition has a radius of zero, and its flag gives it a fixed height. */
typedef struct EffectDefinitionBounds {
    ActorDefinitionHeader header;
    f32 radius;
    f32 height;
} EffectDefinitionBounds;
_Static_assert(sizeof(EffectDefinitionBounds) == 32, "scene effect definition record");
_Static_assert(offsetof(EffectDefinitionBounds, radius) == 0x18, "scene effect definition record");
_Static_assert(offsetof(EffectDefinitionBounds, height) == 0x1C, "scene effect definition record");

/* The definition every particle shares, a kind 0 definition: the header, then the sizes that Gobjinst_GetActorRadius,
 * Gobjinst_GetActorHeight and InstHdr_GetActorBaseOffset read of a kind 0 object. Batch_InitSlotPool fills the header and
 * nothing writes the sizes, so a particle is a point: its extent is zero. */
typedef struct ParticleActorDefinition {
    ActorDefinitionHeader header;
    f32 radius;
    f32 height;
    f32 baseOffset;
} ParticleActorDefinition;
_Static_assert(sizeof(ParticleActorDefinition) == 0x24, "particle actor definition record");
_Static_assert(offsetof(ParticleActorDefinition, radius) == 0x18, "particle actor definition record");
_Static_assert(offsetof(ParticleActorDefinition, height) == 0x1C, "particle actor definition record");
_Static_assert(offsetof(ParticleActorDefinition, baseOffset) == 0x20, "particle actor definition record");

extern ParticleActorDefinition g_particleActorDefinition;
extern EffectDefinitionBounds g_defaultEffectDefinition;
extern EffectDefinitionBounds g_boundedEffectDefinition;
#if defined(__has_include)
#endif
#endif
