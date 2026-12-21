/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Plain reads of the cartridge image base/rom.z64 and the RNC stream decoder.
 *
 * The importer keeps the verified big-endian cartridge image as one plain file in the base pack. This module
 * opens that file through the MoTech virtual file system and serves byte ranges and RNC streams from it. There
 * is no DMA emulation, no byte order fix up and no overlay: a read returns the bytes that are in the file or a
 * MoTechStatus that says why it could not.
 */
#ifndef PACK_CART_H
#define PACK_CART_H

#include <stddef.h>
#include <stdint.h>

#include "motech/pack.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The cartridge image inside the base pack, relative to the pack root. */
#define PACK_CART_FILE "rom.z64"
/** The largest cartridge image the reader opens. */
#define PACK_CART_MAX_BYTES (64u << 20)
/** Bytes of an RNC stream header: magic, method, sizes, two CRC-16, leeway and chunk count. */
#define PACK_RNC_HEADER_BYTES 18u
/** The largest unpacked size an RNC stream may declare. */
#define PACK_RNC_MAX_UNPACKED (64u << 20)

/**
 * Opens the cartridge image that the virtual file system resolves for base/rom.z64.
 * @param vfs Mounted virtual file system, the topmost layer that holds the file wins.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null vfs, MOTECH_ERR_NOT_FOUND when no layer holds the file,
 * MOTECH_ERR_IO when it cannot be read and MOTECH_ERR_FORMAT when it is empty or over PACK_CART_MAX_BYTES.
 */
int Pack_CartOpen(const MoTechVfs *vfs);

/**
 * Closes the cartridge image. Closing when none is open does nothing.
 */
void Pack_CartClose(void);

/**
 * Gives the size of the open cartridge image.
 * @return Bytes in the image, 0 when none is open.
 */
size_t Pack_CartSize(void);

/**
 * Reads a byte range of the cartridge image.
 * @param offset First byte of the range.
 * @param out Receives exactly bytes bytes.
 * @param bytes Length of the range.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when no image is open, MOTECH_ERR_INVALID for a null buffer,
 * MOTECH_ERR_FORMAT when the range passes the end of the image and MOTECH_ERR_IO for a failed read.
 */
int Pack_CartRead(uint32_t offset, void *out, size_t bytes);

/**
 * Reads the RNC stream that starts at an offset of the cartridge image and unpacks it.
 * @param offset First byte of the stream header.
 * @param out Receives a malloc'd buffer of the unpacked bytes, freed by the caller.
 * @param size Receives the unpacked size.
 * @return MOTECH_OK or the status of Pack_CartRead, MOTECH_ERR_FORMAT for a bad header, a CRC mismatch or a
 * corrupt stream and MOTECH_ERR_NOMEM when memory is gone. Nothing is allocated on failure.
 */
int Pack_CartReadStream(uint32_t offset, uint8_t **out, size_t *size);

/**
 * Unpacks one whole RNC stream that lies inside a buffer.
 * @param stream The 18 byte big-endian header followed by the packed bytes.
 * @param length Readable bytes at stream.
 * @param dst Receives the unpacked bytes.
 * @param unpacked_size Size of dst, which must equal the size the header declares.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for null arguments and MOTECH_ERR_FORMAT for any malformed header, size
 * mismatch, CRC mismatch or corrupt stream.
 */
int Pack_RncUnpack(const void *stream, size_t length, void *dst, uint32_t unpacked_size);

/**
 * Computes the CRC-16 the RNC header uses (reflected polynomial 0xA001, initial value 0).
 * @param data The bytes.
 * @param size Their count.
 * @return The checksum.
 */
uint16_t Pack_RncCrc16(const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
