/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The zip reader of the ROM importer: a ROM that the player hands over inside one .zip file.
 *
 * It reads the central directory, stored and deflate entries and checks CRC-32. No zip64, no encryption. It is
 * no part of the game's file system: packs and mods are plain folders.
 */
#ifndef INST_ZIP_H
#define INST_ZIP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct InstZip InstZip;

/**
 * Opens a zip file and reads its central directory.
 * @param path The file.
 * @param error Receives a short reason on failure, may be nullptr.
 * @param capacity Size of error.
 * @return The archive, nullptr on failure.
 */
InstZip *inst_zip_open(const char *path, char *error, size_t capacity);

/**
 * Closes an archive.
 * @param zip The archive, may be nullptr.
 */
void inst_zip_close(InstZip *zip);

/**
 * Counts the entries.
 * @param zip The archive.
 * @return The entry count.
 */
size_t inst_zip_count(const InstZip *zip);

/**
 * Names an entry.
 * @param zip The archive.
 * @param index An entry below inst_zip_count.
 * @return The entry name.
 */
const char *inst_zip_name(const InstZip *zip, size_t index);

/**
 * Tells whether an entry is a directory.
 * @param zip The archive.
 * @param index An entry below inst_zip_count.
 * @return true when the name ends with a slash.
 */
bool inst_zip_is_directory(const InstZip *zip, size_t index);

/**
 * Extracts one entry into a heap buffer that ends with one NUL byte.
 * @param zip The archive.
 * @param index An entry below inst_zip_count.
 * @param maximum The largest size the caller accepts.
 * @param size Receives the entry size.
 * @param error Receives a short reason on failure, may be nullptr.
 * @param capacity Size of error.
 * @return The buffer, freed by the caller, nullptr for an entry that is too large, encrypted, of an unsupported
 * method, damaged or whose data does not match its checksum.
 */
void *inst_zip_extract(InstZip *zip, size_t index, size_t maximum, size_t *size, char *error, size_t capacity);

/**
 * Computes the IEEE CRC-32 checksum of a buffer.
 * @param data Bytes to hash (may be nullptr when size is 0).
 * @param size Byte count.
 * @return IEEE CRC-32 checksum.
 */
uint32_t inst_zip_crc32(const void *data, size_t size);

/* ---- Uncompressed STORE-mode .pk3 (ZIP) writer ---- */

typedef struct InstZipWriter InstZipWriter;

/**
 * Opens a new uncompressed STORE-mode ZIP (.pk3) file for streaming writes.
 * Payloads are 8-byte aligned using a standard ZIP extra field for mmap-friendly reading.
 * @param path Destination path (typically a temporary .pk3.tmp renamed atomically on finish).
 * @param error Optional failure reason buffer.
 * @param capacity Capacity of error buffer.
 * @return Writer handle, or nullptr on failure.
 */
InstZipWriter *inst_zip_writer_create(const char *path, char *error, size_t capacity);

/**
 * Appends one uncompressed (STORE method 0) entry to the archive.
 * Rejects duplicate, absolute, backslash, or parent-traversing paths.
 * @param writer Active writer handle.
 * @param name Relative forward-slash entry path (e.g. "textures/ui/logo.png").
 * @param data Entry payload bytes (may be nullptr when size is 0).
 * @param size Payload size in bytes.
 * @return 0 on success, -1 on failure (with errno set).
 */
int inst_zip_writer_add(InstZipWriter *writer, const char *name, const void *data, size_t size);

/**
 * Returns the number of entries added to the writer so far.
 * @param writer Active writer handle.
 * @return Entry count.
 */
size_t inst_zip_writer_count(const InstZipWriter *writer);

/**
 * Writes the central directory and end-of-central-directory record, flushes, fsyncs, closes, and frees writer.
 * @param writer Active writer handle (always freed, even on failure).
 * @param error Optional failure reason buffer.
 * @param capacity Capacity of error buffer.
 * @return 0 on success, -1 on failure.
 */
int inst_zip_writer_finish(InstZipWriter *writer, char *error, size_t capacity);

/**
 * Aborts writing, closes and removes the partial file, and frees writer.
 * @param writer Writer handle, may be nullptr.
 */
void inst_zip_writer_abort(InstZipWriter *writer);

#ifdef __cplusplus
}
#endif

#endif
