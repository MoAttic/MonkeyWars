/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_SYSTEM_H
#define N64C_SYSTEM_H
#include <stdarg.h>
#include "../n64c_os.h"
/* SDK-owned state lives in the original bound memory, not a second store. bind seeds the boot words IPL3 leaves
 * at 0x80000300 the way the recomp's boot does: osTvType, osRomBase, osResetType and osMemSize. */
typedef struct {
    u32 *initialized, *tv_type, *reset_type, *memory_size, *video_clock;
    u64 *clock_rate;
    u8 *nmi_buffer; /* exactly 64 bytes, preserved on warm reset */
    u32 *rom_base; /* osRomBase: the PI cartridge base IPL3 stores (KSEG1 0xB0000000) */
} N64cSystemGlobals;
#define N64C_BOOT_ROM_BASE 0xB0000000u /* PI domain 1 address 2 (cartridge ROM) through KSEG1 */
/* Invalid bindings stop with a field-specific system diagnostic (exit 78). */
void n64c_system_bind(const N64cSystemGlobals *globals, u32 tv_type, u32 reset_type, u32 memory_size);
#define N64C_IPL3_ROM_START 0x1000u /* the first ROM byte past the header and IPL3 */
#define N64C_IPL3_COPY_BYTES 0x100000u /* IPL3 copies 1 MiB to the header entry point */
/* The IPL3 boot copy into RDRAM, host-order words; -1 when the header entry or the RAM cannot hold it. */
int n64c_system_ipl3_copy(u8 *ram, u32 ram_bytes, const u8 *rom, u32 rom_bytes);
void n64c_system_initialize(void);
void n64c_system_reset(void);
void n64c_fpu_thread_start(void); /* worker entry: fresh OS FPU mode */
/* The crash handler's per-thread arm (Sys_CrashArmThread: the alternate stack a stack overflow report needs). Every guest
 * thread calls it in n64c_fpu_thread_start. The player sets it when it installs the handler. NULL: nothing to arm. */
void n64c_system_set_thread_arm(void (*arm)(void));
/* Native control-only FCSR boundary. Rounding, five trap enables and flush
 * mode are supported. Cause/condition/status state has no exact host mapping:
 * dirty host flags or unsupported requested bits stop explicitly, except when
 * N64C_FPU_SOFT_TRAPS is 1 (hardware traps stay masked, guest enables live in
 * a per-thread shadow, and sticky host status flags are ignored). */
u32 n64c_fpu_get_control(void);
u32 n64c_fpu_set_control(u32 control); /* returns the previous control word */

s32 n64c_sprintf(char *buffer, const char *format, ...);
/* Compiler runtime and C library pieces the game links as its own functions. */
f64 n64c_floatdidf(s64 value); /* signed 64-bit integer to double (the compiler runtime conversion) */
void *n64c_copy_bytes(void *destination, const void *source, s32 count); /* forward byte copy, returns destination */
s32 n64c_string_length(const u8 *string);
/* libultra __assert: the cartridge's body is empty in every version, so a failed assert returns; it logs one line. */
void n64c_assert(const char *expression, const char *file, s32 line);
s32 n64c_printf(void *(*emit)(void *, const void *, s32), void *target, const char *format, va_list args);
void *n64c_printf_copy(void *destination, const void *source, s32 count);
u8 *n64c_string_find(u8 *string, u8 value);
/* Mask the floating point traps the guest enabled while host code runs (every x86 build and Android; elsewhere a no-op): the mask returned
 * goes back to n64c_fp_traps_restore. */
int n64c_fp_traps_mask(void);
void n64c_fp_traps_restore(int enabled);
/* The development-cartridge handshake port (host debugger link) does not exist on the host, so the handler
 * a game registers is only remembered and never called. */
void n64c_dev_handler_set(void *handler);
void *n64c_dev_handler(void);

#endif
