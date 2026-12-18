/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_SHA256_H
#define COM_SHA256_H
#include <stddef.h>
#include <stdint.h>
/* SHA-256, lowercase hex including the terminator (65 bytes). */
void Com_SHA256(const void *data, size_t size, char output[65]);

/* The same digest of bytes that arrive in parts: Begin, any number of Update calls, then End. The result equals
 * Com_SHA256 of the parts joined. */
typedef struct {
    uint32_t h[8];
    uint8_t pending[64];
    size_t filled;
    uint64_t total;
} ComSHA256;
void Com_SHA256Begin(ComSHA256 *state);
void Com_SHA256Update(ComSHA256 *state, const void *data, size_t size);
void Com_SHA256End(ComSHA256 *state, char output[65]);
#endif
