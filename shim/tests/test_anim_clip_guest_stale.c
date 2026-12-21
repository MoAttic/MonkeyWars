/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest side of the native animation clip trusted a cache node whose block address and size had not changed: the clip
 * decoded from an earlier occupant of the block answered for the next one (a cache evicts one animation and loads the next
 * into the hole, and animations of one actor family have the same size), and a refusal of bytes that were not yet, or no
 * longer, a valid pack stood for every later call, so the actor posed as the identity for as long as the node lived. Both
 * must follow the bytes of the block. Runs on the 64 bit arena only. */
#include "../core/n64c_memory.h"
#include "../../code/assets/anim_clip_guest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if __SIZEOF_POINTER__ > 4
#include "anim_clip_pack.h"

#define BASE 0x80010000u
#define NODE 0x80002000u

/* A small RDRAM stand in: the clip cache only asks the shim to map a guest range to host bytes. */
static uint8_t g_ram[0x400000];
void *n64c_guest_to_host(u32 guest, u32 bytes) {
    if (guest < 0x80000000u || (uint64_t)(guest - 0x80000000u) + bytes > sizeof g_ram) {
        return NULL;
    }
    return g_ram + (guest - 0x80000000u);
}
int n64c_memory_open(const N64cMemoryConfig *config) { (void)config; return 1; }
void n64c_memory_close(void) {}

int main(void) {
    static uint8_t pack[16384];
    static uint8_t other[16384];
    size_t size = build_pack(pack, sizeof pack, NATIVE_ANIM_ORDER_HOST);
    const N64cMemoryConfig config = {.rdram_bytes = 0x400000u, .rom_bytes = 0x2000u, .video_clock_hz = 48681812u};
    if (!n64c_memory_open(&config)) {
        puts("anim_clip_guest_stale: skipped, this build opens no guest memory");
        return 0;
    }
    uint8_t *host = n64c_guest_to_host(BASE, (uint32_t)size);
    CHECK(host != NULL);

    /* 1. another animation of the same size loaded into the same block under the same node: decoded again */
    memcpy(other, pack, size);
    for (size_t i = size / 3u; i < size; i++) { /* the channel data: every sample differs */
        other[i] = (uint8_t)(other[i] ^ 0x5Au);
    }
    memcpy(host, pack, size);
    uint32_t first = native_anim_clip_for_resource(NODE, BASE);
    CHECK(first != 0);
    CHECK(native_anim_clip_for_resource(NODE, BASE) == first); /* unchanged bytes: the clip stands */
    float before = native_anim_token_translation(first, 2, 5)[3];
    memcpy(host, other, size);
    /* the XOR may have made the pack undecodable (a refusal) or another clip: either way the old clip must not answer */
    uint32_t second = native_anim_clip_for_resource(NODE, BASE);
    CHECK(second != first);
    CHECK(native_anim_clip_resolve(first) == NULL);
    if (second != 0) {
        CHECK(native_anim_token_translation(second, 2, 5)[3] != before);
    }

    /* 2. a refusal does not stand once the block holds a valid pack: bytes that were not a pack, then the pack */
    native_anim_clip_drop_all();
    uint8_t *spot = n64c_guest_to_host(BASE + 0x8000u, (uint32_t)size);
    CHECK(spot != NULL);
    memcpy(spot, pack, size);
    spot[4u + 5u * 4u] = 0xFF; /* a section offset no longer in the table: the decoder refuses */
    spot[4u + 5u * 4u + 3u] = 0x7F;
    CHECK(native_anim_clip_for_resource(NODE + 16u, BASE + 0x8000u) == 0);
    CHECK(native_anim_clip_for_resource(NODE + 16u, BASE + 0x8000u) == 0); /* the same refused bytes: no second decode */
    memcpy(spot, pack, size);
    uint32_t healed = native_anim_clip_for_resource(NODE + 16u, BASE + 0x8000u);
    CHECK(healed != 0);
    CHECK(native_anim_clip_resolve(healed) != NULL);
    CHECK(native_anim_clip_count() == 1);

    native_anim_clip_drop_all();
    CHECK(native_anim_clip_count() == 0 && native_anim_live_blocks() == 0);
    n64c_memory_close();
    puts("anim_clip_guest_stale: ok");
    return 0;
}
#else
int main(void) {
    puts("anim_clip_guest_stale: skipped on a 32 bit host");
    return 0;
}
#endif
