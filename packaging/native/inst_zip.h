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

#ifdef __cplusplus
}
#endif

#endif
