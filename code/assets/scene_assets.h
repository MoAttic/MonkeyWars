/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native scene sections for the guest cache nodes, Phase 2 slice 2B (b7r3QBOShKWO). The level pack of a scene is read once per
 * scene into a refcounted native blob on the host heap (not in the guest arena), with its directory decoded and checked.
 * A section of the blob is bound as an asset handle word (code/assets/asset_handle.h) that a cache node keeps in its data
 * word. Every size and offset is checked against the directory before a byte is read. A malformed directory, a failed read
 * or a full table returns 0 with nothing leaked, and the caller then takes the legacy guest path. Native 64 bit only. */
#ifndef NATIVE_SCENE_ASSETS_H
#define NATIVE_SCENE_ASSETS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reads bytes of the cartridge at address into out; 0 on success. */
typedef int (*NativeSceneReader)(void *context, uint32_t address, void *out, uint32_t bytes);

/* A handle word naming section of the level pack at ROM offset key, or 0 (nothing bound, nothing held). table is the pack's
 * directory in host order (count, count + 1 offsets) with tableBytes readable; the section's bytes are read once with reader
 * from key + offset. A section of a blob already held is shared, so a second request reads nothing. *sizeOut gets the
 * section size. Only sections of NATIVE_SCENE_SECTION_COUNT are allowed. */
uint32_t native_scene_section_bind(uint32_t key, const uint32_t *table, size_t tableBytes, uint32_t section,
                                 NativeSceneReader reader, void *context, uint32_t *sizeOut);

/* The guest form: the directory sits in guest RDRAM and the cartridge is read through native_pi_read. */
uint32_t native_scene_section_handle(uint32_t key, const void *ramDirectory, uint32_t section, uint32_t *sizeOut);

/* The release entry of a cache node: dataWord is the node's data word. A handle word is unbound (its reference released) and
 * true returns whether it was live or stale. A word that is no handle returns false and touches nothing, so the caller frees
 * the guest heap block as before. Releasing the same word twice releases once. */
bool native_scene_node_release_word(uint32_t dataWord);

/* Drops every binding and every held blob (a cache reset or shutdown). Returns how many handles were live. */
uint32_t native_scene_assets_reset(void);
/* Blobs held, for tests and telemetry. */
uint32_t native_scene_assets_blobs(void);
#endif
