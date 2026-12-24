#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"





void AnimPool_ReleasePooledEffect(struct CAnimPool *animationPool, SceneActor *effectNode) {
    effectNode->actor.behavior.health = 0;
    if (effectNode->ref != 0) {
        *effectNode->ref -= 1;
    }
    List_RemoveIntrusive(&animationPool->UsedList, effectNode);
    List_AppendIntrusive(&animationPool->FreeList, effectNode);
}
