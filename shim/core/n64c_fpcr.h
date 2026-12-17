/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest's FCSR control word on an AArch64 FPCR.
 * Register contracts:
 * MIPS FCSR: ultra64.ca osGetFpcCsr, arch/mips/include/asm/mipsregs.h FPU_CSR_RM (bits 0..1), the five enables
 *   (bits 7..11: inexact, underflow, overflow, divide by zero, invalid) and FPU_CSR_FS (bit 24).
 * AArch64 FPCR: Arm Architecture Reference Manual, FPCR. IOE 8, DZE 9, OFE 10, UFE 11, IXE 12, IDE 15, FZ16 19,
 *   RMode 22..23 (nearest, plus infinity, minus infinity, zero), FZ 24, DN 25, AHP 26.
 * Rounding and flush to zero map one to one. Trap enables are optional in the architecture: a core without trapping
 * reads them back as zero. Every write is a probe: the register is read back. An enable the core keeps traps as on
 * x86. An enable the core drops stays in the guest's word, so the game reads back what it wrote, and is named once in
 * the log. The register is reached through a port so that a test stands in for the hardware. */
#ifndef N64C_FPCR_H
#define N64C_FPCR_H
#include "../n64c_os.h"

typedef struct {
    u64 (*read)(void);
    void (*write)(u64 value);
} N64cFpcrPort;

/* The port in use. The default is the CPU's own FPCR on an AArch64 host and none elsewhere; NULL restores it. */
void n64c_fpcr_port_set(const N64cFpcrPort *port);
/* Each returns NULL on success, else the stop subject the caller names (n64c_system.c prefixes "system-"). */
const char *n64c_fpcr_get_control(u32 *control);
const char *n64c_fpcr_set_control(u32 control, u32 *previous);
/* Host code runs with the trap enables the core keeps cleared; the returned FPCR goes back to restore. */
u32 n64c_fpcr_traps_mask(void);
void n64c_fpcr_traps_restore(u32 saved);

#endif
