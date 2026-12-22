#ifndef RESMGR_RESMGR_STRING_MEMORY_H
#define RESMGR_RESMGR_STRING_MEMORY_H
#include "COMMON/MESSAGESEMAPHORE.H"
/* Single-message queue used by the acquire/release helpers. */
typedef struct MessageSemaphore {
    OSMesgQueue queue;
    OSMesg message;
} MessageSemaphore;
extern u32 XPlus_UpdateCrc32(u8 *data, u32 length, u32 crc);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
