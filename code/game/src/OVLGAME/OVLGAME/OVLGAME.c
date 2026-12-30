#include <stddef.h>
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/S1.H"
#include "OVLGAME/OVLGAME/OVLGAME.H"

void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *animationPool) {
    SceneActor *sceneEffect;
    s32 i;

    List_InitializeIntrusive(&animationPool->FreeList, offsetof(SceneActor, prev), offsetof(SceneActor, next));
    List_InitializeIntrusive(&animationPool->UsedList, offsetof(SceneActor, prev), offsetof(SceneActor, next));
    i = 0;
    sceneEffect = animationPool->DynAnims;
    do {
        List_AppendIntrusive(&animationPool->FreeList, sceneEffect);
        i += 1;
        sceneEffect += 1;
    } while (i < 32);
}

#if defined(VERSION_US)
unsigned int k_OvlgameEncodedWords[3] = {
    0x61775200, 0x00100100, 0x00080091,
};
#endif
