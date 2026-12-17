/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Defs_IsAddressInStaticRanges and Defs_IsAddressInCodeRanges on 64 bit. The word 0x800CF244 is the animation kind of the
   fire state of the weapons. It lies in the static data, so the range check must say yes. The byte counts of the regions
   are absolute symbols and the check read a word at them, which gave 0 and made every range empty. */
#include <assert.h>
#include <stdio.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern int Defs_IsAddressInStaticRanges(u32 callback);
extern int Defs_IsAddressInCodeRanges(u32 callback);

N64cGuestPtr g_cinemaSequenceState;

/* The start symbols are guest addresses, so the real mapper answers their guest word. A byte count is a small absolute
   value that no mapping holds, so the real mapper answers 0 for it. */
u32 n64c_guest_word(const void *host) {
    const __UINTPTR_TYPE__ address = (__UINTPTR_TYPE__)host;
    if (host == &g_cinemaSequenceState) return 0x800E2830u;
    return address >= 0x80000000u ? (u32)address : 0u;
}

/* The 64 bit build holds no guest code: a code address is a callback token, and only the table's token resolves. */
static void entry(void) {}
void (*n64c_callback_resolve(u32 token))(void) { return token == 0xCB000001u ? entry : 0; }

int main(void) {
    assert(Defs_IsAddressInStaticRanges(0x800CF244u) && "the fire kind word is in the static data");
    assert(Defs_IsAddressInStaticRanges(0x800CF258u) && "the alternate fire kind word is in the static data");
    assert(Defs_IsAddressInStaticRanges(0x800CD390u) && "the first byte of the static data");
    assert(!Defs_IsAddressInStaticRanges(0x800CD38Fu) && "one before the static data");
    assert(Defs_IsAddressInStaticRanges(0x800C6AB0u + 0x655Bu) && "the last byte of the jump table");
    assert(Defs_IsAddressInStaticRanges(0x800E2830u + 0x3B6Du) && "the last byte of the cinema state");
    assert(!Defs_IsAddressInStaticRanges(0x80700000u) && "an address in no region");
    assert(Defs_IsAddressInCodeRanges(0xCB000001u) && "a registered callback token is a code address");
    assert(!Defs_IsAddressInCodeRanges(0xCB000002u) && "a token the table does not hold");
    assert(!Defs_IsAddressInCodeRanges(0x80000400u) && "a guest address is no code here");
    assert(!Defs_IsAddressInCodeRanges(0x80700000u) && "an address in no code region");
    puts("region range guest64: ok");
    return 0;
}
