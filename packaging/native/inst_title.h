/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_TITLE_H
#define INST_TITLE_H
/* The title image the setup wizard shows: texture 0 of the menu resource archive that sits at the start of the
 * graphics slice (ROM 0x200000) of every Rage Wars version. The archive header gives the texture table (word 0)
 * and the image block (word 16), and the same shape reads in all five versions. The picture is 8 bit colour
 * indexed with a 5551 palette. Nothing is written to disk. */
#include <stddef.h>
#include <stdint.h>

#define INST_TITLE_MAX 1024

/* Decodes into a malloc'd w*h*4 byte RGBA buffer (alpha 255), freed by the caller.
 * rom is the normalised big-endian image. Returns NULL when the ROM holds no such picture. */
uint8_t *inst_title_decode(const uint8_t *rom, size_t size, int *width, int *height);

#endif
