#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "input/in_pfs.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "TYPES.H"
#include <string.h>
#include "COMMON/RECORDRECATCV1.H"
#include "MENU/PAK/NOTE/PAK_PROBESTATUS.H"

/* One pak port and one directory for each local player. */
enum { PAK_CHANNELS = IN_PLAYERS, DIRECTORY_BYTES = PAK_CHANNELS * (int)sizeof(PakDirectory) };

extern void Cache_ReleaseResource(void *cache, void *resource);
extern void Cache_DrainAndCompactResources(int);
extern void Control_ReadControllerStates(void);
extern u8 g_controllerPakFrontendState;
extern PakRecord g_controllerPakChannelRecords[];
extern s32 Note_UpdateStatus(s32 a0);
extern void Control_ReleasePakLock(void);

/* Claims the directory buffer of every card. A failed claim leaves no buffer. */
void Note_AllocateScratchBuffer(void) {
    struct CacheResourceBlockView *block;
    void *buffer;

    block = Cache_AllocateResource(0, DIRECTORY_BYTES, 35, &g_pakPakStateNoteName);
    if (block == 0) {
        return;
    }
    buffer = block->data;
    ((g_controllerPakProbeResource) = ((s32 *)block));
    ((g_controllerPakNoteLists) = (void *)(buffer));
    memset(buffer, 0, DIRECTORY_BYTES);
    g_controllerPakProbeActive = 1;
}

/* Releases the save buffer and clears its global state. */
void Note_FreeScratchBuffer(void) {
    Cache_DrainAndCompactResources(0);
    if (((int *)(g_controllerPakProbeResource))) {
        Cache_ReleaseResource(0, ((int *)(g_controllerPakProbeResource)));
        ((g_controllerPakProbeResource) = (0));
        ((g_controllerPakNoteLists) = (void *)(0));
    }
    g_controllerPakProbeActive = 0;
}

/* Probes the Controller Pak slot for kind and records its state: 2 when the probe succeeds, otherwise 3 or 1 depending on Note_UpdateStatus. */
void Note_ProbeStatus(s32 kind)
{
    PakRecord *cur;
    s32 ready;

    if (kind < 0 || kind >= PAK_CHANNELS) {
        return;
    }
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    g_controllerPakFrontendState = 2;

    cur = &g_controllerPakChannelRecords[kind];
    if (g_controllerQueryStatus[kind].errno_ != 0) {
        cur->present = 0;
        ready = 0;
    } else {
        cur->present = IN_PfsMotorProbe(kind) == 0;
        ready = cur->present;
    }

    if (Note_UpdateStatus(kind) != 0) {
        g_controllerPakChannelStates[kind] = 3;
    } else if (ready != 0) {
        g_controllerPakChannelStates[kind] = 2;
    } else {
        g_controllerPakChannelStates[kind] = 1;
    }
    Control_ReleasePakLock();
}

/* Returns entry i of g_controllerPakChannelStatuses when entry i of the state table g_controllerPakChannelStates is 3, otherwise -2. */
s32 Note_GetStatus(s32 index) {
    if (index < 0 || index >= PAK_CHANNELS || g_controllerPakChannelStates[index] != 3) {
        return -2;
    }
    return g_controllerPakChannelStatuses[index];
}

/* Returns whether entry i of the word table g_controllerPakChannelStates equals 2. */
s32 Note_IsChannelReady(s32 index) {
    return index >= 0 && index < PAK_CHANNELS && g_controllerPakChannelStates[index] == 2;
}
