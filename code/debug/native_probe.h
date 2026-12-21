/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Probes: the points where a test rig watches the game. A probe is a function pointer the product leaves NULL. Only a debug
 * unit (native_debug.h) sets one, so the game and the shim run the same code with or without a rig and a product binary holds
 * no rig code. */
#ifndef NATIVE_PROBE_H
#define NATIVE_PROBE_H
#ifdef __cplusplus
extern "C" {
#endif
/* The ammo a weapon slot of the local player holds, called when the heads up counter of that slot changes. */
typedef void (*NativeAmmoProbe)(int slot, int count);
extern NativeAmmoProbe native_ammo_probe;
#define NATIVE_AMMO_PROBE(slot, count) \
    do { \
        if (native_ammo_probe) native_ammo_probe((slot), (count)); \
    } while (0)

/* The frame rate the heads up counter shows, in whole frames a second. The product measures it on the wall clock. A rig
 * replaying a movie sets one that answers a fixed rate, so the digits the game draws, and with them the display list it
 * builds, do not change with the machine. */
typedef int (*NativeRateSource)(void);
extern NativeRateSource native_rate_source;

/* The guest's TLB model, called as an entry is mapped (map 1: the page mask, the virtual address and the two physical pages) or
 * unmapped (map 0: only the index is meant). */
typedef void (*NativeTlbProbe)(int map, int index, unsigned page_mask, const void *vaddr, unsigned even, unsigned odd);
extern NativeTlbProbe native_tlb_probe;
#define NATIVE_TLB_PROBE(map, index, page_mask, vaddr, even, odd) \
    do { \
        if (native_tlb_probe) native_tlb_probe((map), (index), (page_mask), (vaddr), (even), (odd)); \
    } while (0)

/* A DMA from the cartridge cut a typed field: the field's kind (a type letter, "rnc" or "image"), its ROM offset and width, the
 * bytes of it the DMA delivered (from, to), the DMA's cartridge address and the host address of the field. */
typedef void (*NativePiCutProbe)(const char *field, unsigned rom, unsigned width, unsigned from, unsigned to, unsigned dma,
                               unsigned host);
extern NativePiCutProbe native_pi_cut_probe;

/* A DMA reached a blob of the cartridge that nothing types, so it has no byte order. The product stops the run naming the
 * blob. A probe answers nonzero to have the DMA served raw instead, a run that lists every such blob. */
typedef int (*NativeUntypedProbe)(const char *blob, unsigned rom);
extern NativeUntypedProbe native_untyped_probe;

/* The game called a function the build does not link. The product ends the run naming it. A probe answers nonzero to have the
 * call return 0, a run that lists every stub the match reaches. */
typedef int (*NativeMissingProbe)(const char *symbol);
extern NativeMissingProbe native_missing_probe;
#ifdef __cplusplus
}
#endif
#endif
