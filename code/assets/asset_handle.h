/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native asset handles, Phase 2 slice 2B (b7r3QBOShKWO). A 32-bit guest word that names a section of a native asset:
 *   bits 31..24 tag 0xCA, bits 23..16 generation (1..255), bits 15..0 slot + 1 (1..65535).
 * The tag lies outside every guest address range (KSEG0 and KSEG1 are 0x80000000..0xBFFFFFFF), so a handle is never taken for
 * an address and an address never for a handle. A slot's generation changes when it is unbound, so a word kept past its
 * release fails closed: the view is NULL, nothing is read. The table owns one reference of each bound asset through the
 * release function the caller gives. A full table, an unknown tag, slot 0, a free slot, a stale generation and a wrong kind
 * all fail closed and never touch memory. */
#ifndef NATIVE_ASSET_HANDLE_H
#define NATIVE_ASSET_HANDLE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NATIVE_ASSET_HANDLE_TAG 0xCA000000u
#define NATIVE_ASSET_HANDLE_TAG_MASK 0xFF000000u
#define NATIVE_ASSET_HANDLE_MAX_SLOTS 65535u

/* N64C_ASSET_AUDIO (slice 2E): an object of the audio context, such as a sequence player. It lives until its owner unbinds it
 * or the table is destroyed: a scene change (native_asset_table_flush) does not release it. */
typedef enum { NATIVE_ASSET_LEVEL = 1, NATIVE_ASSET_NAV = 2, NATIVE_ASSET_ACTOR = 3, N64C_ASSET_AUDIO = 4 } NativeAssetKind;

typedef struct N64cAssetTable N64cAssetTable;

/* A table of capacity slots (1 .. NATIVE_ASSET_HANDLE_MAX_SLOTS); NULL for a capacity outside that or out of memory. */
N64cAssetTable *native_asset_table_create(uint32_t capacity);
/* Releases every live binding, then frees the table. NULL is allowed. */
void native_asset_table_destroy(N64cAssetTable *table);

/* Binds [base, base + size) of owner as a new handle and returns its word, or 0 (nothing bound, release not called) for a
 * NULL table, base or release, a zero size, an unknown kind or a full table. The caller took one reference of owner for
 * the binding; unbind calls release(owner) once. */
uint32_t n64c_asset_handle_bind(N64cAssetTable *table, NativeAssetKind kind, void *owner, void (*release)(void *owner),
                                const uint8_t *base, uint32_t size);
/* True when word has the handle tag, whatever its slot or generation. */
bool n64c_asset_handle_is_word(uint32_t word);
/* The section bytes a live handle of the given kind names and its size, or NULL with *size 0 for anything else. size may be
 * NULL. A kind of 0 accepts any kind. */
const uint8_t *native_asset_handle_view(const N64cAssetTable *table, uint32_t word, NativeAssetKind kind, uint32_t *size);
/* [offset, offset + bytes) inside the handle's section, or NULL when the handle is not live or the range leaves the section
 * (checked without overflow). bytes may be 0 for the one past the end offset. */
const uint8_t *native_asset_handle_at(const N64cAssetTable *table, uint32_t word, uint32_t offset, uint32_t bytes);
/* The owner of a live handle (to take another reference), or NULL. */
void *native_asset_handle_owner(const N64cAssetTable *table, uint32_t word);
/* Releases the binding: false (nothing released) for a word that is not live, true after one release call. The slot's
 * generation moves on, so the same word never resolves again. */
bool n64c_asset_handle_unbind(N64cAssetTable *table, uint32_t word);
/* Unbinds every live handle but the audio ones (a scene change) and moves those generations on. Returns how many were released. */
uint32_t native_asset_table_flush(N64cAssetTable *table);
uint32_t native_asset_table_live(const N64cAssetTable *table);

/* The process table the guest pointer conversion consults (native 64 bit). open creates it once; close destroys it. Both are
 * safe to repeat. native_assets_resolve is the section base of a live handle word of any kind, else NULL. */
bool n64c_assets_open(uint32_t capacity);
void native_assets_close(void);
N64cAssetTable *n64c_assets_global(void);
void *native_assets_resolve(uint32_t word);
#endif
