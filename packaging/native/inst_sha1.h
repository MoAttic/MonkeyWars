/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SHA1_H
#define INST_SHA1_H

#include <stddef.h>

/* Cartridge catalogue identity. SHA-256 also has to match before accepting a dump. */
void inst_sha1(const void *data, size_t size, char output[41]);

#endif
