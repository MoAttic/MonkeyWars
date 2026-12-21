/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_DECOMP_BOOT_H
#define NATIVE_DECOMP_BOOT_H
#include <stdbool.h>
#include "n64c_os.h"
#include "../core/n64c_pi.h"
#include "../core/n64c_system.h"
typedef enum {
    NATIVE_BOOT_NO_RECIPE, NATIVE_BOOT_MENU_DIGITS, NATIVE_BOOT_FORMAT_PADDING,
    NATIVE_BOOT_PAK_SENTINEL, NATIVE_BOOT_HEX_LOWER, NATIVE_BOOT_HEX_UPPER,
} NativeBootRecipe;
#define NATIVE_BOOT_ROM_ONLY UINT32_MAX
typedef struct {
    const char *symbol;
    u32 rom, ram, bytes;
    N64cResKind kind;
    const char *fields;
    bool verified_cart;
    u8 *image; /* startup buffer for a resident image sourced at run time */
    NativeBootRecipe recipe;
    u32 raw_prefix_bytes;
} NativeBootLoad;
extern const NativeBootLoad n64c_boot_loads[];
/* Original resident data built from the source's own data units (image.py):
 * bytes at an image offset are copied to physical RDRAM before typed loads. */
typedef struct {
    u32 ram, offset, bytes;
} NativeBootImage;
extern const NativeBootImage n64c_boot_image[];
extern const size_t n64c_boot_image_count;
extern const unsigned char n64c_boot_image_bytes[];
/* Overlay data from the same units, keyed by ROM offset: the PI layer writes these image bytes over every DMA of the
 * range (n64c_pi_register_image), wherever the game puts the overlay. */
typedef struct {
    u32 rom, offset, bytes;
} NativeBootRomImage;
extern const NativeBootRomImage n64c_boot_rom_image[];
extern const size_t n64c_boot_rom_image_count;
extern const size_t n64c_boot_load_count;
/* ROM ranges the game DMAs later: PI byte-order descriptors only (ram is 0, nothing is copied). */
extern const NativeBootLoad n64c_boot_resources[];
extern const size_t n64c_boot_resource_count;
/* RNC streams the decomp's blob facts name (blobs.toml codec rnc1/rnc2): the PI layer serves their headers in host
 * order and types their unpacked bytes by kind/fields (n64c_pi_register_packed; RAW when the manifest gives none). */
extern const NativeBootLoad n64c_boot_packed[];
extern const size_t n64c_boot_packed_count;
extern const u32 n64c_boot_ram_bytes, n64c_boot_video_clock;
extern const u32 n64c_boot_rom_bytes;
extern const N64cSystemGlobals n64c_boot_system;
extern const u32 n64c_boot_tv_type, n64c_boot_reset_type;
int n64c_boot_entry(void);
#endif
