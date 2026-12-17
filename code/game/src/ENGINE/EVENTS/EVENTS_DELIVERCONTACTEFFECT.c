#include "PORT/STORAGE_VIEW.H"
#include "COMMON/VECTOR4F.H"
#include "include_asm.h"

#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "SYSTEM/CONTACT_EFFECT.H"
typedef struct ContactNode ContactNode;
#if __SIZEOF_POINTER__ > 4
struct ContactNode {
    u8 pad0[0x16E0];
    N64cGuestPtr next; /* 0x16E0 */
};
#else
#line 10
struct ContactNode {
    u8 pad0[0x16E0];
    ContactNode *next; /* 0x16E0 */
};
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_transientPlayerList;
#else
#line 14
extern GUEST_PTR_FIELD(void *) g_transientPlayerList;
#define g_transientPlayerList STORAGE_VIEW(g_transientPlayerList, ContactNode *)
#endif
static inline void dispatchEffect(void *object, void *source, s32 effect, CVector3 position, ContactEffectStyle style) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_effectCallbackFlags[effect].handler)!= 0) {
#else
#line 16
    if (g_effectCallbackFlags[effect].handler != 0) {
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
        GUEST_GET_CB(g_effectCallbackFlags[effect].handler, ContactEffectHandler)(object, source, effect, position, style);
#else
#line 17
        g_effectCallbackFlags[effect].handler(object, source, effect, position, style);
#endif
#line 18
    }
}
/* Delivers a contact effect to objects: when the scene is in mode 4 or the effect's flags allow it, the effect's
 * handler (g_effectCallbackFlags table, flags in the second word: 2 = broadcast, 8 = scene object array) is called either
 * on the target alone or on every other object -- the scene's object array or its registered list
 * and then the player list chained at 0x16E0 -- skipping the target.
 * Byte-exact for us-rev1 (index-addressed actor loop). */
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style) {
    s32 i;
    s32 count;
    LevelActor *actor;
    LevelActor *objects;
    void *other;
    ContactNode *node;
    Shared_World *world = &g_world;
    if (world->mode != 4 && (g_effectCallbackFlags[effect].flags & 0x10) == 0) {
        return;
    }
    if ((g_effectCallbackFlags[effect].flags & 2) == 0) {
        dispatchEffect(target, source, effect, position, style);
        return;
    }
    if ((g_effectCallbackFlags[effect].flags & 8) != 0) {
        count = world->actorCount;
#if __SIZEOF_POINTER__ > 4
        objects = GUEST_GET(world->actors, LevelActor *);
#else
#line 42
        objects = world->actors;
#endif
#line 43
        for (i = 0; i < count; i++) {
            other = &objects[i];
            if (other != target) {
                dispatchEffect(other, source, effect, position, style);
            }
        }
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET(g_transientPlayerList, ContactNode *); node != 0; node = GUEST_GET(node->next, ContactNode *)) {
#else
#line 49
        for (node = g_transientPlayerList; node != 0; node = node->next) {
#endif
            if ((void *)node != target && (char *)&((SharedPlayer *)node)->views1C.view2E8_27.weapon != target) {
                dispatchEffect(node, source, effect, position, style);
            }
        }
    } else {
        count = world->registeredCount;
        for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
            other = GUEST_GET(world->registered[i], void *);
#else
#line 57
            other = world->registered[i];
#endif
#line 58
            if (other != target) {
                dispatchEffect(other, source, effect, position, style);
            }
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(g_transientPlayerList, ContactNode *);
#else
#line 62
        node = g_transientPlayerList;
#endif
        while (node != 0) {
            if ((void *)node != target && (char *)&((SharedPlayer *)node)->views1C.view2E8_27.weapon != target) {
                dispatchEffect(node, source, effect, position, style);
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, ContactNode *);
#else
#line 67
            node = node->next;
#endif
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_EVENTS_EVENTS_DELIVERCONTACTEFFECT_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_EVENTS_EVENTS_DELIVERCONTACTEFFECT_C.H"
#endif
#endif
/* end of guest layout checks */
