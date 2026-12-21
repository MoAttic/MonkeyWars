/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Behavioral contracts (no SDK implementation copied):
 * ultra64.ca/files/documentation/online-manuals/man-v5-2/allman52/n64man/os/osInitialize.htm
 * ultra64.ca/files/documentation/online-manuals/functions_reference_manual_2.0i/os/osGlobals.html
 * Native hardware services are already installed by n64c_init/memory_open.
 * This adapter owns observable globals and the calling thread's initial FPU mode. */
#define _GNU_SOURCE
#include "n64c_system.h"
#include "n64c_memory.h"
#include "../../code/debug/native_diag.h"
#include "../../code/debug/native_hook.h"
#include <fenv.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#if (defined(__linux__) || defined(_WIN32)) && (defined(__i386__) || defined(__x86_64__))
#include <xmmintrin.h>
#define NATIVE_FPU 1
#define NATIVE_SSE 1
#elif defined(__linux__) && defined(__arm__)
/* ARM VFP: the rounding mode and flags are the host's; trapping exceptions are not an ARM feature, so a guest that
 * enables them stops by name. No SSE control register to cross-check. */
#define NATIVE_FPU 1
#define NATIVE_SSE 0
#elif defined(__linux__) && defined(__aarch64__)
/* AArch64: the control word lives in FPCR (n64c_fpcr.c). The trap enables are optional there, so each write probes the
 * core: an enable it keeps traps as on x86, an enable it drops stays in the guest's word and is named once in the log. */
#include "n64c_fpcr.h"
#define NATIVE_FPU 1
#define NATIVE_SSE 0
#define NATIVE_FPCR 1
#else
#define NATIVE_FPU 0
#define NATIVE_SSE 0
#endif
#ifndef NATIVE_FPCR
#define NATIVE_FPCR 0
#endif
#ifndef N64C_FPU_SOFT_TRAPS
#if defined(__ANDROID__)
#define N64C_FPU_SOFT_TRAPS 1
#else
#define N64C_FPU_SOFT_TRAPS 0
#endif
#endif
#if NATIVE_FPU && defined(_WIN32)
/* fegetexcept, feenableexcept and fedisableexcept are glibc's. The trap masks sit in the x87 control word (bits 0..5, a set
 * bit masks) and in MXCSR (bits 7..12), both in the FE_ bit order, and are kept equal. */
static int fegetexcept(void)
{
    unsigned short word;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    return ~word & FE_ALL_EXCEPT;
}
static void set_masks(int excepts, int masked)
{
    unsigned short word;
    excepts &= FE_ALL_EXCEPT;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    word = (unsigned short)(masked ? word | excepts : word & ~excepts);
    __asm__ volatile("fldcw %0" : : "m"(word));
    unsigned csr = _mm_getcsr();
    csr = masked ? csr | ((unsigned)excepts << 7) : csr & ~((unsigned)excepts << 7);
    _mm_setcsr(csr);
}
#if !N64C_FPU_SOFT_TRAPS
static int feenableexcept(int excepts) { const int previous = fegetexcept(); set_masks(excepts, 0); return previous; }
#endif
static int fedisableexcept(int excepts) { const int previous = fegetexcept(); set_masks(excepts, 1); return previous; }
#endif
static N64cSystemGlobals state;
static fenv_t host_environment;
static int environment_saved;
#if NATIVE_FPU && !NATIVE_FPCR && N64C_FPU_SOFT_TRAPS
/* Guest FCSR trap enable bits (bits 7..11) tracked per thread while hardware FP traps stay masked, matching n64c_fpcr.c. */
static _Thread_local u32 soft_trap_enables;
#endif

void n64c_system_reset(void)
{
    if (environment_saved) (void)fesetenv(&host_environment);
#if NATIVE_FPU && !NATIVE_FPCR && N64C_FPU_SOFT_TRAPS
    soft_trap_enables=0;
#endif
    environment_saved=0;
    memset(&state,0,sizeof state);
}
static _Noreturn void stop(const char *reason)
{
    char subject[64];

    snprintf(subject, sizeof subject, "system-%s", reason);
    if (native_diag_stop) {
        (void)native_diag_stop(subject, 0);
    }
    fprintf(stderr, "boot-missing: %s\n", subject);
    fflush(stderr);
    _Exit(78);
}

void n64c_system_bind(const N64cSystemGlobals *globals, u32 tv_type, u32 reset_type, u32 memory_size)
{
    if (!globals) {
        stop("globals");
    }
    if (state.initialized) {
        stop("already-bound");
    }
    if (!globals->initialized) {
        stop("global-initialized");
    }
    if (!globals->tv_type) {
        stop("global-tv_type");
    }
    if (!globals->reset_type) {
        stop("global-reset_type");
    }
    if (!globals->memory_size) {
        stop("global-memory_size");
    }
    if (!globals->video_clock) {
        stop("global-video_clock");
    }
    if (!globals->clock_rate) {
        stop("global-clock_rate");
    }
    if (!globals->nmi_buffer) {
        stop("global-nmi_buffer");
    }
    if (!globals->rom_base) {
        stop("global-rom_base");
    }
    if (tv_type > 2) {
        stop("tv-type");
    }
    if (reset_type > 1) {
        stop("reset-type");
    }
    if (memory_size != 0x400000u && memory_size != 0x800000u) {
        stop("memory-size");
    }

    state = *globals;
    *state.tv_type = tv_type;
    *state.reset_type = reset_type;
    *state.memory_size = memory_size;
    *state.rom_base = N64C_BOOT_ROM_BASE;
}

/* The IPL3 boot copy, the console's own boot: ROM 0x1000.. (1 MiB) to the header entry point's physical address, before
 * the game runs. The port runs that code natively and never executes the copy, but on the console the bytes sit in RDRAM
 * until the game overwrites them, and a read of memory the game never wrote sees them. So this is the console's boot state,
 * kept in the shipped game as it is on hardware, and not a test aid. Words are stored in host order like all guest RAM (the
 * ROM is big-endian). */
int n64c_system_ipl3_copy(u8 *ram, u32 ram_bytes, const u8 *rom, u32 rom_bytes)
{
    if (!ram || !rom || rom_bytes < N64C_IPL3_ROM_START) {
        return -1;
    }
    u32 entry = ((u32)rom[8] << 24) | ((u32)rom[9] << 16) | ((u32)rom[10] << 8) | rom[11];
    if (entry < 0x80000000u || entry >= 0xA0000000u) {
        return -1;
    }
    u32 physical = entry & 0x1FFFFFFFu;
    if ((physical & 3) || physical > ram_bytes || ram_bytes - physical < N64C_IPL3_COPY_BYTES) {
        return -1;
    }
    u32 available = rom_bytes - N64C_IPL3_ROM_START;
    if (available > N64C_IPL3_COPY_BYTES) {
        available = N64C_IPL3_COPY_BYTES;
    }
    available &= ~3u;
    const u8 *source = rom + N64C_IPL3_ROM_START;
    for (u32 at = 0; at < available; at += 4) {
        u32 word = ((u32)source[at] << 24) | ((u32)source[at + 1] << 16) | ((u32)source[at + 2] << 8) | source[at + 3];
        memcpy(ram + physical + at, &word, 4);
    }
    return 0;
}
/* Register contract:
 * ultra64.ca/files/documentation/online-manuals/man-v5-2/allman52/n64man/os/osGetFpcCsr.htm
 * arch/mips/include/asm/mipsregs.h: FPU_CSR_RM/ALL_E/FS.
 * Host FPU state is the only store; pthread context switches preserve it.
 * This is intentionally not an emulation of MIPS instruction status/condition. */
#if NATIVE_FPU && !NATIVE_FPCR
static const int rounding[] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
#if !N64C_FPU_SOFT_TRAPS || NATIVE_SSE
static const int exceptions[] = {FE_INEXACT, FE_UNDERFLOW, FE_OVERFLOW, FE_DIVBYZERO, FE_INVALID};
#endif
#endif

u32 n64c_fpu_get_control(void)
{
#if NATIVE_FPCR
#if !N64C_FPU_SOFT_TRAPS
    if (fetestexcept(FE_ALL_EXCEPT)) stop("FPU-status");
#endif
    u32 control;
    const char *failed=n64c_fpcr_get_control(&control);
    if (failed) stop(failed);
    return control;
#elif NATIVE_FPU
#if !N64C_FPU_SOFT_TRAPS
    if (fetestexcept(FE_ALL_EXCEPT)) stop("FPU-status");
#endif
    u32 result=0;
    int mode=fegetround(), enabled=fegetexcept();
#if !NATIVE_SSE
    if (enabled<0) enabled=0; /* no trap control on this CPU: nothing is enabled */
#endif
    unsigned i;
    for (i=0;i<4 && rounding[i]!=mode;i++) {}
    if (i==4 || enabled<0) stop("FPU-control");
    result=i;
#if N64C_FPU_SOFT_TRAPS
    /* Hardware FP traps stay masked while guest enable bits live in soft_trap_enables. */
    if (enabled!=0) stop("FPU-trap-mismatch");
    result |= soft_trap_enables;
#else
    for (i=0;i<5;i++) if (enabled & exceptions[i]) result |= 1u<<(7+i);
#endif
#if NATIVE_SSE
    unsigned csr=_mm_getcsr();
    /* Original units use SSE arithmetic. Reject disagreement with x87 control
     * rather than silently reporting whichever control register was read first. */
    static const unsigned sse_rounding[]={0,3,2,1};
    if (((csr>>13)&3u)!=sse_rounding[result&3u])
        stop("FPU-rounding-mismatch");
    static const unsigned sse_exception_bits[]={5,4,3,2,0};
    for (i=0;i<5;i++)
        if (((csr>>(7+sse_exception_bits[i]))&1u)==!!(enabled & exceptions[i]))
            stop("FPU-trap-mismatch");
    unsigned flush=csr & ((1u<<15)|(1u<<6));
    if (flush && flush!=((1u<<15)|(1u<<6))) stop("FPU-flush-mismatch");
    if (flush) result |= 1u<<24;
#endif
    return result;
#else
    stop("FPU-platform");
#endif
}

u32 n64c_fpu_set_control(u32 control)
{
#if NATIVE_FPCR
#if !N64C_FPU_SOFT_TRAPS
    if (fetestexcept(FE_ALL_EXCEPT)) stop("FPU-status");
#endif
    u32 previous;
    const char *failed=n64c_fpcr_set_control(control,&previous);
    if (failed) stop(failed);
    return previous;
#elif NATIVE_FPU
    if (control & ~0x01000f83u) stop("FPU-unsupported-bits");
    u32 previous=n64c_fpu_get_control();
#if N64C_FPU_SOFT_TRAPS
    /* Keep hardware FP traps masked (never call feenableexcept): builds without trapping math allow
     * speculative float operations before guards. Guest trap enable bits stay in soft_trap_enables. */
    if (fedisableexcept(FE_ALL_EXCEPT)<0 || fesetround(rounding[control&3u])!=0) stop("FPU-control");
    soft_trap_enables=control & (0x1Fu<<7);
#else
    int enabled=0;
    for (unsigned i=0;i<5;i++) if (control & (1u<<(7+i))) enabled |= exceptions[i];
    if (fedisableexcept(FE_ALL_EXCEPT)<0 || fesetround(rounding[control&3u])!=0 ||
        (enabled && feenableexcept(enabled)<0)) stop("FPU-control");
#endif
#if NATIVE_SSE
    unsigned csr=_mm_getcsr() & ~((1u<<15)|(1u<<6));
    if (control & (1u<<24)) csr |= (1u<<15)|(1u<<6);
    _mm_setcsr(csr);
#else
    if (control & (1u<<24)) stop("FPU-flush"); /* flush-to-zero has no host mapping here */
#endif
    return previous;
#else
    (void)control;
    stop("FPU-platform");
#endif
}

/* Each new guest thread starts with the documented OS FPU defaults,
 * independently of its creator's current controls or pending IEEE flags.
 * This touches only the calling host thread, not the saved host environment. */
static void (*volatile thread_arm)(void);
void n64c_system_set_thread_arm(void (*arm)(void)) { thread_arm = arm; }

void n64c_fpu_thread_start(void)
{
    void (*const arm)(void) = thread_arm;
    if (arm) arm(); /* every guest thread starts here: its alternate stack for a stack overflow report */
    if (NATIVE_LINKED(n64c_memory_thread_arm)) n64c_memory_thread_arm(); /* pre-allocate thread-local fault storage before any TLB or MMIO SIGSEGV */
#if NATIVE_FPU
#if !NATIVE_FPCR && N64C_FPU_SOFT_TRAPS
    soft_trap_enables=0;
#endif
    if (fedisableexcept(FE_ALL_EXCEPT)<0 || feclearexcept(FE_ALL_EXCEPT)!=0 ||
        fesetround(FE_TONEAREST)!=0) stop("FPU-control");
#if NATIVE_SSE
    /* Normalize the host flush pair before importing the initial OS mode. */
    _mm_setcsr(_mm_getcsr() & ~((1u<<15)|(1u<<6)));
#endif
    (void)n64c_fpu_set_control(0x01000800u);
#else
    stop("FPU-platform");
#endif
}

void n64c_system_initialize(void)
{
    if (!state.initialized) stop("globals");
    u32 clock;
    if (osPiReadIo(4,&clock)!=0) stop("ROM-clock");
    clock &= ~15u;
    if (!clock) clock=62500000u;
    /* The scheduler's virtual ticks are CPU-counter ticks. Refuse a different
     * rate until that clock contract can represent it consistently. */
    u64 counter=(u64)clock*3u/4u;
    if (counter!=OS_CPU_COUNTER) stop("counter-rate");
    if (*state.tv_type>2 || *state.reset_type>1) stop("boot-values");
#if NATIVE_FPU
    if (!environment_saved) {
        if (fegetenv(&host_environment)!=0) stop("FPU-save");
        environment_saved=1;
    }
    n64c_fpu_thread_start();
#else
    stop("FPU-platform");
#endif
    static const u32 video_clocks[]={49656530u,48681812u,48628316u};
    *state.clock_rate=counter;
    *state.video_clock=video_clocks[*state.tv_type];
    if (!*state.reset_type) memset(state.nmi_buffer,0,64);
    *state.initialized=1;
}

/* ISO C sprintf contract, implemented by the host C library. The boot is i386,
 * so the caller and host agree on pointer, long and varargs widths. */
s32 n64c_sprintf(char *buffer, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vsprintf(buffer, format, args);
    va_end(args);
    return count;
}

/* Rounds to nearest, as the host conversion does. */
f64 n64c_floatdidf(s64 value) { return (f64)value; }
#if defined(RAGE_DECOMP_TRACE) && defined(__i386__)
/* The calls recorder reads the three arguments from this function's own cdecl frame. */
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((noipa))
#else
__attribute__((noinline))
#endif
#endif
void *n64c_copy_bytes(void *destination, const void *source, s32 count)
{
    u8 *out = destination;
    const u8 *in = source;
    for (s32 left = count; left != 0; left--) *out++ = *in++;
    return destination;
}
s32 n64c_string_length(const u8 *string)
{
    const u8 *end = string;
    while (*end) end++;
    return (s32)(end - string);
}
/* The callback form of the same formatting contract (ISO C vsnprintf): the text is formatted once and handed to
 * the emit callback in one span; the callback returns the next output position, NULL meaning it refused the
 * span. Result: characters formatted, or -1 when the callback refused. */
s32 n64c_printf(void *(*emit)(void *, const void *, s32), void *target, const char *format, va_list args)
{
    char small[512];
    char *text = small;
    va_list again;
    va_copy(again, args);
    int count = vsnprintf(small, sizeof small, format, again);
    va_end(again);
    if (count >= (int)sizeof small) {
        text = malloc((size_t)count + 1);
        if (!text) return -1;
        vsnprintf(text, (size_t)count + 1, format, args);
    }
    if (count > 0 && !emit(target, text, count)) count = -1;
    if (text != small) free(text);
    return count;
}
/* The emit callback sprintf-style callers pass: copy the span, return the position after it. */
void *n64c_printf_copy(void *destination, const void *source, s32 count)
{
    return (char *)n64c_copy_bytes(destination, source, count) + count;
}
/* First byte equal to value in a zero-terminated string; the terminator itself when value is 0; NULL otherwise. */
u8 *n64c_string_find(u8 *string, u8 value)
{
    while (*string != value) {
        if (!*string) return NULL;
        string++;
    }
    return string;
}
static void *dev_handler;
void n64c_dev_handler_set(void *handler) { dev_handler = handler; }
void *n64c_dev_handler(void) { return dev_handler; }

/* The guest runs with trap-enabled floating point (osSetFpcCsr). Code of the host (the renderer, a graphics driver, the audio
 * backend) computes with values that set invalid-operation flags harmlessly: it runs with the traps masked, as the N64's
 * RSP and RDP never see the CPU's FCSR. Every x86 build (Linux and Windows) masks them where host code is called. */
#if NATIVE_FPCR
/* The enables the core keeps are cleared while host code runs; the flags host code raised are cleared before they return. */
int n64c_fp_traps_mask(void) { return (int)n64c_fpcr_traps_mask(); }
void n64c_fp_traps_restore(int saved)
{
    (void)feclearexcept(FE_ALL_EXCEPT);
    n64c_fpcr_traps_restore((u32)saved);
}
#elif NATIVE_SSE && N64C_FPU_SOFT_TRAPS
/* Hardware FP traps stay masked on soft-trap builds; mask ensures both registers stay masked and saves rounding and
 * FTZ/DAZ with trap masks forced on so restore puts guest control back without ever unmasking traps. */
int n64c_fp_traps_mask(void)
{
    unsigned short word;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    const unsigned csr=_mm_getcsr();
    const unsigned masked_csr=csr | (0x3Fu<<7);
    const unsigned short masked_word=(unsigned short)(word | 0x3Fu);
    if (masked_csr!=csr || masked_word!=word) {
        __asm__ volatile("fnclex");
        _mm_setcsr(masked_csr & ~0x3Fu);
        __asm__ volatile("fldcw %0" : : "m"(masked_word));
    }
    return (int)((masked_csr & 0xFFFFu) | ((unsigned)masked_word<<16));
}
void n64c_fp_traps_restore(int saved)
{
    const unsigned csr=_mm_getcsr();
    const unsigned short word=(unsigned short)(((unsigned)saved>>16) | 0x3Fu);
    __asm__ volatile("fnclex");
    _mm_setcsr((csr & ~0xFFFFu) | (((unsigned)saved & 0xFFC0u) | (0x3Fu<<7)));
    __asm__ volatile("fldcw %0" : : "m"(word));
}
#elif NATIVE_SSE
/* The saved state is the low 16 bits of MXCSR and the x87 control word, packed: restore puts both back exactly. */
int n64c_fp_traps_mask(void)
{
    unsigned short word;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    const unsigned csr=_mm_getcsr();
    if ((csr & (0x3Fu<<7))!=(0x3Fu<<7) || (word & 0x3Fu)!=0x3Fu) {
        __asm__ volatile("fnclex");
        _mm_setcsr((csr | (0x3Fu<<7)) & ~0x3Fu);
        const unsigned short masked=(unsigned short)(word | 0x3Fu);
        __asm__ volatile("fldcw %0" : : "m"(masked));
    }
    return (int)((csr & 0xFFFFu) | ((unsigned)word<<16));
}
void n64c_fp_traps_restore(int saved)
{
    const unsigned csr=_mm_getcsr();
    const unsigned short word=(unsigned short)((unsigned)saved>>16);
    __asm__ volatile("fnclex");
    _mm_setcsr((csr & ~0xFFFFu) | ((unsigned)saved & 0xFFC0u)); /* control bits back, the flags raised meanwhile cleared */
    __asm__ volatile("fldcw %0" : : "m"(word));
}
#elif NATIVE_FPU && N64C_FPU_SOFT_TRAPS
int n64c_fp_traps_mask(void)
{
    if (fegetexcept()>0) (void)fedisableexcept(FE_ALL_EXCEPT);
    return 0;
}
void n64c_fp_traps_restore(int enabled)
{
    (void)enabled;
    (void)feclearexcept(FE_ALL_EXCEPT);
}
#elif NATIVE_FPU && defined(__ANDROID__)
int n64c_fp_traps_mask(void)
{
    const int enabled=fegetexcept();
    if (enabled>0) (void)fedisableexcept(FE_ALL_EXCEPT);
    return enabled;
}
void n64c_fp_traps_restore(int enabled)
{
    if (enabled>0) {
        (void)feclearexcept(FE_ALL_EXCEPT);
        (void)feenableexcept(enabled);
    }
}
#else
int n64c_fp_traps_mask(void) { return 0; }
void n64c_fp_traps_restore(int enabled) { (void)enabled; }
#endif

/* libultra __assert. The cartridge's body is empty ("jr ra; nop"), checked in the ROM of every version: us 0xBB780,
 * us-rev1 0xC0940, eu 0xBBAF0, eu-x 0xBBB30, de 0xBB850. A failed assert of the audio library therefore returns and
 * the game runs on, in the original and in both editions here. The only addition is one log line with what the
 * original threw away; nothing the simulation reads changes. */
void n64c_assert(const char *expression, const char *file, s32 line)
{
    fprintf(stderr, "assert: %s, file %s, line %d\n", expression ? expression : "(null)", file ? file : "(null)", (int)line);
    fflush(stderr);
}
