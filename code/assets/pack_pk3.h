/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Read-only uncompressed STORE-mode .pk3 (ZIP) reader backed by mmap or pread.
 *
 * Designed for zero decompression CPU and low RAM (~1.7 MiB for 21k entries) on Raspberry Pi Zero 2 W
 * and desktop/mobile platforms. Entries are indexed once at open from the ZIP Central Directory into a
 * sorted compact table plus an FNV-1a open-addressing hash table for O(1) lookup and O(log N) prefix listing.
 */
#ifndef PACK_PK3_H
#define PACK_PK3_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/fs.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Pack_Pk3 Pack_Pk3;

/**
 * Opens an uncompressed STORE-mode .pk3 archive using mmap where available (falling back to pread).
 * Refuses encrypted, zip64, compressed (method != 0), or malformed archives.
 * @param path Filesystem path to the .pk3 file.
 * @param error Optional buffer receiving a short failure message.
 * @param error_cap Capacity of error buffer.
 * @return Open archive handle, or nullptr on failure.
 */
Pack_Pk3 *Pack_Pk3Open(const char *path, char *error, size_t error_cap);

/**
 * Opens an uncompressed STORE-mode .pk3 archive forcing on-demand pread I/O (no mmap).
 * Useful for low-address-space targets and testing the pread path directly.
 * @param path Filesystem path to the .pk3 file.
 * @param error Optional buffer receiving a short failure message.
 * @param error_cap Capacity of error buffer.
 * @return Open archive handle, or nullptr on failure.
 */
Pack_Pk3 *Pack_Pk3OpenPread(const char *path, char *error, size_t error_cap);

/**
 * Closes the archive, unmaps memory if mapped, and frees the index. Safe on nullptr.
 * @param pk3 Archive handle.
 */
void Pack_Pk3Close(Pack_Pk3 *pk3);

/**
 * Returns true if the archive is currently memory-mapped via mmap.
 * @param pk3 Archive handle.
 * @return true when mapped, false when using pread/file I/O.
 */
bool Pack_Pk3IsMapped(const Pack_Pk3 *pk3);

/**
 * Returns the number of file entries in the archive.
 * @param pk3 Archive handle.
 * @return Entry count.
 */
size_t Pack_Pk3Count(const Pack_Pk3 *pk3);

/**
 * Returns the relative entry path at index (sorted lexicographically).
 * @param pk3 Archive handle.
 * @param index Entry index below Pack_Pk3Count.
 * @return NUL-terminated path string, or nullptr if out of range.
 */
const char *Pack_Pk3Name(const Pack_Pk3 *pk3, size_t index);

/**
 * Tests whether a file entry exists in the archive (O(1) hash lookup).
 * @param pk3 Archive handle.
 * @param rel_path Pack-relative path (no leading slash).
 * @return true when present.
 */
bool Pack_Pk3Exists(const Pack_Pk3 *pk3, const char *rel_path);

/**
 * Tests whether any entry lives strictly under rel_dir ("" for archive root).
 * @param pk3 Archive handle.
 * @param rel_dir Relative directory path without leading or trailing slash, or "".
 * @return true when at least one entry exists inside rel_dir.
 */
bool Pack_Pk3HasDir(const Pack_Pk3 *pk3, const char *rel_dir);

/**
 * Reads one entry into a newly allocated heap buffer with one extra trailing NUL byte.
 * Caller releases the buffer with free() / motech_vfs_free().
 * @param pk3 Archive handle.
 * @param rel_path Pack-relative path.
 * @param max_bytes Maximum accepted byte size.
 * @param data Receives heap buffer on MOTECH_OK.
 * @param size Receives entry byte length on MOTECH_OK.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_FORMAT, MOTECH_ERR_NOMEM, or MOTECH_ERR_IO.
 */
int Pack_Pk3Read(const Pack_Pk3 *pk3, const char *rel_path, size_t max_bytes, void **data, size_t *size);

/**
 * Lists unique immediate child names (files and virtual subdirectories) under rel_dir ("" for root).
 * @param pk3 Archive handle.
 * @param rel_dir Relative directory path (no leading/trailing slash), or "".
 * @param fn Callback receiving each child name.
 * @param user Opaque callback context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument or a directory path too long, or the nonzero status
 * returned by fn.
 */
int Pack_Pk3ListDir(const Pack_Pk3 *pk3, const char *rel_dir, MoTechFsNameFn fn, void *user);

/**
 * Verifies every entry in the archive: local file header signature, bounds, and IEEE CRC-32 checksum.
 * @param pk3 Archive handle.
 * @param error Optional failure detail buffer.
 * @param error_cap Capacity of error buffer.
 * @return MOTECH_OK when all entries verify, or a negative MoTechStatus on corruption.
 */
int Pack_Pk3Verify(const Pack_Pk3 *pk3, char *error, size_t error_cap);

#ifdef __cplusplus
}
#endif

#endif
