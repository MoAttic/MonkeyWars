#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr items[2];
#else
#line 12
    ItemOvlSceneDispatchSelectedEntityKinds *items[2];
#endif
#line 13
};
struct SceneFrameItemBank {
    s32 reservedWord;
    s32 count;
    struct SceneFrameItemReference items[1];
};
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
struct ParticleEffectRelocationFrame {
    s32 reservedWord;
    s32 count;
    char pad8[0xC];
    ParticleEffectRelocationSlot slots[1];
};
struct PieceGroup {
    s32 reservedWord;
    s32 count;
    Piece pieces[1];
};
struct SceneTriggerQueueOwner {
    char pad0[0x6C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modelBankData;
#else
#line 47
    void *modelBankData;
#endif
#line 48
    char pad70[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr frameResourceData;
#else
#line 49
    void *frameResourceData;
#endif
#line 50
    char pad80[0x1158];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr active;
#else
#line 51
    struct EntryOvlSceneDispatchAndRecycleQueuedTriggers *active;
#endif
#line 52
    char pad11DC[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr spare;
#else
#line 53
    struct EntryOvlSceneDispatchAndRecycleQueuedTriggers *spare;
#endif
#line 54
};
/** Release every active entry of owner and move it onto the spare list. */
void Scene_DispatchAndRecycleQueuedTriggers(SceneTriggerQueueOwner *owner);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
