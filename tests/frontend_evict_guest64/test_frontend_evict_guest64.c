/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Node_EvictExpiredImages walks the table of texture entries (28 bytes each) and the table of timers (8 bytes each) of the
   frontend archive. On 64 bit it indexed them as records of 40 and 28 bytes, so it read the flags and timers of other
   entries, released the wrong images and left expired ones in place, one frame later than the 32 bit build (lockstep gate,
   frame 32). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/SLOTRECATCV1.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Node_EvictExpiredImages(void);

#define GUEST_BASE 0x1000u

static struct {
    char low[0x100];
    struct ArchiveTextureDataEntryView entries[4];
    struct FrontendTextureTimerEntry timers[4];
} arena;

FileState g_frontendResourceState;
int g_n64UiFrameCounterValue = 10;
static int released[8];
static int released_count;

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

int N64Eng_GetFrameCounter(void) { return g_n64UiFrameCounterValue; }
void Node_ReleaseRetainedImageSlot(s32 i) { released[released_count++] = i; }
void Image_ReleaseImage(void *image) { (void)image; }
void Node_ReleaseChunkImages(s32 i) { (void)i; }

int main(void) {
    memset(&arena, 0, sizeof arena);
    g_frontendResourceState.count = 4;
    GUEST_SET(g_frontendResourceState.entries, arena.entries);
    GUEST_SET(g_frontendResourceState.resources, arena.timers);
    g_frontendResourceState.chunkCount = 0;
    g_frontendResourceState.locked = 0;
    /* entry 2 is in use and its timer expired (id 5 before frame 10), the others are not */
    arena.entries[2].flags = 1;
    arena.timers[2].id = 5;
    arena.timers[2].retained = 0;
    arena.timers[1].id = 3; /* a timer of an entry that is not in use is no reason to release */
    Node_EvictExpiredImages();
    assert(released_count == 1 && released[0] == 2 && "the expired timer of the entry in use is the one released");

    /* a retained entry keeps its image */
    released_count = 0;
    arena.timers[2].retained = 1;
    Node_EvictExpiredImages();
    assert(released_count == 0);

    puts("frontend_evict_guest64 ok");
    return 0;
}
