/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Boot hit census: the -finstrument-functions entry hook of the original units. */
#define _GNU_SOURCE
#include "../../code/debug/native_debug_switches.h"
#include "trace.h"
#include "reach.h"
#include <elf.h>
#include <errno.h>
#include <link.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NOINST __attribute__((no_instrument_function))
/* The entry hook reads the instrumented caller's saved registers straight off the stack, below any object's frame:
 * AddressSanitizer would report those reads as stack-buffer-overflow, so the hook path is not sanitized. */
#define RAWSTACK __attribute__((no_sanitize_address))
typedef struct {
    void *fn;        /* NULL marks a free slot */
    unsigned index;  /* entry index + 1; 0 for a function outside the trace (N64C_CALLS records it too) */
    uintptr_t end;   /* end of the standalone function, for real call-frame sampling */
    unsigned unframed;
    unsigned calls;  /* every call of the function so far, framed or not: the call index i of the call recorder */
    const char *name;
} Slot;
static Slot *slots;
static unsigned slot_mask, slot_used;
static const Slot *copy_slot;
typedef struct {
    void *fn;
    unsigned index;
    unsigned entered;
} ShimSlot;
static ShimSlot *shim_slots;
static unsigned shim_mask;
static unsigned char *resolved; /* per entry: 1 once a body was found */
static const char **found;      /* per entry: the name that resolved */
static unsigned char *hit;
static unsigned hits, eligible, shim_bound, unresolved, expected_noted, last_order;
static const char *last_name;
static volatile int armed;
static int summarised;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static const char *events[8];
static unsigned event_count;
static __thread NativeTraceStack *own;   /* this thread's live instrumented frames */
static __thread int own_overflowed;    /* this thread's frames passed NATIVE_TRACE_DEPTH: its overflow row is written */
static NativeTraceStack *stacks, *last_stack;
/* The running image's own symbol table (.symtab of /proc/self/exe): a name -> address lookup that needs no
 * dynamic exports, so --gc-sections keeps working. Functions the link dropped are simply absent. */
static const unsigned char *image;
static size_t image_size;
static const ElfW(Sym) *syms;
static unsigned sym_count;
static const char *strings;
NOINST static void symbols_open(void)
{
    int fd = open("/proc/self/exe", O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) || st.st_size < (off_t)sizeof(ElfW(Ehdr)))
        return;
    image = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (image == MAP_FAILED) {
        image = NULL;
        return;
    }
    image_size = (size_t)st.st_size;
    const ElfW(Ehdr) *eh = (const ElfW(Ehdr) *)image;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) || eh->e_ident[EI_CLASS] != (sizeof(void *) == 4 ? ELFCLASS32 : ELFCLASS64) ||
        eh->e_shoff + (size_t)eh->e_shnum * sizeof(ElfW(Shdr)) > image_size)
        return;
    const ElfW(Shdr) *sh = (const ElfW(Shdr) *)(image + eh->e_shoff);
    for (unsigned i = 0; i < eh->e_shnum; i++) {
        if (sh[i].sh_type != SHT_SYMTAB || sh[i].sh_link >= eh->e_shnum)
            continue;
        const ElfW(Shdr) *str = &sh[sh[i].sh_link];
        if (sh[i].sh_offset + sh[i].sh_size > image_size || str->sh_offset + str->sh_size > image_size)
            return;
        syms = (const ElfW(Sym) *)(image + sh[i].sh_offset);
        sym_count = sh[i].sh_size / sizeof(ElfW(Sym));
        strings = (const char *)(image + str->sh_offset);
        return;
    }
}
NOINST static void *symbol_address(const char *name, uintptr_t *end)
{
    for (unsigned i = 0; i < sym_count; i++)
        if (ELF32_ST_TYPE(syms[i].st_info) == STT_FUNC && syms[i].st_value && strings[syms[i].st_name] == name[0] &&
            !strcmp(strings + syms[i].st_name, name)) {
            *end = syms[i].st_value + syms[i].st_size;
            return (void *)(uintptr_t)syms[i].st_value;
        }
    return NULL;
}
NOINST static unsigned slot_of(const void *fn)
{
    return ((unsigned)(uintptr_t)fn * 2654435761u) >> 7;
}
/* The census slot of fn: its own, or the free one it takes. */
NOINST static Slot *slot_find(const void *fn)
{
    unsigned s = slot_of(fn) & slot_mask;
    while (slots[s].fn && slots[s].fn != fn)
        s = (s + 1) & slot_mask;
    return &slots[s];
}
NOINST static const char *entry_name(unsigned i)
{
    return found[i] ? found[i] : native_trace_entries[i].names[0];
}
/* The first entry no body has reached yet; entries with no instrumented body cannot be reached. */
NOINST static int expected_entry(void)
{
    for (unsigned i = 0; i < native_trace_count; i++)
        if (resolved[i] && !hit[i])
            return (int)i;
    return -1;
}

/* Per-call capture (N64C_CALLS=DIR, diagnostic flavour): records call/ret lines for the first NATIVE_CALLS_FIRST
 * (default 16) calls and power-of-two ordinals that each caller makes of each original function in DIR/calls.jsonl,
 * plus every call in NATIVE_CALLS_POLLS=FROM-TO. Each call records 8 argument words from the frame and, through an
 * i386 return trampoline, eax/edx/st(0) and return-time memory windows. */
#if defined(__i386__)
extern void *n64c_memory_ram(unsigned physical, unsigned bytes) __attribute__((weak));
#endif
enum { CA_SLOTS = 1 << 20, CA_PROBES = 64, CA_FIRST = 16, CA_SHADOW = 256 };
typedef struct {
    uint64_t key;  /* caller address << 32 | thread number << 24 | callee entry + 1; 0 = free */
    unsigned n;    /* calls from that caller to that callee on that thread so far */
    unsigned told; /* n at the last `tot` line */
} CaSlot;
static CaSlot *ca_table;
/* The slots taken so far (index + 1, 0 while its taker has not published it yet): the per-poll totals walk these, not
 * the whole table. */
static unsigned *ca_used;
static unsigned ca_used_count;
static int ca_on, ca_log = -1;
/* A small number per guest thread for the pair key (the line's thr stays the tid): 1..255, 0 past that. */
static unsigned ca_threads;
static __thread unsigned ca_thread;
static unsigned ca_limit = CA_FIRST; /* calls of one pair recorded before power-of-two thinning (NATIVE_CALLS_FIRST) */
static long reach_poll;
static pthread_mutex_t ca_lock = PTHREAD_MUTEX_INITIALIZER;
static long ca_window_from = 1, ca_window_to = 0; /* NATIVE_CALLS_POLLS: every call in these polls is kept */
#if defined(__i386__)
typedef struct {
    unsigned long frame, ret;
    const Slot *slot;
    unsigned call;
    unsigned ordinal;     /* calls.jsonl's key of the call (fn, caller, o), repeated on its ret line */
    const char *caller;
    unsigned long arg[8]; /* the call's argument words as entered (cdecl area), for the return-time memory windows */
} CaReturn;
static __thread CaReturn ca_shadow[CA_SHADOW];
static __thread unsigned ca_depth;
#endif
NOINST static long trace_tid(void)
{
    return (long)syscall(SYS_gettid);
}
/* The trace order of a slot's function: 0 for one outside the trace. */
NOINST static unsigned slot_order(const Slot *slot)
{
    return slot->index ? native_trace_entries[slot->index - 1].order : 0;
}
NOINST static int ca_write(int fd, const void *data, size_t size)
{
    const char *p = data;
    while (size) {
        const ssize_t n = write(fd, p, size);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (!n)
                errno = EIO;
            return -1;
        }
        p += n;
        size -= (size_t)n;
    }
    return 0;
}
/* The ordinal of a call among its (thread, caller, callee) pair's calls, and the pair's slot in *pair (UINT_MAX when
 * the table is full around the key). Keyed per thread, so a function two threads call keeps one sequence per thread. */
NOINST static unsigned ca_ordinal(const void *caller, unsigned callee, unsigned *pair)
{
    if (!ca_thread) {
        const unsigned n = __atomic_add_fetch(&ca_threads, 1, __ATOMIC_RELAXED);
        ca_thread = n < 256 ? n : 255;
    }
    const uint64_t key = ((uint64_t)(uintptr_t)caller << 32) | ((uint64_t)ca_thread << 24) | ((callee + 1) & 0xFFFFFFu);
    unsigned s = (unsigned)((key * 0x9E3779B97F4A7C15ull) >> 40) & (CA_SLOTS - 1);
    for (unsigned probe = 0; probe < CA_PROBES; probe++, s = (s + 1) & (CA_SLOTS - 1)) {
        uint64_t seen = __atomic_load_n(&ca_table[s].key, __ATOMIC_RELAXED);
        if (!seen && __atomic_compare_exchange_n(&ca_table[s].key, &seen, key, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
            seen = key;
            const unsigned k = __atomic_fetch_add(&ca_used_count, 1, __ATOMIC_RELAXED);
            if (k < CA_SLOTS)
                __atomic_store_n(&ca_used[k], s + 1, __ATOMIC_RELEASE);
        }
        if (seen == key) {
            *pair = s;
            return __atomic_fetch_add(&ca_table[s].n, 1, __ATOMIC_RELAXED);
        }
    }
    *pair = UINT_MAX;
    return UINT_MAX; /* table full around this key: the ordinal is unknown */
}
/* The per-poll totals (one `tot` line per poll, before the poll's own records): every pair whose count moved since the
 * previous line, as [pair id, calls so far]. Ids are the `pair` lines' (each written at its pair's first call). The
 * label is the poll whose event takes the snapshot: the calls counted are those made before it, as the oracle's. */
NOINST static void ca_totals(long poll)
{
    if (!ca_on)
        return;
    static char *line;
    static size_t cap;
    size_t n = 0;
    const unsigned used = __atomic_load_n(&ca_used_count, __ATOMIC_RELAXED);
    for (unsigned k = 0; k < used && k < CA_SLOTS; k++) {
        const unsigned s1 = __atomic_load_n(&ca_used[k], __ATOMIC_ACQUIRE);
        if (!s1)
            continue;
        CaSlot *c = &ca_table[s1 - 1];
        const unsigned now = __atomic_load_n(&c->n, __ATOMIC_RELAXED);
        if (now == c->told)
            continue;
        c->told = now;
        if (cap - n < 32) {
            char *grown = realloc(line, cap ? cap * 2 : 1 << 16);
            if (!grown)
                return;
            line = grown;
            cap = cap ? cap * 2 : 1 << 16;
        }
        n += (size_t)snprintf(line + n, cap - n, "%s[%u,%u]", n ? "," : "", s1 - 1, now);
    }
    if (!n)
        return;
    char head[64];
    const int nh = snprintf(head, sizeof head, "{\"k\":\"tot\",\"poll\":%ld,\"d\":[", poll);
    pthread_mutex_lock(&ca_lock);
    ca_write(ca_log, head, (size_t)nh);
    ca_write(ca_log, line, n);
    ca_write(ca_log, "]}\n", 3);
    pthread_mutex_unlock(&ca_lock);
}
/* Memory a call leaves its results in (the port half of the original's `m`): at the return of a recorded call, every
 * argument word that points into RDRAM or the executable's own segments names a CA_WINDOW-word window, read as the
 * 32-bit values the original's code would see. A word of the window that is itself such a pointer reads `pppppppp`
 * (native addresses are not the original's; whether it is a pointer is what both sides agree on). Stack out-parameters
 * are not read: their neighbours are the port's own frame layout. dl_iterate_phdr names the readable segments once. */
enum { CA_WINDOW = 16, CA_SEGMENTS = 12 };
#if defined(__i386__)
static unsigned long ca_seg_lo[CA_SEGMENTS], ca_seg_hi[CA_SEGMENTS], ca_ram_lo, ca_ram_hi;
static unsigned ca_segments;
NOINST static int ca_collect(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size;
    (void)data;
    for (unsigned k = 0; k < info->dlpi_phnum && ca_segments < CA_SEGMENTS; k++)
        if (info->dlpi_phdr[k].p_type == PT_LOAD && (info->dlpi_phdr[k].p_flags & PF_R)) {
            ca_seg_lo[ca_segments] = info->dlpi_addr + info->dlpi_phdr[k].p_vaddr;
            ca_seg_hi[ca_segments++] = info->dlpi_addr + info->dlpi_phdr[k].p_vaddr + info->dlpi_phdr[k].p_memsz;
        }
    return 1; /* the first object is the executable */
}
NOINST static int ca_points_in(unsigned long p, unsigned long bytes)
{
    if (ca_ram_lo && p >= ca_ram_lo && p < ca_ram_hi && ca_ram_hi - p >= bytes) /* no p + bytes: it wraps at 4 GiB on i386 */
        return 1;
    for (unsigned k = 0; k < ca_segments; k++)
        if (p >= ca_seg_lo[k] && p < ca_seg_hi[k] && ca_seg_hi[k] - p >= bytes)
            return 1;
    return 0;
}
NOINST static int ca_windows(char *out, size_t cap, const unsigned long *args)
{
    int n = snprintf(out, cap, "\"m\":{");
    const char *sep = "";
    for (int k = 0; k < 8; k++) {
        const unsigned long p = args[k];
        if ((p & 3) || p < 0x1000 || !ca_points_in(p, CA_WINDOW * 4))
            continue;
        n += snprintf(out + n, cap - (size_t)n, "%s\"%d\":\"", sep, k);
        sep = ",";
        for (int j = 0; j < CA_WINDOW; j++) {
            const unsigned long w = ((const volatile uint32_t *)p)[j];
            if (w >= 0x1000 && ca_points_in(w, 1))
                n += snprintf(out + n, cap - (size_t)n, "pppppppp");
            else
                n += snprintf(out + n, cap - (size_t)n, "%08lx", w);
        }
        n += snprintf(out + n, cap - (size_t)n, "\"");
    }
    return n + snprintf(out + n, cap - (size_t)n, "}");
}
#endif
/* The calls of one (caller, function) pair a recorded run keeps: the first `first`, then every power of two (a ring that
 * both sides keep at the same ordinals, so the later calls of a long movie are aligned too). */
NOINST static int ca_keeps(unsigned ordinal, unsigned first)
{
    return ordinal < first || (ordinal & (ordinal - 1)) == 0;
}
NOINST static void ca_init(void)
{
    const char *dir = n64c_debug_env(NativeDebugCalls), *first = n64c_debug_env(NativeDebugCallsFirst);
    if (!dir || !*dir)
        return;
    char path[4096];
    mkdir(dir, 0777);
    snprintf(path, sizeof path, "%s/calls.jsonl", dir);
    ca_log = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0666);
    ca_table = calloc(CA_SLOTS, sizeof *ca_table);
    ca_used = calloc(CA_SLOTS, sizeof *ca_used);
    if (ca_log < 0 || !ca_table || !ca_used) {
        fprintf(stderr, "boot-calls: off (cannot write its files)\n");
        if (ca_log >= 0)
            close(ca_log);
        ca_log = -1;
        free(ca_table);
        free(ca_used);
        ca_table = NULL;
        ca_used = NULL;
        return;
    }
    ca_limit = first && *first ? (unsigned)strtoul(first, NULL, 10) : CA_FIRST;
    const char *window = n64c_debug_env(NativeDebugCallsPolls);
    if (window && *window) {
        char *end;
        ca_window_from = strtol(window, &end, 10);
        ca_window_to = *end == '-' ? strtol(end + 1, NULL, 10) : ca_window_from;
    }
#if defined(__i386__)
    dl_iterate_phdr(ca_collect, NULL);
    for (unsigned b = 0x800000u; b >= 0x400000u && !ca_ram_lo && n64c_memory_ram; b >>= 1) {
        const unsigned char *ram = n64c_memory_ram(0, b);
        if (ram) {
            ca_ram_lo = (unsigned long)ram;
            ca_ram_hi = ca_ram_lo + b;
        }
    }
#endif
    dprintf(ca_log, "{\"k\":\"meta\",\"side\":\"port\",\"mode\":\"calls\",\"first\":%u,\"trace\":%u,"
            "\"ring\":\"pow2\",\"window\":%d,\"ordinal\":\"thread\",\"totals\":\"poll\"}\n", ca_limit, native_trace_count, CA_WINDOW);
    ca_on = 1;
    fprintf(stderr, "boot-calls: on, first %u calls of each function, file %s\n", ca_limit, path);
}
NOINST static void ca_line_out(int fd, const char *line, int n)
{
    if (n <= 0 || fd < 0)
        return;
    pthread_mutex_lock(&ca_lock);
    ca_write(fd, line, (size_t)n);
    pthread_mutex_unlock(&ca_lock);
}
#if defined(__i386__)
void native_calls_return_i386(void);
/* The trampoline a recorded call returns through: block holds st(0) (2 words), whether st(0) was full, edx, eax;
 * the returning function's stack pointer is just above it. Returns the original return address. */
NOINST __attribute__((used, force_align_arg_pointer)) unsigned long native_calls_returned_i386(const unsigned long *block)
{
    const unsigned long esp = (unsigned long)(block + 5);
    while (ca_depth && ca_shadow[ca_depth - 1].frame + 12 < esp) /* frames a longjmp or run-on unwound past */
        ca_depth--;
    if (!ca_depth || ca_shadow[ca_depth - 1].frame + 8 > esp) {
        fprintf(stderr, "boot-calls: return through no recorded frame (esp %08lx)\n", esp);
        _Exit(78);
    }
    const CaReturn r = ca_shadow[--ca_depth];
    char line[2048], st0[24] = "null";
    if (block[2])
        snprintf(st0, sizeof st0, "\"%08lx%08lx\"", block[1], block[0]);
    int n = snprintf(line, sizeof line, "{\"k\":\"ret\",\"order\":%u,\"i\":%u,\"thr\":%ld,\"r\":[\"%08lx\","
                     "\"%08lx\"],\"st0\":%s,\"fn\":\"%s\",\"caller\":\"%.160s\",\"o\":%u,",
                     slot_order(r.slot), r.call, trace_tid(), block[4], block[3], st0,
                     r.slot->name, r.caller, r.ordinal);
    n += ca_windows(line + n, sizeof line - (size_t)n, r.arg);
    n += snprintf(line + n, sizeof line - (size_t)n, "}\n");
    ca_line_out(ca_log, line, n);
    return r.ret;
}
__asm__(".text\n"
        ".globl native_calls_return_i386\n"
        ".type native_calls_return_i386, @function\n"
        "native_calls_return_i386:\n"
        "    pushl %eax\n"
        "    pushl %edx\n"
        "    subl $12, %esp\n"
        "    movl $0, 8(%esp)\n"
        "    fxam\n"
        "    fnstsw %ax\n"
        "    andw $0x4500, %ax\n"
        "    cmpw $0x4100, %ax\n"
        "    je 1f\n"
        "    fstl (%esp)\n"
        "    movl $1, 8(%esp)\n"
        "1:  movl %esp, %eax\n"
        "    pushl %eax\n"
        "    call native_calls_returned_i386\n"
        "    addl $4, %esp\n"
        "    movl %eax, %ecx\n"
        "    addl $12, %esp\n"
        "    popl %edx\n"
        "    popl %eax\n"
        "    jmp *%ecx\n"
        ".size native_calls_return_i386, .-native_calls_return_i386\n");
#endif
/* Whether a call of the slot's function entered a frame of its own. GCC instruments inlined bodies too: their hook runs
 * inside the caller, whose ebp is not an argument frame for this function, and recursive inlining stays inside the same
 * standalone symbol, whose logical parent still owns the physical frame (trace_enter has already pushed this entry onto
 * the logical stack). Such a call is still a call of the original code: it is counted and named, with no argument words
 * and no return. The first one of each function writes an `unframed` line. */
NOINST static int ca_framed(Slot *slot, const unsigned long *regs, const NativeTraceStack *stack)
{
    const uintptr_t pc = regs[4] - 1;
    const int shared_frame = stack && (stack->depth > NATIVE_TRACE_DEPTH ||
        (stack->depth > 1 && stack->frame[stack->depth - 2].frame == (void *)regs[3]));
    if (!shared_frame && pc >= (uintptr_t)slot->fn && pc < slot->end)
        return 1;
    if (!__atomic_exchange_n(&slot->unframed, 1, __ATOMIC_RELAXED)) {
        char line[320];
        const int n = snprintf(line, sizeof line, "{\"k\":\"unframed\",\"order\":%u,\"fn\":\"%.200s\",\"pc\":\"%08lx\"}\n",
                               slot_order(slot), slot->name, (unsigned long)pc);
        ca_line_out(ca_log, line, n);
    }
    return 0;
}
/* The `a` field of a call line: the 8 argument words of its frame (the caller-pushed area), none for an unframed call. */
NOINST static void ca_args(char *out, size_t cap, const unsigned long *frame, int framed)
{
    int n = snprintf(out, cap, "\"a\":[");
    for (int k = 0; framed && k < 8; k++)
        n += snprintf(out + n, cap - (size_t)n, "%s\"%08lx\"", k ? "," : "", frame[2 + k]);
    snprintf(out + n, cap - (size_t)n, "]}\n");
}
/* The caller a call is named by: the nearest live frame below the callee's own that is an original function, one with
 * a census slot (the trace entries and every other function of the version's symbol_addrs.txt). A frame with no
 * original symbol (a port static helper, inlined or not, the shim and host glue) is attributed to its parent, so a
 * pair is the original's (caller, callee) whatever helpers the port's source splits a body into. NULL when no
 * original frame is live (a thread's entry) or the stack is deeper than its record. */
NOINST static const void *ca_parent(const NativeTraceStack *stack)
{
    if (!stack || stack->depth < 2 || stack->depth > NATIVE_TRACE_DEPTH)
        return NULL;
    for (unsigned k = stack->depth - 1; k-- > 0;) {
        const void *fn = stack->frame[k].fn;
        if (fn && slot_find(fn)->fn == fn)
            return fn;
    }
    return NULL;
}
/* A call of a slot's function: its call index, its argument words and, through the trampoline, its return. */
NOINST static void ca_call(Slot *slot, void *call_site, const unsigned long *regs)
{
    if (!regs)
        return;
    const NativeTraceStack *stack = own;
    const int framed = ca_framed(slot, regs, stack);
    const unsigned call = __atomic_fetch_add(&slot->calls, 1, __ATOMIC_RELAXED);
    const char *caller = "?";
    const void *parent = ca_parent(stack);
    unsigned pair;
    const unsigned ordinal = ca_ordinal(parent, (unsigned)(slot - slots), &pair);
    const int keep = (slot == copy_slot && reach_poll == 0) || ca_keeps(ordinal, ca_limit) ||
                     (reach_poll >= ca_window_from && reach_poll <= ca_window_to);
    if (keep) {
        unsigned off;
        if (parent && (caller = native_trace_symbol(parent, &off)) == NULL)
            caller = "?";
    }
    if (ordinal == 0 && pair != UINT_MAX) {
        char pl[480];
        ca_line_out(ca_log, pl, snprintf(pl, sizeof pl, "{\"k\":\"pair\",\"id\":%u,\"thr\":%ld,\"caller\":\"%.160s\","
                                         "\"fn\":\"%.200s\"}\n", pair, trace_tid(), caller, slot->name));
    }
    if (!keep)
        return;
    unsigned long *frame = (unsigned long *)regs[3];
    char head[192], ca[448], args[160], line[800];
    int nh = snprintf(head, sizeof head, "{\"k\":\"call\",\"order\":%u,\"i\":%u,\"thr\":%ld,", slot_order(slot), call,
                      trace_tid());
    if (framed)
        snprintf(head + nh, sizeof head - (size_t)nh, "\"sp\":\"%08lx\",", (unsigned long)frame);
    ca_args(args, sizeof args, frame, framed);
    snprintf(ca, sizeof ca, "\"fn\":\"%.200s\",\"frame\":%ld,\"caller\":\"%.160s\",\"o\":%u,", slot->name, reach_poll,
             caller, ordinal);
    ca_line_out(ca_log, line, snprintf(line, sizeof line, "%s%s%s", head, ca, args));
#if defined(__i386__)
    if (framed && frame[1] == (unsigned long)call_site && ca_depth < CA_SHADOW) {
        CaReturn *shadow = &ca_shadow[ca_depth++];
        *shadow = (CaReturn){(unsigned long)frame, frame[1], slot, call, ordinal, caller, {0}};
        memcpy(shadow->arg, frame + 2, sizeof shadow->arg);
        frame[1] = (unsigned long)native_calls_return_i386;
    }
#else
    (void)call_site;
#endif
}
/* Reach stream (GAME-RUNNER 10a). N64C_REACH_ROWS names the bake's fnrows.txt, one function name per fns.json row: every
 * function of the image's own symbol table with such a name gets its row. The entry hook counts entries per row, and
 * native_trace_reach_tick (once per poll, at most 30 a second) turns the counts into records for the datagram socket
 * NATIVE_INPUT + ".reach", which the run's server reads. A name the image does not link, or a build without both
 * variables, simply has no rows or no stream. */
typedef struct {
    void *fn;
    unsigned row;
} RowSlot;
static RowSlot *row_slots;
static unsigned row_mask;
static unsigned *row_entered;
static N64cReach reach;
static int reach_fd = -1;
static socklen_t reach_addr_len;
static struct sockaddr_un reach_addr;
static unsigned long long reach_last_ms;
/* Census-only: while the reach stream is live and nothing reads the logical call stacks (no run-on diagnostics, no
 * last-store watch), the entry hook only counts: it skips the frame record push_frame and the exit hook keep per call. */
static int census_only;
/* The entry hook's one table, keyed by function address: the per-function facts (the shim bind still to announce,
 * the reach row, the census entry) behind a single probe. Built once, after the source tables are
 * complete. */
typedef struct {
    void *fn;
    Slot *census;       /* the census entry of this function, NULL when it has none */
    unsigned row;       /* reach row + 1, 0 for none */
    unsigned shim_left; /* shim binds of this function not yet announced; 0 skips the shim probe */
} HookSlot;
static HookSlot *hooks;
static unsigned hook_mask;
static unsigned row_hash(const char *name)
{
    unsigned h = 2166136261u;
    for (; *name; name++)
        h = (h ^ (unsigned char)*name) * 16777619u;
    return h;
}
NOINST static unsigned long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000 + (unsigned long long)ts.tv_nsec / 1000000;
}
/* The rows file's names, one per line; row i is line i. Returns the row count (0: no stream). */
NOINST static unsigned reach_names(const char *path, char **text, const char ***names)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    rewind(f);
    char *buf = size > 0 ? malloc((size_t)size + 1) : NULL;
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    buf[size] = 0;
    unsigned rows = 0;
    for (long i = 0; i < size; i++)
        rows += buf[i] == '\n';
    const char **list = malloc((rows + 1) * sizeof *list);
    if (!list) {
        free(buf);
        return 0;
    }
    unsigned n = 0;
    for (char *line = buf, *nl; n < rows && (nl = strchr(line, '\n')); line = nl + 1) {
        *nl = 0;
        list[n++] = line;
    }
    *text = buf;
    *names = list;
    return n;
}
NOINST static void reach_init(void)
{
    const char *rows_path = n64c_debug_env(NativeDebugReachRows), *input = n64c_debug_env(NativeDebugInput);
    if (!rows_path || !*rows_path || !input || input[0] != '@' || !syms)
        return;
    char *text = NULL;
    const char **names = NULL;
    const unsigned rows = reach_names(rows_path, &text, &names);
    if (!rows)
        return;
    unsigned size = 1024;
    while (size < rows * 2)
        size <<= 1;
    unsigned *by_name = calloc(size, sizeof *by_name); /* name hash table: row + 1 */
    row_entered = calloc(rows, sizeof *row_entered);
    if (!by_name || !row_entered || !n64c_reach_init(&reach, rows, row_entered))
        goto out;
    for (unsigned i = 0; i < rows; i++) {
        unsigned s = row_hash(names[i]) & (size - 1);
        while (by_name[s] && strcmp(names[by_name[s] - 1], names[i]))
            s = (s + 1) & (size - 1);
        if (!by_name[s]) /* a repeated name keeps its first row */
            by_name[s] = i + 1;
    }
    unsigned matches = 0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass) {
            unsigned slots_size = 1024;
            while (slots_size < matches * 2)
                slots_size <<= 1;
            row_slots = calloc(slots_size, sizeof *row_slots);
            if (!row_slots)
                goto out;
            row_mask = slots_size - 1;
        }
        for (unsigned i = 0; i < sym_count; i++) {
            if (ELF32_ST_TYPE(syms[i].st_info) != STT_FUNC || !syms[i].st_value)
                continue;
            const char *name = strings + syms[i].st_name;
            unsigned s = row_hash(name) & (size - 1);
            while (by_name[s] && strcmp(names[by_name[s] - 1], name))
                s = (s + 1) & (size - 1);
            if (!by_name[s])
                continue;
            if (!pass) {
                matches++;
                continue;
            }
            void *fn = (void *)(uintptr_t)syms[i].st_value;
            unsigned t = slot_of(fn) & row_mask;
            while (row_slots[t].fn && row_slots[t].fn != fn)
                t = (t + 1) & row_mask;
            if (!row_slots[t].fn) { /* an alias of the same address keeps the first row */
                row_slots[t].fn = fn;
                row_slots[t].row = by_name[s] - 1;
            }
        }
    }
    reach_fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    const size_t len = strlen(input) + strlen(".reach");
    if (reach_fd < 0 || len >= sizeof reach_addr.sun_path) {
        if (reach_fd >= 0)
            close(reach_fd);
        reach_fd = -1;
        goto out;
    }
    reach_addr.sun_family = AF_UNIX; /* the abstract namespace: sun_path[0] stays 0 */
    snprintf(reach_addr.sun_path + 1, sizeof reach_addr.sun_path - 1, "%s.reach", input + 1);
    reach_addr_len = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + len);
    fprintf(stderr, "boot-step: reach stream: %u rows, %u linked, to %s.reach\n", rows, matches, input);
out:
    free(by_name);
    free(text);
    free(names);
    if (reach_fd < 0) {
        free(row_slots);
        row_slots = NULL;
        free(row_entered);
        row_entered = NULL;
        n64c_reach_free(&reach);
    }
}
/* Once per poll: at most 30 records a second, each a datagram that is dropped when nothing listens or its queue is full
 * (the next full record heals the receiver). The first one is the full set so far. */
NOINST void native_trace_reach_tick(long poll)
{
    ca_totals(poll);
    reach_poll = poll;
    if (reach_fd < 0)
        return;
    const unsigned long long now = now_ms();
    if (reach.started && now - reach_last_ms < 33)
        return;
    reach_last_ms = now;
    unsigned char record[N64C_REACH_MAX];
    const size_t size = n64c_reach_next(&reach, (uint32_t)poll, record);
    if (size)
        sendto(reach_fd, record, size, MSG_DONTWAIT | MSG_NOSIGNAL, (const struct sockaddr *)&reach_addr, reach_addr_len);
}
/* At the run's end: one last full record, so the receiver's set is the final one however the throttle or a dropped datagram left it. */
NOINST static void reach_final(void)
{
    if (reach_fd < 0)
        return;
    unsigned char record[N64C_REACH_MAX];
    n64c_reach_next(&reach, (uint32_t)reach_poll, record); /* takes up the counts since the last tick */
    const size_t size = native_reach_full(&reach, (uint32_t)reach_poll, record);
    sendto(reach_fd, record, size, MSG_DONTWAIT | MSG_NOSIGNAL, (const struct sockaddr *)&reach_addr, reach_addr_len);
}
NOINST static HookSlot *hook_slot(void *fn)
{
    unsigned s = slot_of(fn) & hook_mask;
    while (hooks[s].fn && hooks[s].fn != fn)
        s = (s + 1) & hook_mask;
    hooks[s].fn = fn;
    return &hooks[s];
}
/* False when the table cannot be allocated: the trace then stays unarmed. */
NOINST static int hooks_build(void)
{
    unsigned count = native_shim_count + slot_used + (row_slots ? row_mask + 1 : 0);
    unsigned size = 1024;
    while (size < count * 2)
        size <<= 1;
    if (!(hooks = calloc(size, sizeof *hooks)))
        return 0;
    hook_mask = size - 1;
    for (unsigned s = 0; s <= shim_mask; s++)
        if (shim_slots[s].index)
            hook_slot(shim_slots[s].fn)->shim_left++;
    for (unsigned s = 0; s <= slot_mask; s++)
        if (slots[s].fn)
            hook_slot(slots[s].fn)->census = &slots[s];
    if (row_slots)
        for (unsigned s = 0; s <= row_mask; s++)
            if (row_slots[s].fn)
                hook_slot(row_slots[s].fn)->row = row_slots[s].row + 1;
    return 1;
}
/* Whether name is one of native_trace_functions, through by_name (mask + 1 slots of index + 1, 0 free). */
NOINST static int untraced_function(const unsigned *by_name, unsigned mask, const char *name)
{
    for (unsigned s = row_hash(name) & mask; by_name[s]; s = (s + 1) & mask)
        if (!strcmp(native_trace_functions[by_name[s] - 1], name))
            return 1;
    return 0;
}
/* N64C_CALLS records the calls of every original function, not only the trace's: each of native_trace_functions the image
 * links takes a slot of its own (index 0, named by its symbol), in a table grown to hold them. The native shim code is
 * instrumented too, but ordinarily has no slot and writes no call line. */
NOINST static void slots_all(void)
{
    const unsigned count = native_trace_function_count;
    unsigned names = 1024, size = slot_mask + 1;
    while (names < count * 2)
        names <<= 1;
    while (size < (slot_used + count) * 2)
        size <<= 1;
    unsigned *by_name = calloc(names, sizeof *by_name);
    Slot *old = slots, *all = calloc(size, sizeof *all);
    const unsigned old_mask = slot_mask;
    if (!by_name || !all) {
        free(by_name);
        free(all);
        return;
    }
    for (unsigned i = 0; i < count; i++) {
        unsigned s = row_hash(native_trace_functions[i]) & (names - 1);
        while (by_name[s])
            s = (s + 1) & (names - 1);
        by_name[s] = i + 1;
    }
    slots = all;
    slot_mask = size - 1;
    for (unsigned s = 0; s <= old_mask; s++)
        if (old[s].fn)
            *slot_find(old[s].fn) = old[s];
    free(old);
    for (unsigned i = 0; i < sym_count; i++) {
        void *fn = (void *)(uintptr_t)syms[i].st_value;
        const char *name = strings + syms[i].st_name;
        if (ELF32_ST_TYPE(syms[i].st_info) != STT_FUNC || !fn || !syms[i].st_size ||
            !untraced_function(by_name, names - 1, name))
            continue;
        Slot *slot = slot_find(fn);
        if (!slot->fn) { /* an alias of the same address keeps the first name */
            *slot = (Slot){fn, 0, (uintptr_t)fn + syms[i].st_size, 0, 0, name};
            slot_used++;
        }
    }
    free(by_name);
}
NOINST void native_trace_init(void)
{
    const unsigned total = native_trace_count;
    unsigned size = 1024;
    while (size < total * 4)
        size <<= 1;
    slots = calloc(size, sizeof *slots);
    resolved = calloc(total, 1);
    found = calloc(total, sizeof *found);
    hit = calloc(total, 1);
    if (!slots || !resolved || !found || !hit)
        return;
    slot_mask = size - 1;
    symbols_open();
    unsigned shim_size = 1024;
    while (shim_size < native_shim_count * 4)
        shim_size <<= 1;
    shim_slots = calloc(shim_size, sizeof *shim_slots);
    if (!shim_slots)
        return;
    shim_mask = shim_size - 1;
    for (unsigned i = 0; i < native_shim_count; i++) {
        fprintf(stderr, "boot-shim-bind: %s %s\n", native_shim_entries[i].native, native_shim_entries[i].bound);
        uintptr_t end = 0;
        void *fn = symbol_address(native_shim_entries[i].native, &end);
        if (!fn)
            continue;
        unsigned s = slot_of(fn) & shim_mask;
        while (shim_slots[s].index)
            s = (s + 1) & shim_mask;
        shim_slots[s].fn = fn;
        shim_slots[s].index = i + 1;
    }
    for (unsigned i = 0; i < total; i++) {
        const NativeTraceEntry *e = &native_trace_entries[i];
        if (e->shim_bound) {
            shim_bound++;
            continue;
        }
        void *fn = NULL;
        uintptr_t end = 0;
        const char *name = NULL;
        for (int k = 0; e->names[k] && !fn; k++)
            if ((fn = symbol_address(e->names[k], &end)) != NULL)
                name = e->names[k];
        Slot *slot = fn ? slot_find(fn) : NULL;
        if (!slot || slot->fn) { /* absent from the link, or an alias of an earlier entry */
            unresolved++;
            continue;
        }
        *slot = (Slot){fn, i + 1, end, 0, 0, name};
        slot_used++;
        resolved[i] = 1;
        found[i] = name;
        eligible++;
    }
    fprintf(stderr, "boot-step: trace armed: %u of %u functions watched (%u shim-bound, %u not linked)\n",
            eligible, total, shim_bound, unresolved);
    fflush(stderr);
    ca_init();
    if (ca_on) {
        slots_all();
        /* The bank lifetime check consumes boot call/ret rows under the original name. Keep this
         * slot out of the first-hit census and resolve it only for frame-based call recording. */
        if (sizeof(void *) == 4) {
            uintptr_t end = 0;
            void *fn = symbol_address("n64c_copy_bytes", &end);
            if (fn) {
                Slot *slot = slot_find(fn);
                *slot = (Slot){fn, 0, end, 0, 0, "Libc_CopyBytes"};
                copy_slot = slot;
                slot_used++;
            }
        }
    }
    reach_init();
    const char *run_on = n64c_debug_env(NativeDebugRunOn);
    census_only = row_slots && !ca_on && !(run_on && !strcmp(run_on, "1"));
    if (!hooks_build())
        return;
    __atomic_store_n(&armed, 1, __ATOMIC_RELEASE);
}
NOINST static void first_hit(unsigned i)
{
    pthread_mutex_lock(&lock);
    if (!hit[i]) {
        const int expected = expected_entry();
        hit[i] = 1;
        hits++;
        last_order = native_trace_entries[i].order;
        last_name = entry_name(i);
        fprintf(stderr, "boot-step: %u/%u %s\n", hits, native_trace_count, last_name);
        if (expected >= 0 && (unsigned)expected != i && (unsigned)expected + 1 != expected_noted) {
            expected_noted = (unsigned)expected + 1;
            fprintf(stderr, "boot-step: out of oracle order: %s (order %u) before %s (order %u)\n", last_name,
                    last_order, entry_name((unsigned)expected), native_trace_entries[expected].order);
        }
        fflush(stderr);
    }
    pthread_mutex_unlock(&lock);
}
/* A thread's frames passed NATIVE_TRACE_DEPTH: past it an exit can only count down, so a frame that never returns
 * there would leave the count wrong for the rest of the thread (callers and frames read from it go wrong silently).
 * That is never expected; it is reported once per thread, loudly: an `overflow` row in the calls record and a stderr line. */
NOINST static void frame_overflow(void *fn, unsigned depth)
{
    own_overflowed = 1;
    unsigned offset = 0;
    const char *name = native_trace_symbol(fn, &offset);
    char line[320];
    const int n = snprintf(line, sizeof line,
                           "{\"k\":\"overflow\",\"thr\":%ld,\"poll\":%ld,\"depth\":%u,\"fn\":\"%.200s\"}\n", trace_tid(),
                           reach_poll, depth, name ? name : "?");
    ca_line_out(ca_log, line, n);
    fprintf(stderr, "boot-step: frame record overflow: thread %ld at poll %ld passed %u frames in %s; the record is "
            "refused\n", trace_tid(), reach_poll, (unsigned)NATIVE_TRACE_DEPTH, name ? name : "?");
    fflush(stderr);
}
/* The frame record of one instrumented entry. regs: ebx, esi, edi, ebp (the entered function's frame), the hook's
 * return address, then the two hook arguments (fn, call_site), as the i386 entry stub below lays them out. */
NOINST RAWSTACK static void push_frame(void *fn, void *call_site, const unsigned long *regs)
{
    NativeTraceStack *mine = own;
    if (!mine) {
        if (!(mine = calloc(1, sizeof *mine)))
            return;
        mine->thread = (unsigned long)pthread_self();
        pthread_mutex_lock(&lock);
        mine->next = stacks;
        stacks = mine;
        pthread_mutex_unlock(&lock);
        own = mine;
    }
    if (mine->depth == NATIVE_TRACE_DEPTH && !own_overflowed)
        frame_overflow(fn, mine->depth + 1);
    if (mine->depth < NATIVE_TRACE_DEPTH) {
        NativeTraceFrame *f = &mine->frame[mine->depth];
        f->fn = fn;
        f->site = call_site;
        f->frame = regs ? (void *)regs[3] : NULL;
        for (int i = 0; i < 3; i++)
            f->regs[i] = regs ? regs[i] : 0;
    }
    mine->depth++;
    last_stack = mine;
}
NOINST RAWSTACK static void trace_enter(void *fn, void *call_site, const unsigned long *regs)
{
    if (!__atomic_load_n(&armed, __ATOMIC_ACQUIRE))
        return;
    HookSlot *h = &hooks[slot_of(fn) & hook_mask];
    while (h->fn && h->fn != fn)
        h = &hooks[(unsigned)(h + 1 - hooks) & hook_mask];
    if (!h->fn)
        h = NULL; /* none of the three tables knows this function */
    if (h && h->shim_left) {
        for (unsigned s = slot_of(fn) & shim_mask; shim_slots[s].index; s = (s + 1) & shim_mask) {
            if (shim_slots[s].fn != fn || __atomic_load_n(&shim_slots[s].entered, __ATOMIC_RELAXED))
                continue;
            pthread_mutex_lock(&lock);
            if (!shim_slots[s].entered) {
                __atomic_store_n(&shim_slots[s].entered, 1, __ATOMIC_RELAXED);
                h->shim_left--;
                const NativeShimEntry *e = &native_shim_entries[shim_slots[s].index - 1];
                fprintf(stderr, "boot-shim: %s %s\n", e->native, e->bound);
                fflush(stderr);
            }
            pthread_mutex_unlock(&lock);
        }
    }
    if (h && h->row) /* a plain load and store: a count lost to a race still reads as entered */
        __atomic_store_n(&row_entered[h->row - 1], __atomic_load_n(&row_entered[h->row - 1], __ATOMIC_RELAXED) + 1,
                         __ATOMIC_RELAXED);
    if (!census_only)
        push_frame(fn, call_site, regs);
    if (h && h->census) {
        const unsigned i = h->census->index - 1;
        if (h->census->index && !__atomic_load_n(&hit[i], __ATOMIC_RELAXED))
            first_hit(i);
        if (ca_on)
            ca_call(h->census, call_site, regs);
    }
}
#if defined(__i386__)
/* The entry hook keeps the callee-saved registers as the instrumented function's caller left them: ebx, esi and
 * edi are not touched by a function before it saves them, and ebp is the function's own frame. */
NOINST RAWSTACK __attribute__((used, force_align_arg_pointer)) void native_trace_enter_i386(const unsigned long *regs)
{
    trace_enter((void *)regs[5], (void *)regs[6], regs);
}
__asm__(".text\n"
        ".globl __cyg_profile_func_enter\n"
        ".type __cyg_profile_func_enter, @function\n"
        "__cyg_profile_func_enter:\n"
        "    pushl %ebp\n"
        "    pushl %edi\n"
        "    pushl %esi\n"
        "    pushl %ebx\n"
        "    movl %esp, %eax\n"
        "    subl $8, %esp\n"
        "    pushl %eax\n"
        "    call native_trace_enter_i386\n"
        "    addl $12, %esp\n"
        "    popl %ebx\n"
        "    popl %esi\n"
        "    popl %edi\n"
        "    popl %ebp\n"
        "    ret\n"
        ".size __cyg_profile_func_enter, .-__cyg_profile_func_enter\n");
#else
NOINST void __cyg_profile_func_enter(void *fn, void *call_site)
{
    trace_enter(fn, call_site, NULL);
}
#endif
NOINST void __cyg_profile_func_exit(void *fn, void *call_site)
{
    (void)call_site;
    if (census_only)
        return;
    NativeTraceStack *mine = own;
    if (!mine || !mine->depth)
        return;
    /* A frame entered before the census armed has no record: only the matching record is dropped. Frames above the
     * matching one never returned (a _Noreturn resume such as n64c_host_resume, which a signal return leaves, or a
     * longjmp): they go with it, or every later exit on this thread would miss its record. */
    if (mine->depth > NATIVE_TRACE_DEPTH) {
        mine->depth--;
        return;
    }
    for (unsigned k = mine->depth; k-- > 0;)
        if (mine->frame[k].fn == fn) {
            mine->depth = k;
            return;
        }
}
NOINST NativeTraceStack *native_trace_stack(void)
{
    return own;
}
NOINST NativeTraceStack *native_trace_last_stack(void)
{
    return last_stack;
}
NOINST NativeTraceStack *native_trace_stacks(void)
{
    pthread_mutex_lock(&lock);
    NativeTraceStack *first = stacks;
    pthread_mutex_unlock(&lock);
    return first;
}
NOINST const char *native_trace_symbol(const void *address, unsigned *offset)
{
    const uintptr_t at = (uintptr_t)address;
    for (unsigned i = 0; i < sym_count; i++)
        if (ELF32_ST_TYPE(syms[i].st_info) == STT_FUNC && syms[i].st_value <= at && syms[i].st_size &&
            at - syms[i].st_value < syms[i].st_size) {
            if (offset)
                *offset = (unsigned)(at - syms[i].st_value);
            return strings + syms[i].st_name;
        }
    return NULL;
}
NOINST unsigned native_trace_position(unsigned *total, const char **last)
{
    pthread_mutex_lock(&lock);
    const unsigned n = hits;
    if (last)
        *last = last_name;
    pthread_mutex_unlock(&lock);
    if (total)
        *total = native_trace_count;
    return n;
}
NOINST void native_trace_event(const char *kind)
{
    pthread_mutex_lock(&lock);
    unsigned i = 0;
    while (i < event_count && strcmp(events[i], kind) != 0)
        i++;
    if (i == event_count && event_count < sizeof events / sizeof *events) {
        events[event_count++] = kind;
        fprintf(stderr, "boot-step: %s (after %u/%u)\n", kind, hits, native_trace_count);
        fflush(stderr);
    }
    pthread_mutex_unlock(&lock);
}
NOINST void native_trace_summary(void)
{
    reach_final();
    ca_totals(reach_poll + 1); /* the run's end: the calls of its last poll */
    pthread_mutex_lock(&lock);
    if (armed && !summarised) {
        summarised = 1;
        const int expected = expected_entry();
        fprintf(stderr, "boot-step: census %u/%u hit, %u watched, last %s (order %u)", hits, native_trace_count,
                eligible, last_name ? last_name : "none", last_order);
        if (expected >= 0)
            fprintf(stderr, ", next in oracle order %s (order %u)", entry_name((unsigned)expected),
                    native_trace_entries[expected].order);
        fputc('\n', stderr);
        fflush(stderr);
    }
    pthread_mutex_unlock(&lock);
}
