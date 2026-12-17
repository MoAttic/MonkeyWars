/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A weapon state entry (the fire states) holds an animation kind in the static data, not a function token. The token resolver
   answers NULL for it. Actor_UpdateActorStateAnimation must still pick the animation from that word, or the state plays no
   animation and the shot never spends ammo. The resolver, the address ranges and the animation picks are
   faked here, the state update is the game's own object. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

enum { FIRE_KIND_WORD = 0x800CF244u, STATIC_START = 0x800CD390u, STATIC_BYTES = 0xF641u, VARIANT_RESULT = 7, PICKED_KIND = 9, NATIVE_TOKEN = 0xCB00001Cu, NATIVE_KIND = 11 };

extern void Actor_UpdateActorStateAnimation(Source110 *src, Dest *dst);

f32 g_frameElapsedTime = 1.0f;
double g_actorAnimationUnsignedConversionBias = 4294967296.0;

static char kind_target;
static const void *guest_table[16];
static unsigned guest_table_count;
static unsigned chosen_kind_word, variant_word, requested_index;
static int requests;

static int native_calls;
static void *native_state_function(Source110 *src, Dest *dst) {
    (void)src; (void)dst;
    ++native_calls;
    return (void *)(__UINTPTR_TYPE__)NATIVE_KIND;
}

void (*n64c_callback_resolve(unsigned int token))(void) {
    /* a function token resolves, an animation kind word does not */
    if (token == NATIVE_TOKEN) return (void (*)(void))native_state_function;
    return 0;
}
void *n64c_guest_pointer(u32 word) {
    unsigned idx;
    if (word == FIRE_KIND_WORD) return &kind_target;
    if (word < 0x80010000u || (word & 3u)) return NULL;
    idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host) {
    unsigned i;
    if (!host) return 0u;
    if (host == &kind_target) return FIRE_KIND_WORD;
    for (i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
s32 Defs_IsAddressInCodeRanges(u32 address) { (void)address; return 0; }
s32 Defs_IsAddressInStaticRanges(u32 address) { return address >= STATIC_START && address < STATIC_START + STATIC_BYTES; }
s16 Gobjinst_ChooseAvailableAnimationKind(void *actor, s16 *kind, s32 previous) {
    (void)actor; (void)previous;
    chosen_kind_word = n64c_guest_word(kind);
    return (s16)PICKED_KIND;
}
s32 Gobjinst_ChooseAnimationVariant(void *actor, s32 kind, s32 previous) {
    (void)actor; (void)previous;
    variant_word = (unsigned)kind;
    return VARIANT_RESULT;
}
s32 Gobjinst_RequestAnimationIndex(void *actor, s32 index, s32 allow) {
    (void)actor; (void)allow;
    requested_index = (unsigned)index;
    ++requests;
    return 1;
}
void Barrel_StopActorLoopingSound(void *actor, void *state) { (void)actor; (void)state; }
Shared_World g_world;

int main(void) {
    static Source110 src;
    static Dest dst;
    static StateEntry entry;

    memset(&src, 0, sizeof src);
    memset(&dst, 0, sizeof dst);
    memset(&entry, 0, sizeof entry);
    entry.id = 4;
    entry.scale = -1.0f;
    GUEST_SET_WORD(entry.callback, FIRE_KIND_WORD);
    GUEST_SET(dst.entry, &entry);
    dst.state = 4;
    dst.old_state = 2;
    dst.state_result = -1;
    dst.result = -1;

    Actor_UpdateActorStateAnimation(&src, &dst);

    assert(chosen_kind_word == FIRE_KIND_WORD && "the static kind word reaches the animation pick");
    assert(variant_word == PICKED_KIND && "the variant pick gets the kind the list answered, not a mapped word");
    assert(dst.result == PICKED_KIND && "the state keeps the picked kind");
    assert(dst.state_result == VARIANT_RESULT && "the state holds the picked animation");
    assert(requested_index == VARIANT_RESULT && requests == 1 && "the animation is requested");

    /* a word outside the static data and the code is the kind itself, as the 32 bit build reads it: the barrel states of the
       placed actors hold 0x52d0, and the state keeps that kind and the animation the variant pick gives it (lockstep gate) */
    chosen_kind_word = variant_word = 0;
    requests = 0;
    memset(&dst, 0, sizeof dst);
    GUEST_SET_WORD(entry.callback, 0x52D0u);
    GUEST_SET(dst.entry, &entry);
    dst.state = 4;
    dst.old_state = 2;
    dst.state_result = -1;
    dst.result = -1;
    Actor_UpdateActorStateAnimation(&src, &dst);
    assert(chosen_kind_word == 0 && "a raw kind is no static list");
    assert(variant_word == 0x52D0u && "the variant pick gets the raw kind");
    assert(dst.result == 0x52D0 && dst.state_result == VARIANT_RESULT && "the state keeps the raw kind and its animation");

    /* a token the resolver answers names native text, outside every guest code range: the state calls the function and keeps
       what it returns as the kind, as the 32 bit build does (lockstep gate, the barrel states at frame 6128) */
    chosen_kind_word = variant_word = 0;
    requests = 0;
    memset(&dst, 0, sizeof dst);
    GUEST_SET_WORD(entry.callback, NATIVE_TOKEN);
    GUEST_SET(dst.entry, &entry);
    dst.state = 4;
    dst.old_state = 2;
    dst.state_result = -1;
    dst.result = -1;
    Actor_UpdateActorStateAnimation(&src, &dst);
    assert(native_calls == 1 && "the native state function ran");
    assert(variant_word == NATIVE_KIND && "the variant pick gets the kind the function returned, not the token");
    assert(dst.result == NATIVE_KIND && "the state keeps that kind");

    /* a zero word is no kind: the state keeps no animation */
    chosen_kind_word = variant_word = 0;
    memset(&dst, 0, sizeof dst);
    GUEST_SET_WORD(entry.callback, 0u);
    GUEST_SET(dst.entry, &entry);
    dst.state = 4;
    dst.old_state = 2;
    dst.state_result = -1;
    dst.result = -1;
    Actor_UpdateActorStateAnimation(&src, &dst);
    assert(chosen_kind_word == 0 && variant_word == 0 && dst.state_result == -1);

    puts("state animation kind guest64: ok");
    return 0;
}
