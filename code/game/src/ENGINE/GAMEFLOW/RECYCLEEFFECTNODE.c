#include "include_asm.h"
#include "COMMON/RESULTS.H"
#include "COMMON/SCENE_CALLS.H"

/** Unlink an active node and return it to the container's free list. */
void RecycleEffectNode(void *container, EffectPoolNode *node) {
    EffectSlotPool *world = container;
    struct SceneEffect *actor = (struct SceneEffect *)node;
    struct SceneEffect *free_node;

    /* A pool with no active node has no tail to hand over. */
    if (actor != 0 && ((u32)actor->state & 1U)) {
        actor->state = (s32)((u32)actor->state & ~1U);
        if (((uintptr_t)(actor->counter))!= 0) {
#line 13
            (*((s32 *)(actor->counter)))--;
#line 14
        }
        if (((uintptr_t)(actor->prev))!= 0) {
#line 16
            ((struct SceneEffect *)(actor->prev))->next = actor->next;
#line 17
        }
        if (((uintptr_t)(actor->next))!= 0) {
#line 19
            ((struct SceneEffect *)(actor->next))->prev = actor->prev;
#line 20
        }
        if (((struct SceneEffect *)(world->head))== actor) {
#line 22
            world->head = actor->next;
        }
        if (((struct SceneEffect *)(world->tail))== actor) {
#line 25
            world->tail = actor->prev;
        }
        free_node = ((struct SceneEffect *)(world->free));
#line 28
        ((actor->prev) = (void *)(0));
#line 29
        ((actor->next) = (free_node));
#line 30
        ((world->free) = (actor));
#line 31
    }
}

#if defined(VERSION_US)
char s_SetnRecycleeffectnodeEENSPAUSESCText[12] =
    "EENS\\PAUSESC";
#endif
