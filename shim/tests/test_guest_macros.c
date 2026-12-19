/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GUEST_* macros of shim/boot/native.h: where a pointer is 32 bits wide they are the plain casts and members the
 * original sources always had (so a 32-bit object does not change), and on a 64-bit host they are the checked conversions
 * of the RDRAM arena. */
#include "boot/native.h"
#include <stdint.h>
#undef NDEBUG
#include <assert.h>
#if __SIZEOF_POINTER__ > 4
#include "../core/n64c_memory.h"
extern int n64c_pi_open(const char *path);
#endif

static int cell;
static void target(void) {}

int main(void) {
#if __SIZEOF_POINTER__ > 4
    N64cMemoryConfig config = {0x400000, 0x1000, 48681812};
    unsigned char *ram;
    N64cCallbackEntry entry;
    int on_stack = 0;
    _Static_assert(sizeof(GUEST_FIELD(void *)) == 4, "a guest pointer member is one word");
    n64c_pi_open("/dev/zero");
    assert(n64c_memory_open(&config));
    ram = n64c_memory_ram(0, config.rdram_bytes);
    /* A host object in RDRAM and its word. */
    assert(GUEST_WORD(unsigned int, ram + 16) == N64C_GUEST_KSEG0 + 16);
    assert(GUEST_PTR(N64C_GUEST_KSEG0 + 16, unsigned char *) == ram + 16);
    assert(GUEST_PTR(GUEST_WORD(unsigned int, ram + 40), unsigned char *) == ram + 40);
    /* Outside RDRAM there is no word, and a word outside RDRAM is no pointer. */
    assert(GUEST_WORD(unsigned int, &on_stack) == 0);
    assert(GUEST_WORD(unsigned int, (void *)0) == 0);
    assert(GUEST_PTR(0, unsigned char *) == 0);
    assert(GUEST_PTR(0x12345678u, unsigned char *) == 0);
    /* An operand that is already the other kind passes through unchanged: macro bodies meet both. */
    assert(GUEST_WORD(unsigned int, 0x80000010u) == 0x80000010u);
    assert(GUEST_PTR(ram + 8, unsigned char *) == ram + 8);
    /* A native function is a callback token, never a host address. */
    entry.token = N64C_CALLBACK_TAG | 1u;
    entry.function = target;
    assert(n64c_callback_install(&entry, 1));
    assert(GUEST_TOKEN(unsigned int, target) == entry.token);
    assert(GUEST_CALLBACK(entry.token, void (*)(void)) == target);
    assert(GUEST_CALLBACK(0x80000000u, void (*)(void)) == 0);
    /* A view whose pointer member is 8 bytes has no room to pad, so the padding is zero. */
    assert(GUEST_PAD(0x8 - 0x4 - sizeof(char *)) == 0);
    assert(GUEST_PAD(0x10 - 0x4 - sizeof(char *)) == 0x10 - 0x4 - 8);
    assert(GUEST_LAYOUT(0) == 0 && GUEST_LAYOUT(1) == 1);
    /* N64cGuestPtr fields are 4 bytes wide and convert through the RDRAM arena and callback table. */
    {
        struct {
            GUEST_PTR_FIELD(unsigned char *) ptr;
            GUEST_PTR_FIELD(void (*)(void)) cb;
        } rec;
        _Static_assert(sizeof(rec) == 8, "two N64cGuestPtr fields occupy 8 bytes");
        _Static_assert(sizeof(rec.ptr) == 4 && _Alignof(__typeof__(rec.ptr)) == 4, "N64cGuestPtr is 4-byte aligned 4-byte word");
        GUEST_SET(rec.ptr, ram + 64);
        assert(GUEST_GET_WORD(rec.ptr) == N64C_GUEST_KSEG0 + 64);
        assert(GUEST_GET(rec.ptr, unsigned char *) == ram + 64);
        GUEST_SET_WORD(rec.ptr, N64C_GUEST_KSEG0 + 96);
        assert(GUEST_GET(rec.ptr, unsigned char *) == ram + 96);
        GUEST_SET_WORD(rec.ptr, 0);
        assert(GUEST_GET(rec.ptr, unsigned char *) == 0);
        GUEST_SET_CB(rec.cb, target);
        assert(GUEST_GET_WORD(rec.cb) == entry.token);
        assert(GUEST_GET_CB(rec.cb, void (*)(void)) == target);
        GUEST_STORE_AT(ram + 128, 4, ram + 256);
        assert(GUEST_LOAD_AT(ram + 128, 4, unsigned char *) == ram + 256);
    }
    /* A host array outside RDRAM has no word, so GUEST_SET of it stores 0 and a text widget falls back to its ROM string
     * (the PRESS ANY BUTTON prompt read PRESS START). A pin token is the word that reads back as the array. */
    {
        static unsigned char prompt_text[] = "PRESS ANY BUTTON";
        struct { GUEST_PTR_FIELD(unsigned char *) text; } widget;
        GUEST_SET(widget.text, prompt_text);
        assert(GUEST_GET_WORD(widget.text) == 0);
        assert(GUEST_GET(widget.text, unsigned char *) == 0);
        GUEST_SET_WORD(widget.text, n64c_guest_pin(prompt_text));
        assert(GUEST_GET_WORD(widget.text) != 0);
        assert(GUEST_GET(widget.text, unsigned char *) == prompt_text);
        GUEST_SET_WORD(widget.text, n64c_guest_pin(prompt_text));
        assert(GUEST_GET(widget.text, unsigned char *) == prompt_text);
    }
    n64c_memory_close();
#else
    uintptr_t at = (uintptr_t)&cell;
    _Static_assert(sizeof(GUEST_FIELD(void *)) == sizeof(void *), "a 32-bit pointer member stays the pointer");
    assert(GUEST_WORD(unsigned int, &cell) == (unsigned int)at);
    assert(GUEST_PTR((unsigned int)at, int *) == &cell);
    assert(GUEST_WORD(unsigned int, 0x80000010u) == 0x80000010u);
    assert(GUEST_TOKEN(unsigned int, target) == (unsigned int)(uintptr_t)target);
    assert(GUEST_CALLBACK((unsigned int)(uintptr_t)target, void (*)(void)) == target);
    assert(GUEST_PAD(0x8 - 0x4 - sizeof(char *)) == 0);
    assert(GUEST_LAYOUT(0) == 0 && GUEST_LAYOUT(1) == 1);
#endif
    (void)cell;
    return 0;
}
