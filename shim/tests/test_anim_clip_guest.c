/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Slice 2C, the guest side of the native animation clip: a pack placed in the checked RDRAM arena decodes once per cache
 * node, a node given another block decodes again, a dropped clip answers no old token, and a pack that leaves RDRAM or
 * is cut short fails closed. Runs on the 64 bit arena only. */
#include "../core/n64c_memory.h"
#include "../assets/anim_clip_guest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if __SIZEOF_POINTER__ > 4
#include "anim_clip_pack.h"

#define BASE 0x80010000u
#define NODE 0x80002000u

static uint8_t *place(uint32_t guest, const uint8_t *bytes, size_t size) {
    uint8_t *host = n64c_guest_to_host(guest, (uint32_t)size);
    CHECK(host != NULL);
    memcpy(host, bytes, size);
    return host;
}

int main(void) {
    static uint8_t pack[16384];
    size_t size = build_pack(pack, sizeof pack, N64C_ANIM_ORDER_HOST);
    const N64cMemoryConfig config = {.rdram_bytes = 0x400000u, .rom_bytes = 0x2000u, .video_clock_hz = 48681812u};
    if (!n64c_memory_open(&config)) {
        /* The shim library is built without the sanitizer flags of this test, so under ASan the library keeps the native
         * address windows (which a sanitized process cannot map) while the test would expect the arena. */
        puts("anim_clip_guest: skipped, this build opens no guest memory");
        return 0;
    }

    place(BASE, pack, size);
    uint32_t token = n64c_anim_clip_for_resource(NODE, BASE);
    CHECK(token != 0);
    const N64cAnimClip *clip = n64c_anim_clip_resolve(token);
    CHECK(clip != NULL && clip->jointCount == JOINTS && clip->frameCount == FRAMES);
    CHECK(n64c_anim_clip_count() == 1);
    /* the same node and block: the clip is decoded once */
    CHECK(n64c_anim_clip_for_resource(NODE, BASE) == token && n64c_anim_clip_resolve(token) == clip);
    CHECK(n64c_anim_live_blocks() == 6);
    /* the guest copy changing after the decode does not reach the native clip */
    uint8_t *host = n64c_guest_to_host(BASE, (uint32_t)size);
    memset(host + size - 16, 0xFF, 16);
    CHECK(n64c_anim_clip_resolve(token) == clip);

    /* a second node, and the node moved to another block (compaction): decoded again, the old token is dead */
    place(BASE + 0x8000u, pack, size);
    uint32_t other = n64c_anim_clip_for_resource(NODE + 16u, BASE + 0x8000u);
    CHECK(other != 0 && other != token && n64c_anim_clip_count() == 2);
    uint32_t moved = n64c_anim_clip_for_resource(NODE, BASE + 0x8000u);
    CHECK(moved != 0 && moved != token && n64c_anim_clip_resolve(token) == NULL && n64c_anim_clip_resolve(moved) != NULL);
    CHECK(n64c_anim_clip_count() == 2);

    /* release: forgotten, a token of the released node stops answering, and a node nobody knows is ignored */
    n64c_anim_clip_drop_node(NODE);
    CHECK(n64c_anim_clip_resolve(moved) == NULL && n64c_anim_clip_count() == 1);
    n64c_anim_clip_drop_node(NODE);
    n64c_anim_clip_drop_node(0x12345678u);
    n64c_anim_clip_drop_node(0);
    uint32_t again = n64c_anim_clip_for_resource(NODE, BASE + 0x8000u);
    CHECK(again != 0 && again != moved && n64c_anim_clip_resolve(moved) == NULL);

    /* tokens that never named a clip */
    CHECK(n64c_anim_clip_resolve(0) == NULL && n64c_anim_clip_resolve(0xFFFFFFFFu) == NULL && n64c_anim_clip_resolve(0x10000u) == NULL);

    /* packs the arena cannot give: outside RDRAM, unaligned, cut by the end of RDRAM, not a pack, corrupt */
    CHECK(n64c_anim_clip_for_resource(NODE + 32u, 0) == 0);
    CHECK(n64c_anim_clip_for_resource(NODE + 32u, 0x80400000u) == 0);
    CHECK(n64c_anim_clip_for_resource(NODE + 32u, BASE + 2u) == 0);
    CHECK(n64c_anim_clip_for_resource(NODE + 32u, 0x803FFFF8u) == 0);
    uint8_t *zero = n64c_guest_to_host(BASE + 0x10000u, 64u);
    CHECK(zero != NULL);
    memset(zero, 0, 64);
    CHECK(n64c_anim_clip_for_resource(NODE + 32u, BASE + 0x10000u) == 0);
    pack[4u + 5u * 4u] = 0xFF; /* a section offset no longer in the table */
    pack[4u + 5u * 4u + 3u] = 0x7F;
    place(BASE + 0x18000u, pack, size);
    CHECK(n64c_anim_clip_for_resource(NODE + 48u, BASE + 0x18000u) == 0);
    CHECK(n64c_anim_clip_for_resource(NODE + 48u, BASE + 0x18000u) == 0); /* the refusal stands, nothing leaks */
    CHECK(n64c_anim_clip_count() == 2);

    /* object info and the descriptor directory */
    uint16_t info[2] = {0, 0};
    CHECK(n64c_anim_object_info_for_resource(BASE + 0x8000u, info) && info[0] == 9 && info[1] == 0x3F80);
    CHECK(!n64c_anim_object_info_for_resource(0, info));
    CHECK(!n64c_anim_object_info_for_resource(BASE + 0x8000u, NULL));
    CHECK(!n64c_anim_object_info_for_resource(BASE + 0x10000u, info)); /* zeros: not a pack */

    /* the token accessors, against the clip the pack holds */
    int16_t translation = 0, rotation = 0;
    CHECK(n64c_anim_token_bone(again, 1, &translation, &rotation) && translation == 1 && rotation == -1);
    CHECK(!n64c_anim_token_bone(again, JOINTS, &translation, &rotation) && !n64c_anim_token_bone(0, 0, &translation, &rotation));
    CHECK(n64c_anim_token_initial_position(again, 3)[1] == 6.0f && n64c_anim_token_initial_rotation(again, 3)[0] == 32467);
    CHECK(n64c_anim_token_initial_position(again, JOINTS) == NULL && n64c_anim_token_initial_rotation(0, 0) == NULL);
    CHECK(n64c_anim_token_translation(again, 2, 5)[3] == sample(1, 2, 5, 3) && n64c_anim_token_translation(0, 0, 0) == NULL);
    CHECK(n64c_anim_token_rotation(again, 1, 2)[0] == sample(2, 1, 2, 0) && n64c_anim_token_rotation(again, 2, 0) == NULL);
    float blend = -1.0f;
    uint32_t frames[4] = {9, 9, 9, 9};
    CHECK(n64c_anim_token_frames(again, 2.5f, (int32_t)FRAMES, 0xFFFF, &blend, frames) && blend == 0.5f);
    CHECK(frames[0] == 2 && frames[1] == 3 && frames[2] == 2 && frames[3] == 3);
    CHECK(!n64c_anim_token_frames(0, 2.5f, 6, 0xFFFF, &blend, frames) && frames[0] == 2);

    uint32_t directory[6] = {3, 16, 24, 40, 200, 0};
    place(BASE + 0x30000u, (const uint8_t *)directory, sizeof directory);
    int32_t key = 0, length = 0;
    CHECK(n64c_anim_locate_section(BASE + 0x30000u, 1000, 1, &key, &length) && key == 1024 && length == 16);
    CHECK(n64c_anim_locate_section(BASE + 0x30000u, 1000, 0, &key, &length) && key == 1016 && length == 8);
    CHECK(!n64c_anim_locate_section(BASE + 0x30000u, 1000, 3, &key, &length));  /* past the count */
    CHECK(!n64c_anim_locate_section(BASE + 0x30000u, 1000, -1, &key, &length));
    CHECK(!n64c_anim_locate_section(BASE + 0x30000u, INT32_MAX, 2, &key, &length)); /* the key would wrap */
    CHECK(!n64c_anim_locate_section(0, 0, 0, &key, &length) && !n64c_anim_locate_section(BASE, 0, 0, NULL, &length));
    directory[3] = 8; /* section 1 ends before it begins */
    place(BASE + 0x30000u, (const uint8_t *)directory, sizeof directory);
    CHECK(!n64c_anim_locate_section(BASE + 0x30000u, 1000, 1, &key, &length));

    n64c_anim_clip_drop_all();
    CHECK(n64c_anim_clip_count() == 0 && n64c_anim_live_blocks() == 0);
    n64c_memory_close();
    puts("anim_clip_guest: ok");
    return 0;
}
#else
int main(void) {
    puts("anim_clip_guest: skipped on a 32 bit host");
    return 0;
}
#endif
