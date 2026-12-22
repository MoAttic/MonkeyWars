#ifndef RESMGR_RESMGR_STREAM_IO_H
#define RESMGR_RESMGR_STREAM_IO_H
#include "COMMON/MEMORY_STREAM_BUFFER.H"

/* An open callback consumes the name and mode byte strings and returns a stream handle. */
typedef s32 (*ResourceOpenCallback)(const void *name, const void *mode);
typedef s32 (*ResourceReadCallback)(s32 handle, void *destination, s32 bytes);
#endif
