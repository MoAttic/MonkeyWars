#ifndef PORT_GUEST_LAYOUT_H
#define PORT_GUEST_LAYOUT_H
/* The three macros a game header needs to state a record that guest code lays out with 32 bit pointers. A header can be
 * read by a build that does not take shim/boot/native.h first, so it takes these itself (native.h states the same text).
 *   GUEST_FIELD(type)    a record member that holds a pointer: the pointer, or its 32 bit word
 *   GUEST_PAD(size)      the padding that reaches a recorded offset: a pointer member 8 bytes wide leaves no room, so zero
 *   GUEST_LAYOUT(check)  a size or offset check that states the 32 bit layout, true where a pointer is not 32 bits */
#if __SIZEOF_POINTER__ > 4
#ifndef GUEST_FIELD
#define GUEST_FIELD(...) unsigned int
#define GUEST_PAD(size) ((long)(size) > 0 ? (long)(size) : 0)
#define GUEST_LAYOUT(check) (check)
#endif
#ifndef N64C_GUEST_PTR_TYPE_DEFINED
#define N64C_GUEST_PTR_TYPE_DEFINED
typedef struct N64cGuestPtr {
    unsigned int gword;
} N64cGuestPtr;
static inline unsigned int n64c_gp_word(N64cGuestPtr p) { return p.gword; }
#endif
#ifndef N64C_GUEST_PTR_DEFINED
#define N64C_GUEST_PTR_DEFINED
extern void *n64c_guest_pointer(unsigned int word);
extern unsigned int n64c_guest_word(const void *host);
extern void (*n64c_callback_resolve(unsigned int token))(void);
extern unsigned int n64c_callback_token(void (*function)(void));
extern unsigned int n64c_callback_register(void (*function)(void));
#ifndef GUEST_WORD
#define GUEST_WORD(type, host) ((type)__builtin_choose_expr(__builtin_classify_type(host) == 5, \
    (__UINTPTR_TYPE__)n64c_guest_word((const void *)(__UINTPTR_TYPE__)(host)), (__UINTPTR_TYPE__)(host)))
#endif
#ifndef GUEST_TOKEN
#define GUEST_TOKEN(type, function) ((type)n64c_callback_token((void (*)(void))(function)))
#endif
#define GUEST_PTR_FIELD(...) N64cGuestPtr
#define GUEST_GET(field, ...) ((__VA_ARGS__)n64c_guest_pointer((field).gword))
#define GUEST_SET(field, val) ((field).gword = GUEST_WORD(unsigned int, (val)))
#define GUEST_GET_WORD(field) ((field).gword)
#define GUEST_SET_WORD(field, word) ((field).gword = (unsigned int)(word))
#define GUEST_GET_CB(field, ...) ((__VA_ARGS__)n64c_callback_resolve((field).gword))
#define GUEST_SET_CB(field, fn) ((field).gword = n64c_callback_register((void (*)(void))(fn)))
#define GUEST_LOAD_AT(base, offset, ...) ((__VA_ARGS__)n64c_guest_pointer(*(unsigned int *)((char *)(base) + (offset))))
#define GUEST_STORE_AT(base, offset, val) (*(unsigned int *)((char *)(base) + (offset)) = GUEST_WORD(unsigned int, (val)))
#endif
#else
#ifndef GUEST_FIELD
#define GUEST_FIELD(...) __VA_ARGS__
#define GUEST_PAD(size) (size)
#define GUEST_LAYOUT(check) (check)
#endif
#ifndef N64C_GUEST_PTR_DEFINED
#define N64C_GUEST_PTR_DEFINED
#define GUEST_PTR_FIELD(...) __VA_ARGS__
#define GUEST_GET(field, ...) (field)
#define GUEST_SET(field, val) ((field) = (val))
#define GUEST_GET_WORD(field) ((unsigned int)(field))
#define GUEST_SET_WORD(field, word) ((field) = (void *)(word))
#define GUEST_GET_CB(field, ...) (field)
#define GUEST_SET_CB(field, fn) ((field) = (fn))
#define GUEST_LOAD_AT(base, offset, ...) (*(__VA_ARGS__ *)((char *)(base) + (offset)))
#define GUEST_STORE_AT(base, offset, val) (*(void **)((char *)(base) + (offset)) = (void *)(val))
#endif
#endif
/* The value of an absolute symbol: a byte count, an id or a ROM offset that the image linker script binds below the guest
 * addresses. It is the symbol address itself on both builds. GUEST_WORD of that address reads 0 on 64 bit, because the
 * address names no guest memory. */
#ifndef GUEST_SYMBOL_VALUE
#define GUEST_SYMBOL_VALUE(sym) ((unsigned int)(__UINTPTR_TYPE__)&(sym))
#endif
#endif
