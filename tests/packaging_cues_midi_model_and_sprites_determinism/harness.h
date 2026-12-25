/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PACKAGING_DETERMINISM_HARNESS_H
#define PACKAGING_DETERMINISM_HARNESS_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);    \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

/* Folds bytes, a number or a string into the digest of this run. */
void fold(const void *bytes, size_t size);
void fold_number(uint64_t value);
void fold_text(const char *text);

/* A heap copy of exactly size bytes, so a read past the end is a sanitizer report. */
uint8_t *exact_copy(const uint8_t *bytes, size_t size);

/* Fills the unused stack below the caller with this run's byte. */
void scribble_stack(void);

/* A growing big endian byte string, for synthetic inputs. */
typedef struct {
    uint8_t *data;
    size_t size, capacity;
} Bytes;

void add(Bytes *out, const void *bytes, size_t size);
void add8(Bytes *out, unsigned value);
void add16(Bytes *out, unsigned value);
void add32(Bytes *out, uint32_t value);
void add_zeros(Bytes *out, size_t size);
void set32(uint8_t *at, uint32_t value);
void bytes_free(Bytes *bytes);

/* A pack {count, count + 1 offsets, sections}, the shape the world and audio slices share. */
Bytes pack_of(const Bytes *sections, size_t count);

/* inst_png_free (packaging/native/inst_png.c) frees an image's rows and not its private chunk, so
 * every read of a PNG that carries one leaks it. Leak checking pauses around just those reads. */
void png_leak_pause(void);
void png_leak_resume(void);

void suite_midi_cues(void);
void suite_sound_bank_cuts(void);
void suite_sound_bank_flips(void);
void suite_model_glb(void);
void suite_sprite_texture(void);
void suite_text_inbox(void);
#endif
