#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RECORDRECAT1C.H"
#include "OVLGAME/RENDER_BUFFER_RESOURCES.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "OVLGAME/NOTE_RELEASERENDERBUFFERS.H"

/* Clears a record: the words at offsets 0, 4, 8, 0x18 and 0x1C, and the three-word array at 0xC
   from its last entry down. */
void Note_ClearRenderRecord(struct RenderBufferResources *record) {
    s32 i;
    record->ready = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->displayLists, 0);
#else
#line 14
    record->displayLists = 0;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->fifo, 0);
#else
#line 15
    record->fifo = 0;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->zBuffer, 0);
#else
#line 16
    record->zBuffer = 0;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->audioHeap, 0);
#else
#line 17
    record->audioHeap = 0;
#endif
#line 18
    for (i = 2; i >= 0; i--) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(record->frameBuffers[i], 0);
#else
#line 19
        record->frameBuffers[i] = 0;
#endif
#line 20
    }
}
/* Releases every resource handle the render buffer record holds and clears the record. */
void Note_ReleaseRenderBuffers(struct RenderBufferResources *record) {
    s32 j;
    s32 k;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->displayLists, void *)!= NULL) {
#else
#line 27
    if (record->displayLists != NULL) {
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->displayLists, void *));
#else
#line 28
        Cache_ReleaseResource(NULL, record->displayLists);
#endif
#line 29
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->fifo, void *)!= NULL) {
#else
#line 30
    if (record->fifo != NULL) {
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->fifo, void *));
#else
#line 31
        Cache_ReleaseResource(NULL, record->fifo);
#endif
#line 32
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->zBuffer, void *)!= NULL) {
#else
#line 33
    if (record->zBuffer != NULL) {
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->zBuffer, void *));
#else
#line 34
        Cache_ReleaseResource(NULL, record->zBuffer);
#endif
#line 35
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->audioHeap, void *)!= NULL) {
#else
#line 36
    if (record->audioHeap != NULL) {
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->audioHeap, void *));
#else
#line 37
        Cache_ReleaseResource(NULL, record->audioHeap);
#endif
#line 38
    }
    for (j = 0; j < 3; j++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(record->frameBuffers[j], void *)!= NULL) {
#else
#line 40
        if (record->frameBuffers[j] != NULL) {
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
            Cache_ReleaseResource(NULL, GUEST_GET(record->frameBuffers[j], void *));
#else
#line 41
            Cache_ReleaseResource(NULL, record->frameBuffers[j]);
#endif
#line 42
        }
    }
    record->ready = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->displayLists, 0);
#else
#line 45
    record->displayLists = NULL;
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->fifo, 0);
#else
#line 46
    record->fifo = NULL;
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->zBuffer, 0);
#else
#line 47
    record->zBuffer = NULL;
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->audioHeap, 0);
#else
#line 48
    record->audioHeap = NULL;
#endif
#line 49
    for (k = 2; k >= 0; k--) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(record->frameBuffers[k], 0);
#else
#line 50
        record->frameBuffers[k] = NULL;
#endif
#line 51
    }
}
