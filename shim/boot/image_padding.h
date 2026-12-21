/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_BOOT_IMAGE_PADDING_H
#define NATIVE_BOOT_IMAGE_PADDING_H
#include <stdint.h>
#include <string.h>

/* IPL3 leaves words in host order. A native object can end before the end of
 * its last word (or start inside its first). Restore those boundary words from
 * the cartridge before placing ANY objects, so uncovered bytes retain their
 * original values and adjacent native objects are still written exactly once.
 * ram starts at physical zero; rom starts at the validated IPL3 source span. */
static inline void native_boot_restore_edges(unsigned char *ram, const unsigned char *rom,
                                            uint32_t start, uint32_t bytes,
                                            uint32_t first, uint32_t size)
{
    uint32_t edges[2] = {first, first + size};
    for (size_t edge = 0; edge < 2; ++edge) {
        uint32_t at = edges[edge];
        if ((at & 3u) && at >= start && at - start < bytes) {
            at &= ~3u;
            memcpy(ram + at, rom + at - start, 4);
        }
    }
}

static inline void native_boot_image_padding(unsigned char *ram, const unsigned char *rom,
                                           uint32_t start, uint32_t bytes)
{
    for (size_t i = 0; i < native_boot_image_count; ++i) {
        const NativeBootImage *part = &native_boot_image[i];
        native_boot_restore_edges(ram, rom, start, bytes, part->ram & 0x1fffffffu, part->bytes);
    }
}
#endif
