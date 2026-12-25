/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared helpers of the packaging determinism suite. A failed check ends the process. */
#ifndef PACKAGING_DET_H
#define PACKAGING_DET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DET_PATH 4096

#define CHECK(condition) ((condition) ? (void)0 : det_fail(#condition, __FILE__, __LINE__))

[[noreturn]] void det_fail(const char *text, const char *file, int line);

/* Adds "<name> <size> <sha256>" to the report that the two poisoned runs must agree on. */
void det_note(const char *name, const void *data, size_t size);
void det_note_text(const char *name, const char *text);
void det_note_number(const char *name, unsigned long long value);

/* The fill byte of this run, and a stack region overwritten with it. */
uint8_t det_fill(void);
void det_poison_stack(void);
/* A malloc'd block of the fill byte. */
void *det_poisoned(size_t size);

/* "<work>/<name>" in one of a few rotating buffers. */
const char *det_path(const char *name);
void det_write_file(const char *path, const void *data, size_t size);
/* The whole file, malloc'd; NULL when it cannot be opened. */
uint8_t *det_read_file(const char *path, size_t *size);
bool det_exists(const char *path);
void det_remove_tree(const char *path);

void det_le16(uint8_t *out, unsigned value);
void det_le32(uint8_t *out, uint32_t value);
void det_be32(uint8_t *out, uint32_t value);
/* Bitwise CRC-32 and Adler-32, written apart from the code under test. */
uint32_t det_crc32(const uint8_t *data, size_t size);
uint32_t det_adler32(const uint8_t *data, size_t size);

/* A zlib stream with one dynamic Huffman block, made once with zlib -9. It unpacks to 24 rows of a
 * filter byte 0 and 40 gray pixels, pixel (x, y) being det_dynamic_pixel. */
#define DET_DYNAMIC_WIDTH 40u
#define DET_DYNAMIC_HEIGHT 24u
#define DET_DYNAMIC_RAW ((DET_DYNAMIC_WIDTH + 1u) * DET_DYNAMIC_HEIGHT)
extern const uint8_t det_dynamic_zlib[];
extern const size_t det_dynamic_zlib_size;
uint8_t det_dynamic_pixel(unsigned x, unsigned y);

void det_zip_area(void);
void det_rom_area(void);
void det_png_area(void);
void det_icon_area(void);
void det_manifest_area(void);
void det_layout_area(void);

#endif
