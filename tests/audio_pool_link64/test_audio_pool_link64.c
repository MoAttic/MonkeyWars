/* SPDX-License-Identifier: GPL-3.0-or-later */
/* AudioWorld_InitializePendingSoundPool links its 32 voices into the active list one after the other: each voice follows the
   previous one and the list head's prev names the last. On 64 bit the link after the head was written through a ListNode
   (prev first), a record that lays its members in the other order than ListLink (next first), so the head's prev never
   moved, every voice followed the head, and the pool differed from the 32 bit one. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LISTNODE.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void AudioWorld_InitializePendingSoundPool(ChannelSet *set, s32 owner);

#define GUEST_BASE 0x1000u

static struct {
    char low[0x100];
    ChannelSet set;
} arena;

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

void Audio_InitializeVoiceRecord(void *record, int owner, int value) {
    (void)record;
    (void)owner;
    (void)value;
}

extern void test_sequence(void);

int main(void) {
    test_sequence();
    ChannelSet *set = &arena.set;
    ListLink *head = &set->active;
    ListLink *at = head;
    int count = 0;
    AudioWorld_InitializePendingSoundPool(set, 5);
    /* forward from the head: the voices in order, then the head again */
    for (count = 0; count < 32; count++) {
        ListLink *next = n64c_guest_pointer(n64c_gp_word(at->next));
        assert(next == &set->voices[count].link && "each voice follows the previous one");
        assert(n64c_guest_pointer(n64c_gp_word(next->prev)) == at && "and names it as its prev");
        at = next;
    }
    assert(n64c_guest_pointer(n64c_gp_word(at->next)) == head && "the last voice closes the ring");
    assert(n64c_guest_pointer(n64c_gp_word(head->prev)) == at && "the head's prev names the last voice");
    puts("audio_pool_link64 ok");
    return 0;
}
