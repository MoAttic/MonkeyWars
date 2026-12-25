#ifndef RESMGR_RESMGR_STRING_MEMORY_H
#define RESMGR_RESMGR_STRING_MEMORY_H
#include "COMMON/MESSAGESEMAPHORE.H"
/* Single-message queue used by the acquire/release helpers. */
typedef struct MessageSemaphore {
    OSMesgQueue queue;
    OSMesg message;
} MessageSemaphore;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
