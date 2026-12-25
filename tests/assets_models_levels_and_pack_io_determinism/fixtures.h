/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Synthetic GLB models and STORE .pk3 archives, built in memory. No byte comes from a ROM. */
#ifndef AMLP_FIXTURES_H
#define AMLP_FIXTURES_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_model.h"

enum { FX_GLB_CAP = 8192, FX_BIN_BYTES = 412, FX_ZIP_CAP = 16384 };

/* The glTF JSON of the model: two meshes, three parts, two materials, two bones, every attribute
 * and index width. */
extern const char *const FX_MODEL_JSON;

/* The binary chunk the JSON describes. */
void Fx_ModelBin(uint8_t bin[static FX_BIN_BYTES]);

/* A GLB of a JSON text and a binary chunk. Returns the file size. */
size_t Fx_Glb(uint8_t out[static FX_GLB_CAP], const char *json, const uint8_t *bin,
              size_t bin_size);

/* The model file as it is. Returns the file size. */
size_t Fx_Model(uint8_t out[static FX_GLB_CAP]);

/* The model file with the first needle of the JSON replaced. A needle that is not there fails a
 * check. */
size_t Fx_ModelWith(uint8_t out[static FX_GLB_CAP], const char *needle, const char *replacement);

/* A digest of every parsed field of a model, pointers left out. */
uint64_t Fx_ModelDigest(uint64_t hash, const Pack_Model *model);

/* One entry of an archive. */
typedef struct {
    const char *name;
    const void *data;
    size_t size;
} FxEntry;

/* A STORE archive of the entries. Returns the file size. */
size_t Fx_Zip(uint8_t out[static FX_ZIP_CAP], const FxEntry *entries, size_t count);

/* The offset of the first central directory record of an archive Fx_Zip built. */
size_t Fx_ZipDirectory(const uint8_t *zip, size_t size);

/* Writes bytes as a whole file. */
void Fx_WriteFile(const char *path, const void *data, size_t size);

#endif
