/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file DEFS_IMAGE.c
 * @brief Tells whether an address lies in the code or the static data of a loaded program image.
 *
 * A unit of its own: windows.h defines near and far, which the game headers use as field names.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include "ENGINE/DEFS/DEFS_IMAGE.H"
#include <stddef.h>
#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <link.h>
#endif

#ifdef _WIN32
/** Return the page protection of an address inside a loaded image, zero anywhere else. */
static DWORD image_protection(uintptr_t address) {
    MEMORY_BASIC_INFORMATION region;
    if (!VirtualQuery((const void *)address, &region, sizeof region)) return 0;
    if (region.State != MEM_COMMIT || region.Type != MEM_IMAGE) return 0;
    return region.Protect;
}

int Defs_IsAddressInStaticRanges(uintptr_t address) {
    return (image_protection(address) & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY)) != 0;
}

int Defs_IsAddressInCodeRanges(uintptr_t address) {
    return (image_protection(address) & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE
                                         | PAGE_EXECUTE_WRITECOPY)) != 0;
}
#else
/** Return the flags of the loaded segment that holds an address, zero anywhere else. */
static int segment_flags(struct dl_phdr_info *image, size_t size, void *value) {
    uintptr_t address = *(uintptr_t *)value;
    int i;
    (void)size;
    for (i = 0; i < image->dlpi_phnum; ++i) {
        const ElfW(Phdr) *segment = &image->dlpi_phdr[i];
        uintptr_t start = image->dlpi_addr + segment->p_vaddr;
        if (segment->p_type == PT_LOAD && address >= start && address - start < segment->p_memsz)
            return (int)segment->p_flags;
    }
    return 0;
}

int Defs_IsAddressInStaticRanges(uintptr_t address) {
    const unsigned flags = (unsigned)dl_iterate_phdr(segment_flags, &address);
    return (flags & (unsigned)PF_R) != 0U && (flags & (unsigned)PF_X) == 0U;
}

int Defs_IsAddressInCodeRanges(uintptr_t address) {
    return ((unsigned)dl_iterate_phdr(segment_flags, &address) & (unsigned)PF_X) != 0U;
}
#endif
