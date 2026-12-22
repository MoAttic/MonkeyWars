#ifndef RESMGR_RESMGR_STREAM_CALLBACKS_H
#define RESMGR_RESMGR_STREAM_CALLBACKS_H
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/resmgr_stream_io.H"

/* Stream seek callbacks preserve the handle, byte offset and origin, and return status. */
typedef s32 (*ResourceSeekCallback)(s32 handle, s32 offset, s32 origin);
#endif
