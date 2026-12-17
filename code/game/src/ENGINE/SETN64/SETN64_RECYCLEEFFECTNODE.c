#include "include_asm.h"
#include "COMMON/RESULTS.H"

/** Unlink an active node and return it to the container's free list. */
void SetN64_RecycleEffectNode(void *container, EffectPoolNode *node) {
    EffectSlotPool *world = container;
    struct SceneEffect *actor = (struct SceneEffect *)node;
    struct SceneEffect *free_node;

    if (actor->state & 1) {
        actor->state &= ~1;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(actor->counter)!= 0) {
#else
#line 12
        if (actor->counter != 0) {
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(actor->counter, s32 *))--;
#else
#line 13
            (*actor->counter)--;
#endif
#line 14
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(actor->prev)!= 0) {
#else
#line 15
        if (actor->prev != 0) {
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(actor->prev, struct SceneEffect *)->next = actor->next;
#else
#line 16
            actor->prev->next = actor->next;
#endif
#line 17
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(actor->next)!= 0) {
#else
#line 18
        if (actor->next != 0) {
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(actor->next, struct SceneEffect *)->prev = actor->prev;
#else
#line 19
            actor->next->prev = actor->prev;
#endif
#line 20
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(world->head, struct SceneEffect *)== actor) {
#else
#line 21
        if (world->head == actor) {
#endif
#line 22
            world->head = actor->next;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(world->tail, struct SceneEffect *)== actor) {
#else
#line 24
        if (world->tail == actor) {
#endif
#line 25
            world->tail = actor->prev;
        }
#if __SIZEOF_POINTER__ > 4
        free_node = GUEST_GET(world->free, struct SceneEffect *);
#else
#line 27
        free_node = world->free;
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(actor->prev, 0);
#else
#line 28
        actor->prev = 0;
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(actor->next, free_node);
#else
#line 29
        actor->next = free_node;
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->free, actor);
#else
#line 30
        world->free = actor;
#endif
#line 31
    }
}

#if defined(VERSION_US)
char s_SetnRecycleeffectnodeEENSPAUSESCText[12] =
    "EENS\\PAUSESC";
#endif
