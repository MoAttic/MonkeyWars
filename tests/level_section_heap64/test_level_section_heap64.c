/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Cache_RequestLevelSection on 64 bit must request a level section through the guest cache request, as the 32 bit
   build does, so the guest heap takes the same block at the same address. A section served from the native heap leaves
   no guest block, every later heap block lands elsewhere and the lockstep gate splits at frame 1. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void **Cache_RequestLevelSection(void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);

static int native_binds;
static int node_acquires;
static int guest_requests;
static u32 requested_size;
static s32 requested_source;
static int located_selector;
static void *answer = (void *)0x1234;

s32 g_resourceHeapLockUsers;
char g_resourceHeapLockQueue[256];

unsigned int n64c_guest_word(const void *host) { return (unsigned int)(__UINTPTR_TYPE__)host; }

unsigned int n64c_scene_section_handle(unsigned int key, const void *ramDirectory, unsigned int section, unsigned int *sizeOut) {
    (void)key;
    (void)ramDirectory;
    (void)section;
    native_binds++;
    if (sizeOut) *sizeOut = 24;
    return 0x70000001u;
}

int n64c_scene_node_release_word(unsigned int word) {
    (void)word;
    return 1;
}

void *Cache_AcquireResourceNodeWithEviction(s32 a, s32 b) {
    (void)a;
    (void)b;
    node_acquires++;
    return 0;
}

unsigned int __osDisableInt(void) { return 0; }
void __osRestoreInt(unsigned int token) { (void)token; }
void osRecvMesg(void) {}
void osSendMesg(void) {}

s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut) {
    (void)directory;
    (void)bankOffset;
    located_selector = sectionIndex;
    *sectionSizeOut = 24;
    return 0x4000;
}

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, s32 owner, void *tag, const char *spare, u32 direct) {
    (void)unused;
    (void)key;
    (void)mode;
    (void)owner;
    (void)tag;
    (void)spare;
    (void)direct;
    guest_requests++;
    requested_size = size;
    requested_source = (s32)source;
    return answer;
}

int main(void) {
    void **node = Cache_RequestLevelSection((void *)0x10, 9, 0x77, 0, 0, 0);
    assert(native_binds == 0 && "the 64 bit build must not serve a level section from the native heap");
    assert(node_acquires == 0);
    assert(guest_requests == 1 && "the section goes through the guest cache request");
    assert(located_selector == 9);
    assert(requested_size == 24 && requested_source == 0x4000);
    assert(node == (void **)answer);
    puts("level_section_heap64 ok");
    return 0;
}
