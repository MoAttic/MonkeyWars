/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host OS seam of the shim: everything the native address windows, the guest stacks and the process-level boot
 * code need from the operating system, behind one small header. os/os_posix.c is the Linux/i386 backend (the code
 * that was in n64c_memory.c and n64c_sched.c, moved verbatim); os/os_win32.c is the Windows/i386 backend (mingw-w64).
 * The generic modules (n64c_memory.c, n64c_sched.c, boot/) hold no OS call: a platform fact is a function here.
 *
 * Address windows: the generic side asks for fixed-address views of one backing store (map, protect, unmap) and
 * receives faults as an N64cHostFault; the backend decodes nothing but the OS's own fault record. Machine contexts are
 * opaque to the generic side and read or written only through the accessors below (x86-32 register numbers in
 * encoding order: eax ecx edx ebx esp ebp esi edi; ARM: r0..r15). */
#ifndef N64C_HOST_H
#define N64C_HOST_H
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

/* The native address windows exist on Linux/Android (i386, x86_64/aarch64 without ASan low-shadow collision, ARM) and Windows (i386, x86_64). */
#if (defined(__linux__) && (defined(__i386__) || (defined(__x86_64__) && !defined(__SANITIZE_ADDRESS__)) || defined(__arm__) || (defined(__aarch64__) && !defined(__SANITIZE_ADDRESS__)))) || (defined(_WIN32) && (defined(__i386__) || defined(__x86_64__)))
#define N64C_HOST_NATIVE 1
#endif
/* A 64-bit host cannot map the guest's 32-bit address windows (a fixed 0x80000000 view is not available, and a host
 * pointer does not fit a guest word), so x86_64 and AArch64 keep guest RDRAM in one checked arena: a 4 or 8 MiB block the
 * generic side owns, reached only through the checked guest-to-host and host-to-guest conversions of n64c_memory.h.
 * It needs no OS call, so nothing is declared here for it; LP64 (Linux, Android) and LLP64 (Windows) take it alike. */
#if !defined(N64C_HOST_NATIVE) && __SIZEOF_POINTER__ == 8 && \
    (defined(__x86_64__) || defined(__aarch64__) || defined(_M_X64) || defined(_M_ARM64))
#define N64C_HOST_ARENA 1
#endif

/* Storage for a saved machine context (a ucontext_t or a CONTEXT); the backend asserts it is large enough. */
#if defined(__aarch64__)
typedef struct N64cHostContext { unsigned char opaque[5120] __attribute__((aligned(16))); } N64cHostContext;
#elif defined(_WIN32) && defined(__x86_64__)
typedef struct N64cHostContext { unsigned char opaque[2048]; } N64cHostContext;
#else
typedef struct N64cHostContext { unsigned char opaque[1024]; } N64cHostContext; /* no alignment promise: thread-local on Windows */
#endif

enum { N64C_PROT_NONE = 0, N64C_PROT_READ = 1, N64C_PROT_RW = 3 };

/* A CPU fault the OS reported on this thread. context and info are the OS's own records, valid for the call only
 * (info is NULL where the OS has none). */
typedef struct {
    uintptr_t address;  /* the faulting data address, or the target of a bad jump */
    uintptr_t pc;       /* the faulting instruction */
    int write;          /* the access was a store */
    void *context;
    void *info;
} N64cHostFault;

/* ---- generic side, called by the backends (n64c_memory.c) ---- */
/* 1: the fault was one of the module's (device register, TLB miss, code pointer): the context was rewritten and the
 * thread resumes there. 0: not the module's; the backend chains to the OS default. */
int n64c_memory_on_fault(const N64cHostFault *fault);
/* The resume of a serviced fault: copies the saved context into the live one. 1 when one was pending. */
int n64c_memory_on_resume(void *context);

#ifdef N64C_HOST_NATIVE
/* ---- address windows (n64c_memory.c) ---- */
size_t n64c_host_page_size(void);   /* the CPU page size; the module needs 4096 */
size_t n64c_host_granule(void);     /* map alignment of address, offset and length: 4096 on Linux, 65536 on Windows */
int n64c_host_store_create(size_t bytes);  /* the backing store every window maps (memfd; a pagefile section) */
void n64c_host_store_close(void);
/* A view of the store at exactly address (never replacing an existing mapping): the address or NULL when it is taken
 * or cannot be mapped. address, offset and bytes are multiples of the granule. */
void *n64c_host_map(uintptr_t address, size_t bytes, size_t offset, int protection);
/* What stands where a view of [address, address+bytes) could not go: one description of an overlapping mapping written
 * to text, 1 when one was found, else 0 with the reason in text. */
int n64c_host_map_conflict(uintptr_t address, size_t bytes, char *text, size_t capacity);
int n64c_host_protect(void *base, size_t bytes, int protection);   /* 0 on success */
int n64c_host_unmap(void *base, size_t bytes);                     /* 0 on success */
/* A guest TLB page: bytes (a multiple of the 4096-byte page) of RDRAM at the physical offset appear at vaddr, which
 * is not a multiple of the granule on Windows. Both return 0 on success. The pages alias RDRAM: a store through
 * either is seen through the other. */
int n64c_host_tlb_map(void *vaddr, size_t bytes, uint32_t physical);
int n64c_host_tlb_unmap(void *vaddr, size_t bytes);
/* Make [pointer, pointer+bytes) of RDRAM accessible to a system call that is about to write it (ReadFile cannot fault
 * a protected frame in); a no-op where RDRAM is never protected. */
void n64c_host_ram_prepare(void *pointer, size_t bytes);
uintptr_t n64c_host_image_start(void);   /* lowest address of the running program: guest virtual pages lie below it */
int n64c_host_in_code(uintptr_t addr);   /* address lies in the host program's executable text segment */
/* Faults: install handlers for the process (all or nothing, 1 when installed), remove them again (safe when none).
 * Install refuses when another handler already owns the fault. */
int n64c_host_fault_install(void);
void n64c_host_fault_uninstall(void);
/* A host fault no handler of the guest served, as the handler gives it (the siginfo and ucontext on POSIX, the exception record
 * and context on Windows). The debug flavour (os_fault_frame.c) writes the file N64C_FAULT_FRAME names for a supervisor. */
void n64c_fault_frame_record(const void *info, const void *context);
/* Name a host code address on stderr (Android: library, function, offset): how a stop says which original function took it.
 * caller=1 names the call that jumped (the return address) instead of the faulting pc. A no-op where there is no dladdr. */
void n64c_host_describe(const char *what, const N64cHostFault *fault, int caller);
/* Machine context accessors; ctx is the OS context of a fault or an N64cHostContext holding a copy. */
uintptr_t n64c_host_pc(const void *ctx);
void n64c_host_set_pc(void *ctx, uintptr_t pc);
uint32_t n64c_host_reg(const void *ctx, unsigned reg);
void n64c_host_set_reg(void *ctx, unsigned reg, uint32_t value);
void n64c_host_ctx_copy(void *dst, const void *src);
/* Point ctx at fn on the given stack top (the return slot already holds 0): the next instruction run is fn's first. */
void n64c_host_redirect(void *ctx, uintptr_t stack_top, void (*fn)(void));
/* Continue the saved context of a serviced fault (never returns); the backend calls n64c_memory_on_resume. */
_Noreturn void n64c_host_resume(void);
/* A TLB miss in run-on: the diagnostic fault hook gets the saved context. 1 when it resumed the boot. */
int n64c_host_diag_tlb_miss(uintptr_t address, void *saved_context);
#endif

/* ---- clock (boot/frame.c) ---- */
struct timespec;
/* Sleep until the CLOCK_MONOTONIC time due (returns at once when it has passed). */
void n64c_host_sleep_until(const struct timespec *due);

/* ---- process start (boot/game_main.c, first statement of main) ---- */
int n64c_host_traced(void);              /* a debugger is attached */
/* The crash handler's hang watchdog seconds (Sys_CrashWatchHangs): the given seconds, or the debug flavour's
 * RAGE_CRASH_HANG (os_crash_hang.c, 0 turns the watchdog off). The product's stand-in (os_crash_hang_off.c) answers the
 * given seconds. */
unsigned n64c_crash_hang_seconds(unsigned seconds);
/* A run names its own hang watchdog seconds (0 turns the watchdog off), which n64c_crash_hang_seconds then answers. A
 * test run on a host that draws a frame in more than the product's seconds uses it to measure the frames. */
void n64c_crash_hang_set(unsigned seconds);
/* 1 when a Linux /proc/<pid>/status snapshot names a non-zero TracerPid. */
static inline int n64c_host_tracer_in_status(const char *text)
{
    static const char key[] = "TracerPid:";
    for (const char *line = text; line && *line;) {
        size_t i = 0;
        while (i < sizeof key - 1 && line[i] == key[i]) i++;
        if (i == sizeof key - 1) {
            line += sizeof key - 1;
            while (*line == ' ' || *line == '\t') line++;
            return *line >= '1' && *line <= '9';
        }
        while (*line && *line != '\n') line++;
        if (*line == '\n') line++;
    }
    return 0;
}
/* -1: carry on in this process. Otherwise the program already ran in another process (Windows starts itself again when
 * the loader put its stack or heap in the range the guest maps pages into) and main returns this status at once.
 * argc/argv carry any launch flags added in-process (such as --play and --user-dir after the setup wizard).
 * The first call decides: a program entry that calls it before it reads its settings leaves the launching process with
 * nothing to save, and a later call in the started program (the game's own main) returns -1. */
int n64c_host_process_start(int argc, char **argv);

/* Run body(argc, argv) and return its status: Windows runs it on a thread with a large stack, because the program's own main
 * thread has the small stack that keeps it out of the guest's address range (see os/os_win32.c); Linux calls it. */
int n64c_host_run(int (*body)(int, char **), int argc, char **argv);

/* ---- the game's stack (sys_os.c) ---- */
/* Every guest thread slot has a stack of N64C_GUEST_STACK_BYTES with a guard below it, N64C_GUEST_STACK_SLOTS slots in all. */
#define N64C_GUEST_STACK_BYTES (1u << 20)
#define N64C_GUEST_STACK_GUARD 0x10000u
#define N64C_GUEST_STACK_SLOT (N64C_GUEST_STACK_BYTES + N64C_GUEST_STACK_GUARD)
#define N64C_GUEST_STACK_SLOTS 64u
#define N64C_GUEST_STACK_TOTAL ((size_t)N64C_GUEST_STACK_SLOTS * N64C_GUEST_STACK_SLOT)
/* Reserve the stacks of every slot (N64C_GUEST_STACK_SLOTS of slot_bytes) now, at 0x60000000 when it is free and otherwise in
 * the nearest free range below the guest windows (os/stack_place.h). main calls it first, before SDL, OpenGL, Vulkan or an
 * audio driver can take the range. 1 held (or nothing to hold on this host); 0 when the band has no free range left, and the
 * first n64c_host_guest_stack then makes the named stop, once the log is open. */
int n64c_host_guest_stack_reserve(size_t slot_bytes);
/* The stack of a guest thread slot (bytes long, guard below), or NULL where the OS places thread stacks itself (Windows i386,
 * which stores host pointers). On Linux, Android and Windows x86_64 the stacks lie below 0x80000000, so the pointers to locals
 * the game stores in guest RAM have guest words; they are the same on every run where 0x60000000 is free. A moved range is
 * named on stderr once. Only a band with no free range of the size is the named stop boot-missing: guest-stack-address
 * (exit 78). */
void *n64c_host_guest_stack(int slot, size_t bytes, size_t slot_bytes, size_t guard_bytes);
int n64c_host_in_guest_stack(uintptr_t addr);
/* The host range [*lo, *hi) of every guest thread stack; 0 where there is none (Windows i386, or before the first thread). */
int n64c_host_guest_stack_range(uintptr_t *lo, uintptr_t *hi);
/* Run fn(arg) to its end on stack (bytes long, from n64c_host_guest_stack) and return to the caller's stack. A NULL stack,
 * or a host whose stack addresses are guest words already, runs it where it stands. Not reentrant. */
void n64c_host_run_on_stack(void *stack, size_t bytes, void (*fn)(void *), void *arg);
/* From inside n64c_host_run_on_stack: run fn(arg) on the caller's stack, then go on where the call stands. Where there is
 * one stack, fn runs in place. */
void n64c_host_call_on_caller(void (*fn)(void *), void *arg);

/* ---- boot (boot/game_main.c) ---- */
/* stderr also goes to path: the OS copies the stream to both so nothing is lost when the process dies. */
void n64c_host_tee_stderr(const char *path);
#endif
