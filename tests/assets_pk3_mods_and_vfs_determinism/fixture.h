/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Throwaway user trees and a ZIP writer that can also write the damage the .pk3 reader must
 * refuse.
 */
#ifndef ASSETS_VFS_DETERMINISM_FIXTURE_H
#define ASSETS_VFS_DETERMINISM_FIXTURE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/fs.h"

extern int fx_failures;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                          \
            fx_failures++;                                                                         \
        }                                                                                          \
    } while (0)

enum { FX_PATH = 1024, FX_ZIP_CAP = 8192, FX_ZIP_ENTRIES = 16 };

/** One entry of a generated archive. The body is text, the method and flags go into both headers as
 * given. */
typedef struct {
    const char *name;
    const char *body;
    uint16_t method;
    uint16_t flags;
} FxEntry;

typedef struct {
    uint8_t bytes[FX_ZIP_CAP];
    size_t size;
    size_t cd_at;
    size_t eocd_at;
    size_t local_at[FX_ZIP_ENTRIES];
    size_t record_at[FX_ZIP_ENTRIES];
} FxZip;

void fx_zip_build(FxZip *zip, const FxEntry *entries, size_t count);
void fx_put_le16(uint8_t *at, uint32_t value);
void fx_put_le32(uint8_t *at, uint32_t value);

/** Creates a fresh directory below TMPDIR or /tmp. Exits on failure. */
void fx_tree(char root[FX_PATH]);
void fx_drop(const char *root);
/** Writes <root>/<rel>, creating its folders. Exits on failure. */
void fx_put(const char *root, const char *rel, const void *data, size_t size);
void fx_text(const char *root, const char *rel, const char *text);
void fx_pk3(const char *root, const char *rel, const FxEntry *entries, size_t count);
void fx_mkdir(const char *root, const char *rel);
/** Joins root and rel. Exits when the result does not fit. */
void fx_join(char out[FX_PATH], const char *root, const char *rel);

void pk3_suite(void);
void mods_suite(void);
void vfs_suite(void);
/** Compares the transcripts the cells wrote into the folder. */
void matrix_suite(const char *cells);
/** The child of the matrix: poisons with the byte, runs the scenario and writes its transcript to
 * the file. */
void matrix_child(const char *poison, const char *order, const char *transcript_path);

#endif
