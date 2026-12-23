#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"

s32 Animpool_ReleaseSceneEffect(struct SceneEffect *node) {
    s32 *counter;

    counter = ((s32 *)(node->ref));
#line 90
    node->angle = 0;
    if (counter != 0) {
        *counter -= 1;
    }
    List_RemoveIntrusive(&g_spawnedActorList, node);
    return List_AppendIntrusive(&g_sceneEffectSpawnList, node);
}
