/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_DECOMP_NATIVE_H
#define N64C_DECOMP_NATIVE_H
/* Compiler boundary only. Game bodies remain in the fetched source tree.
 * Mark only macros selected by the real version/NON_MATCHING preprocessor.
 * A separate translation unit supplies each non-returning missing function,
 * avoiding conflicts with the game's own declarations and return types. */
#define INCLUDE_ASM_H
#define INCLUDE_ASM(segment, name) extern void n64c_missing_marker_##name(void)
#define INCLUDE_DATA(segment, name) extern char n64c_data_marker_##name
#define INCLUDE_RODATA(segment, name) extern char n64c_data_marker_##name
#define INCLUDE_BSS(segment, name, size) extern char n64c_data_marker_##name
/* Variadic values always follow the native compiler ABI, including targets
 * whose va_list is a record rather than a byte pointer. */
#include <stdarg.h>
#if defined(__clang__)
/* Translated N64 decomp C89 units rely on struct-offset indexing, sign-mixed char pointers, and cast expression statements. */
#pragma clang diagnostic ignored "-Wunused-value"
#pragma clang diagnostic ignored "-Warray-bounds"
#pragma clang diagnostic ignored "-Wpointer-sign"
#pragma clang diagnostic ignored "-Wstring-plus-int"
#pragma clang diagnostic ignored "-Wshift-negative-value"
#pragma clang diagnostic ignored "-Wtautological-compare"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
/* A game record keeps a pointer as a 32 bit guest word. Where a pointer is 32 bits wide the word is the pointer, and
 * every macro below is the plain cast or member the source always had, so a 32 bit object does not change. On a 64 bit
 * host the casts are the checked conversions of shim/n64c_memory.h: a word outside RDRAM gives NULL, a host object
 * outside RDRAM gives the null word 0, and a word that names native text is a callback token, never a host address.
 *   GUEST_WORD(type, host)      a host pointer as a guest word of an integer type
 *   GUEST_PTR(word, type)       a guest word as a host pointer of a pointer type
 *   GUEST_CALLBACK(word, type)  a callback token as a host function pointer
 *   GUEST_TOKEN(type, function) a native function as a callback token
 *   GUEST_FIELD(type)           a record member that holds a pointer: the pointer, or its 32 bit word
 *   GUEST_PAD(size)             the padding that reaches a recorded offset
 *   GUEST_LAYOUT(check)         a size or offset check that states the 32 bit layout */
#ifndef N64C_GUEST_PTR_TYPE_DEFINED
#define N64C_GUEST_PTR_TYPE_DEFINED
typedef
#if __SIZEOF_POINTER__ > 4
    struct { unsigned int gword; }
#else
    void *
#endif
    N64cGuestPtr;
#if __SIZEOF_POINTER__ > 4
static inline unsigned int n64c_gp_word(N64cGuestPtr p) { return p.gword; }
#endif
#endif
#if __SIZEOF_POINTER__ > 4
extern void *guest_pointer(unsigned int word);
extern unsigned int n64c_guest_word(const void *host);
extern unsigned int guest_pin(void *host);
extern void n64c_guest_unpin(unsigned int token);
extern void (*n64c_callback_resolve(unsigned int token))(void);
extern unsigned int n64c_callback_token(void (*function)(void));
extern unsigned int n64c_callback_register(void (*function)(void));
static inline void *n64c_guest_postinc(N64cGuestPtr *p, long byte_delta) {
    void *old = guest_pointer(p->gword);
    p->gword = n64c_guest_word((char *)old + byte_delta);
    return old;
}
static inline void *native_guest_preinc(N64cGuestPtr *p, long byte_delta) {
    void *next = (char *)guest_pointer(p->gword) + byte_delta;
    p->gword = n64c_guest_word(next);
    return next;
}
static inline void *n64c_guest_set_ret(N64cGuestPtr *p, void *val) {
    p->gword = n64c_guest_word(val);
    return val;
}
/* A macro body can meet an operand of either kind, so the arm not taken is built without a width diagnostic. */
#define GUEST_WORD(type, host) ((type)__builtin_choose_expr(__builtin_classify_type(host) == 5, \
    (__UINTPTR_TYPE__)n64c_guest_word((const void *)(__UINTPTR_TYPE__)(host)), (__UINTPTR_TYPE__)(host)))
#define GUEST_PTR(word, ...) ((__VA_ARGS__)__builtin_choose_expr(__builtin_classify_type(word) == 5, \
    (__UINTPTR_TYPE__)(word), (__UINTPTR_TYPE__)guest_pointer((unsigned int)(__UINTPTR_TYPE__)(word))))
#define GUEST_CALLBACK(word, ...) ((__VA_ARGS__)n64c_callback_resolve((unsigned int)(__UINTPTR_TYPE__)(word)))
#define GUEST_TOKEN(type, function) ((type)n64c_callback_token((void (*)(void))(function)))
/* A view pads each member up to its recorded offset. A pointer member that is 8 bytes wide leaves no room for that, so
 * the padding is zero and the view keeps its members in order. The game headers state these three themselves
 * (code/game/include/PORT/GUEST_LAYOUT.H) for a build that does not take this file first. */
#define GUEST_WORD_DL(type, host) GUEST_WORD(type, host)
#ifndef GUEST_FIELD
#define GUEST_FIELD(...) unsigned int
#define GUEST_PAD(size) ((long)(size) > 0 ? (long)(size) : 0)
#define GUEST_LAYOUT(check) (check)
#endif
#ifndef N64C_GUEST_PTR_DEFINED
#define N64C_GUEST_PTR_DEFINED
#define GUEST_PTR_FIELD(...) N64cGuestPtr
#define GUEST_GET(field, ...) ((__VA_ARGS__)guest_pointer((field).gword))
#define GUEST_SET(field, val) ((field).gword = GUEST_WORD(unsigned int, (val)))
#define GUEST_GET_WORD(field) ((field).gword)
#define GUEST_SET_WORD(field, word) ((field).gword = (unsigned int)(word))
#define GUEST_GET_CB(field, ...) ((__VA_ARGS__)n64c_callback_resolve((field).gword))
#define GUEST_SET_CB(field, fn) ((field).gword = n64c_callback_register((void (*)(void))(fn)))
#define GUEST_LOAD_AT(base, offset, ...) ((__VA_ARGS__)guest_pointer(*(unsigned int *)((char *)(base) + (offset))))
#define GUEST_STORE_AT(base, offset, val) (*(unsigned int *)((char *)(base) + (offset)) = GUEST_WORD(unsigned int, (val)))
#endif
#ifndef NATIVE_NO_GUEST_OS_REMAP
#define osCreateMesgQueue n64c_guest_osCreateMesgQueue
#define osRecvMesg n64c_guest_osRecvMesg
#endif
#ifdef _WIN32
#define N64C_ASM_DATA_BEGIN(sym, align, size) \
    ".section .data." #sym ",\"dw\"\n" \
    ".balign " #align "\n" \
    ".globl " #sym "\n" \
    #sym ":\n"
#define N64C_ASM_DATA_END ".text\n"
#else
#define N64C_ASM_DATA_BEGIN(sym, align, size) \
    ".pushsection .data." #sym ",\"aw\",@progbits\n" \
    ".balign " #align "\n" \
    ".globl " #sym "\n" \
    ".type " #sym ",@object\n" \
    ".size " #sym "," #size "\n" \
    #sym ":\n"
#define N64C_ASM_DATA_END ".popsection\n"
#endif
#else
#define GUEST_WORD(type, host) ((type)(host))
#define GUEST_PTR(word, ...) ((__VA_ARGS__)(word))
#define GUEST_CALLBACK(word, ...) ((__VA_ARGS__)(word))
#define GUEST_TOKEN(type, function) ((type)(function))
/* A display list builder of gbi.h: the expansion is the very text the macro had, so the preprocessed unit does not move. */
#define GUEST_WORD_DL(type, host) (type)(host)
#ifndef GUEST_FIELD
#define GUEST_FIELD(...) __VA_ARGS__
#define GUEST_PAD(size) (size)
#define GUEST_LAYOUT(check) (check)
#endif
#ifndef N64C_GUEST_PTR_DEFINED
#define N64C_GUEST_PTR_DEFINED
#define GUEST_PTR_FIELD(...) __VA_ARGS__
#define GUEST_GET(field, ...) ((__VA_ARGS__)(field))
#define GUEST_SET(field, val) ((field) = (val))
#define GUEST_GET_WORD(field) ((unsigned int)(field))
#define GUEST_SET_WORD(field, word) ((field) = (void *)(word))
#define GUEST_GET_CB(field, ...) (field)
#define GUEST_SET_CB(field, fn) ((field) = (fn))
#define GUEST_LOAD_AT(base, offset, ...) (*(__VA_ARGS__ *)((char *)(base) + (offset)))
#define GUEST_STORE_AT(base, offset, val) (*(void **)((char *)(base) + (offset)) = (void *)(val))
#endif
#endif
#endif
