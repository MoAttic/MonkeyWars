#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"





void AnimPool_ReleasePooledEffect(struct CAnimPool *animationPool, SceneActor *effectNode) {
    /* A second release would splice the free list through the used list's ends and counts. */
    if (animationPool == 0 || effectNode == 0 ||
        List_ContainsIntrusiveNode(&animationPool->FreeList, effectNode)) {
        return;
    }
    effectNode->actor.behavior.health = 0;
    if (effectNode->ref != 0) {
        *effectNode->ref -= 1;
    }
    List_RemoveIntrusive(&animationPool->UsedList, effectNode);
    List_AppendIntrusive(&animationPool->FreeList, effectNode);
}
