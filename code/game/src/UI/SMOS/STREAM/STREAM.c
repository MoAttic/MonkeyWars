#include "COMMON/CALLBACK.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "RESMGR/STREAM.H"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/OBJRECAT3CV2.H"
#include "COMMON/LONE/RESOURCE_REQUEST_QUEUE.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/** Copy the same global float to two destinations. */
void Stream_SetFloatPairToNegativeOne(float *first, float *second) {
    float value = g_streamFloatPairInitialValue;
    *first = value;
    *second = value;
}

struct Record;
extern void *Cache_AllocateMemory(s32 size);


void StreamBufferAppend(StreamBuffer *streamBuffer, const void *sourceData, s32 byteCount) {
    if (((uintptr_t)((streamBuffer->data)))== 0) {
#line 24
        void *allocation = Cache_AllocateMemory(byteCount);
        ((streamBuffer->data) = (allocation));
#line 26
        streamBuffer->writePosition = 0;
        streamBuffer->capacity = byteCount;
    }
    {
        s32 t_c = streamBuffer->writePosition;
        u8 *t_0 = ((u8 *)(streamBuffer->data));
#line 32
        XPlus_CopyBytes(t_0 + t_c, sourceData, byteCount);
    }
    streamBuffer->writePosition = (streamBuffer->writePosition) + byteCount;
}

extern void *Cache_AllocateMemory(s32 size);


void Cache_DrainAndCompactResources(s32);

s32 Cache_WaitForResourceLoads(s32 *);


void StreamBufferRead(StreamBuffer *readStream, void *destination, s32 byteCount)
{
  const u8 *sourceBytes;
  const u8 *readCursor;
  readCursor = ((const u8 *)(readStream->data));
#line 50
  readCursor = readCursor + readStream->readPosition;
  sourceBytes = readCursor;
  XPlus_CopyBytes(destination, sourceBytes, byteCount);
  readStream->readPosition = readStream->readPosition + byteCount;
}

void StreamBufferAllocate(StreamBuffer *streamBuffer, s32 capacityBytes) {
    if (((uintptr_t)(streamBuffer->data))== 0) {
#line 58
        void *allocation = Cache_AllocateMemory(capacityBytes);
        ((streamBuffer->data) = (allocation));
#line 60
        streamBuffer->writePosition = 0;
        streamBuffer->capacity = capacityBytes;
    }
}

void StreamBufferFree(StreamBuffer *streamBuffer) {
    void *bufferData;
    bufferData = ((void *)(streamBuffer->data));
#line 68
    if (bufferData != 0) {
        Cache_FreeMemory(bufferData);
        ((streamBuffer->data) = (void *)(0));
#line 71
    }
    streamBuffer->writePosition = 0;
    streamBuffer->readPosition = 0;
    streamBuffer->capacity = 0;
}

void Stream_DrainResourceWork(void) {
    Cache_WaitForResourceLoads(&g_resourceCacheWorker);
    Cache_DrainAndCompactResources(0);
}
