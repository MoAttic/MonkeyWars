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
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((streamBuffer->data))== 0) {
#else
#line 23
    if ((streamBuffer->data) == 0) {
#endif
#line 24
        void *allocation = Cache_AllocateMemory(byteCount);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(streamBuffer->data, allocation);
#else
#line 25
        streamBuffer->data = allocation;
#endif
#line 26
        streamBuffer->writePosition = 0;
        streamBuffer->capacity = byteCount;
    }
    {
        s32 t_c = streamBuffer->writePosition;
#if __SIZEOF_POINTER__ > 4
        u8 *t_0 = GUEST_GET(streamBuffer->data, u8 *);
#else
#line 31
        u8 *t_0 = streamBuffer->data;
#endif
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
#if __SIZEOF_POINTER__ > 4
  readCursor = GUEST_GET(readStream->data, const u8 *);
#else
#line 49
  readCursor = readStream->data;
#endif
#line 50
  readCursor = readCursor + readStream->readPosition;
  sourceBytes = readCursor;
  XPlus_CopyBytes(destination, sourceBytes, byteCount);
  readStream->readPosition = readStream->readPosition + byteCount;
}

void StreamBufferAllocate(StreamBuffer *streamBuffer, s32 capacityBytes) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(streamBuffer->data)== 0) {
#else
#line 57
    if (streamBuffer->data == 0) {
#endif
#line 58
        void *allocation = Cache_AllocateMemory(capacityBytes);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(streamBuffer->data, allocation);
#else
#line 59
        streamBuffer->data = allocation;
#endif
#line 60
        streamBuffer->writePosition = 0;
        streamBuffer->capacity = capacityBytes;
    }
}

void StreamBufferFree(StreamBuffer *streamBuffer) {
    void *bufferData;
#if __SIZEOF_POINTER__ > 4
    bufferData = GUEST_GET(streamBuffer->data, void *);
#else
#line 67
    bufferData = streamBuffer->data;
#endif
#line 68
    if (bufferData != 0) {
        Cache_FreeMemory(bufferData);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(streamBuffer->data, 0);
#else
#line 70
        streamBuffer->data = 0;
#endif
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
