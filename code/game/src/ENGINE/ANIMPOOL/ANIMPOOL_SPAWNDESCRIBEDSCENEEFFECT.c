#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* Returns a scene actor to the free list of the world's pool and takes it off its spawner's count. An actor that is
 * already free stays as it is: the update frees one that left the view while its holder still points at it. */
s32 Animpool_ReleaseSceneEffect(SceneActor *node) {
    if (node == 0 || List_ContainsIntrusiveNode(&g_world.effectPool[0].FreeList, node)) {
        return g_world.effectPool[0].FreeList.count;
    }
    node->actor.behavior.health = 0;
    if (node->ref != 0) {
        *node->ref -= 1;
    }
    List_RemoveIntrusive(&g_world.effectPool[0].UsedList, node);
    return List_AppendIntrusive(&g_world.effectPool[0].FreeList, node);
}
