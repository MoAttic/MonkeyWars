#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"





void AnimPool_ReleasePooledEffect(struct CAnimPool *animationPool, struct SceneEffect *effectNode) {
    s32 *referenceCount;

#if __SIZEOF_POINTER__ > 4
    referenceCount = GUEST_GET(effectNode->ref, s32 *);
#else
#line 13
    referenceCount = effectNode->ref;
#endif
#line 14
    effectNode->angle = 0;
    if (referenceCount != 0) {
        *referenceCount -= 1;
    }
    List_RemoveIntrusive(&animationPool->UsedList, effectNode);
    List_AppendIntrusive(&animationPool->FreeList, effectNode);
}
