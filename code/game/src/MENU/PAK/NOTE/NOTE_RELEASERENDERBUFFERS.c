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
    ((record->displayLists) = (void *)(0));
#line 15
    ((record->fifo) = (void *)(0));
#line 16
    ((record->zBuffer) = (void *)(0));
#line 17
    ((record->audioHeap) = (void *)(0));
#line 18
    for (i = 2; i >= 0; i--) {
        ((record->frameBuffers[i]) = (void *)(0));
#line 20
    }
}
/* Releases every resource handle the render buffer record holds and clears the record. */
void Note_ReleaseRenderBuffers(struct RenderBufferResources *record) {
    s32 j;
    s32 k;

    if (((void *)(record->displayLists))!= NULL) {
#line 28
        Cache_ReleaseResource(NULL, ((void *)(record->displayLists)));
#line 29
    }
    if (((void *)(record->fifo))!= NULL) {
#line 31
        Cache_ReleaseResource(NULL, ((void *)(record->fifo)));
#line 32
    }
    if (((void *)(record->zBuffer))!= NULL) {
#line 34
        Cache_ReleaseResource(NULL, ((void *)(record->zBuffer)));
#line 35
    }
    if (((void *)(record->audioHeap))!= NULL) {
#line 37
        Cache_ReleaseResource(NULL, ((void *)(record->audioHeap)));
#line 38
    }
    for (j = 0; j < 3; j++) {
        if (((void *)(record->frameBuffers[j]))!= NULL) {
#line 41
            Cache_ReleaseResource(NULL, ((void *)(record->frameBuffers[j])));
#line 42
        }
    }
    record->ready = 0;
    ((record->displayLists) = (void *)(0));
#line 46
    ((record->fifo) = (void *)(0));
#line 47
    ((record->zBuffer) = (void *)(0));
#line 48
    ((record->audioHeap) = (void *)(0));
#line 49
    for (k = 2; k >= 0; k--) {
        ((record->frameBuffers[k]) = (void *)(0));
#line 51
    }
}
