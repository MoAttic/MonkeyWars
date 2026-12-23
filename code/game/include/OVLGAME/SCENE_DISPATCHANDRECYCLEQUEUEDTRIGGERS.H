#include "PORT/PTR_OPS.H"
#line 1
#ifndef OVLGAME_SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS_H
#define OVLGAME_SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/LEVEL.H"
#include "COMMON/ENTRYRECAT0V3.H"
struct Level {
    char pad0[0x11C0];
    s32 counts[2];
    char pad11C8[8];
    LevelItem *items[2];
};
struct SceneFrameItemBank {
    s32 reservedWord;
    s32 count;
    struct SceneFrameItemReference items[1];
};
/* Two header words (8) plus one 32 byte SceneFrameItemReference: 8 + 32 = 40. */
_Static_assert(sizeof(struct SceneFrameItemBank) == 40, "scene frame item bank record");
struct Ent {
    u32 kind;
    char pad4[0x24];
    f32 scaledValueA;
    char pad2C[4];
    f32 scaledValueB;
    f32 scaledValueC;
    char pad38[0x18];
    f32 scaledValueD;
    f32 scaledValueE;
    f32 scaledValueF;
    char pad5C[0x90];
    f32 scaledKind11ValueA;
    f32 scaledKind11ValueB;
};
/* scaledKind11ValueB sits at 0xF0 and ends the record: 0xF0 + 4 = 0xF4 = 244. */
_Static_assert(sizeof(struct Ent) == 244, "entity definition record");
_Static_assert(__builtin_offsetof(struct Ent, scaledKind11ValueB) == 0xF0, "entity definition record");
struct ParticleEffectRelocationFrame {
    s32 reservedWord;
    s32 count;
    char pad8[0xC];
    struct ParticleEffectRelocationSlot slots[1];
};
/* Header 8 + pad 0xC = 0x14, the first slot starts there, one slot is 8 + 0x30 = 56: 0x14 + 56 = 76. */
_Static_assert(sizeof(struct ParticleEffectRelocationFrame) == 76, "particle effect relocation record");
/** Release every active entry of owner and move it onto the spare list. */
void Scene_DispatchAndRecycleQueuedTriggers(struct Shared_World *scene);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
