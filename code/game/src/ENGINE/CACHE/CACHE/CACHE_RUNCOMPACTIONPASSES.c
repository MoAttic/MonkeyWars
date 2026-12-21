#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/RESOURCE_CACHE.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/CONTROLLER_MOTOR_STATE.H"
#include "COMMON/MANAGER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SCENE/CACHE_INITIALIZERESOURCECACHE.H"
#include "TYPES.H"

#undef g_resourceActivityState
extern unsigned char g_resourceActivityState[];
#define g_resourceActivityState STORAGE_VIEW(g_resourceActivityState, ResourceManagerState)

/**
 * Counts one frame of cache activity and runs ten heap compaction passes on the simulation thread.
 * @param unused Unused cache argument kept for the call shape.
 */
void Cache_RunCompactionPasses(s32 unused) {
    s32 passIndex;
    ResourceManagerState *resourceManager;

    (void)unused;
    resourceManager = &g_resourceActivityState;
#if defined(VERSION_US)
    if (resourceManager->active != 0) {
        resourceManager->active--;
    }
    resourceManager->count++;
#else
    resourceManager->active = 1;
    resourceManager->count += 1;
#endif
    for (passIndex = 0; passIndex < 10; passIndex++) {
        Cache_CompactResourceHeap(0, 0);
    }
}
