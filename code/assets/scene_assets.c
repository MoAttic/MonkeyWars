/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "scene_assets.h"
#include "asset_handle.h"
#include "pack_loader.h"
#include "../../shim/core/n64c_internal.h"
#include "../../shim/core/n64c_pi.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define SCENE_HANDLE_SLOTS 1024u
#define SCENE_BLOBS 4u

/* One level pack on the native heap. data is calloc'ed to the pack's total size, so a section never read costs no pages. */
typedef struct {
    uint32_t refs; /* the registry's, plus one per bound handle */
    uint32_t key;
    uint32_t total;
    uint8_t *data;
    NativePackDirectory *directory;
    uint32_t loaded; /* bit s set once section s is read */
    uint32_t order;  /* registry age, higher is newer */
} SceneBlob;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static SceneBlob *g_blobs[SCENE_BLOBS];
static uint32_t g_age;

static void blob_free(SceneBlob *blob)
{
    native_pack_directory_free(blob->directory);
    free(blob->data);
    free(blob);
}

/* Called with g_lock held. */
static void blob_unref(SceneBlob *blob)
{
    if (blob->refs && --blob->refs == 0) blob_free(blob);
}

/* One handle's owner: its reference of the blob, and the private bytes of a section the game writes to (navigation), which
 * the handle names instead of the blob's own. */
typedef struct {
    SceneBlob *blob;
    uint8_t *own;
} SceneBinding;

/* The table's release entry. It runs under g_lock: every unbind and flush in this module holds it. */
static void binding_release(void *owner)
{
    SceneBinding *binding = owner;
    blob_unref(binding->blob);
    free(binding->own);
    free(binding);
}

/* The navigation sections are RNC streams or plain bytes, and the game clears flags in them while it plays: each handle gets
 * its own unpacked copy, as the guest loader (Ppdecom_UnpackResource) gave each node its own block. NULL, with nothing
 * allocated, for a stream that does not unpack. */
static bool section_is_nav(uint32_t section)
{
    return section >= NATIVE_SCENE_SECTION_NAV_POINTS && section <= NATIVE_SCENE_SECTION_NAV_VISION;
}

static uint8_t *unpack_section(const SceneBlob *blob, NativePackSpan span, uint32_t *size)
{
    const uint8_t *src = blob->data + span.offset;
    if (span.size >= 4) {
        /* The PI layer leaves the stream's header in host order: the guest unpack entries (n64c_pi_rnc1_unpack) read it so,
         * then apply the stream's unpacked byte-order layout, which n64c_pi_unpack_stream does the same. */
        uint32_t word;
        memcpy(&word, src, 4);
        if ((word & ~0xFFu) == 0x524E4300u) {
            uint8_t *out = n64c_pi_unpack_stream(blob->key + span.offset, src, span.size, size);
            return out;
        }
    }
    /* A header the PI layer left big-endian was never converted: no blob fact names this stream. Copying its packed
     * bytes as a plain section would hand the game compressed data, so it is a stop, as for a DMA that starts on it. */
    if (span.size >= 4 && memcmp(src, "RNC", 3) == 0 && (src[3] == 1 || src[3] == 2))
        n64c_pi_stop_unfacted_stream(blob->key + span.offset, src[3]);
    uint8_t *out = malloc(span.size);
    if (!out) return NULL;
    memcpy(out, src, span.size);
    *size = span.size;
    return out;
}

static SceneBlob *blob_new(uint32_t key, const uint32_t *table, size_t tableBytes)
{
    if (!table || tableBytes < 8) return NULL;
    const uint32_t count = table[0];
    if (count < NATIVE_SCENE_SECTION_COUNT || count > NATIVE_PACK_MAX_SECTIONS) return NULL;
    const size_t header = ((size_t)count + 2u) * 4u;
    if (header > tableBytes) return NULL;
    /* The pack's total is the word after its last offset: read it to size the extent before decoding. */
    const uint32_t total = table[(size_t)count + 1u];
    if (total < header || total > NATIVE_PACK_MAX_EXTENT) return NULL;
    NativePackDirectory *directory = native_pack_directory_decode((const uint8_t *)table, header, total, NATIVE_PACK_HOST_ORDER);
    if (!directory) return NULL;
    SceneBlob *blob = calloc(1, sizeof *blob);
    uint8_t *data = calloc(1, total);
    if (!blob || !data) {
        free(blob);
        free(data);
        native_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, table, header);
    blob->refs = 1; /* the registry's */
    blob->key = key;
    blob->total = total;
    blob->data = data;
    blob->directory = directory;
    return blob;
}

/* Registers blob, dropping the registry's reference of the oldest one when full. */
static void registry_add(SceneBlob *blob)
{
    uint32_t slot = 0;
    for (uint32_t i = 0; i < SCENE_BLOBS; i++) {
        if (!g_blobs[i]) {
            slot = i;
            break;
        }
        if (g_blobs[i]->order < g_blobs[slot]->order) slot = i;
    }
    if (g_blobs[slot]) blob_unref(g_blobs[slot]);
    blob->order = ++g_age;
    g_blobs[slot] = blob;
}

static SceneBlob *registry_find(uint32_t key, const uint32_t *table, size_t tableBytes)
{
    for (uint32_t i = 0; i < SCENE_BLOBS; i++) {
        SceneBlob *blob = g_blobs[i];
        if (!blob || blob->key != key) continue;
        /* The same pack has the same directory; a different one under the same key is a different pack. */
        const size_t header = (size_t)blob->directory->headerSize;
        if (header <= tableBytes && memcmp(blob->data, table, header) == 0) return blob;
    }
    return NULL;
}

uint32_t native_scene_section_bind(uint32_t key, const uint32_t *table, size_t tableBytes, uint32_t section,
                                 NativeSceneReader reader, void *context, uint32_t *sizeOut)
{
    if (sizeOut) *sizeOut = 0;
    if (!reader || section >= NATIVE_SCENE_SECTION_COUNT) return 0;
    uint32_t word = 0;
    pthread_mutex_lock(&g_lock);
    if (!n64c_assets_global() && !n64c_assets_open(SCENE_HANDLE_SLOTS)) goto out;
    SceneBlob *blob = registry_find(key, table, tableBytes);
    const bool created = blob == NULL;
    if (created && !(blob = blob_new(key, table, tableBytes))) goto out;
    NativePackSpan span;
    if (!native_pack_directory_section(blob->directory, section, &span) || span.size == 0 ||
        span.offset > blob->total || span.size > blob->total - span.offset) {
        if (created) blob_free(blob);
        goto out;
    }
    if (!(blob->loaded & (1u << section))) {
        if (reader(context, key + span.offset, blob->data + span.offset, span.size) != 0) {
            if (created) blob_free(blob);
            goto out;
        }
        blob->loaded |= 1u << section;
    }
    SceneBinding *binding = calloc(1, sizeof *binding);
    const uint8_t *base = blob->data + span.offset;
    uint32_t size = span.size;
    if (binding && section_is_nav(section)) {
        binding->own = unpack_section(blob, span, &size);
        if (!binding->own) {
            free(binding);
            binding = NULL;
        }
        base = binding ? binding->own : NULL;
    }
    if (!binding) {
        if (created) blob_free(blob);
        goto out;
    }
    binding->blob = blob;
    blob->refs++; /* the binding's */
    word = n64c_asset_handle_bind(n64c_assets_global(), NATIVE_ASSET_LEVEL, binding, binding_release, base, size);
    if (word == 0) binding_release(binding); /* a full table: nothing bound, the blob stays with the registry or goes */
    if (created) registry_add(blob);
    if (word && sizeOut) *sizeOut = size;
out:
    pthread_mutex_unlock(&g_lock);
    return word;
}

/* The cartridge read of a guest DMA, into a native buffer. The origin record n64c_pi_dma leaves for the range is dropped:
 * the buffer is not guest memory and the next blob may reuse its address. */
static int pi_reader(void *context, uint32_t address, void *out, uint32_t bytes)
{
    (void)context;
    const int result = n64c_pi_dma(address, out, bytes);
    n64c_pi_forget(out, bytes);
    return result;
}

uint32_t native_scene_section_handle(uint32_t key, const void *ramDirectory, uint32_t section, uint32_t *sizeOut)
{
    uint32_t total;
    if (sizeOut) *sizeOut = 0;
    /* Only sections the guest loader leaves as they are (info) or unpacks (navigation) are served: the others have loader
     * entries that rebase pointers, and stay on the guest path with no stop. */
    if (section != NATIVE_SCENE_SECTION_INFO && !section_is_nav(section)) return 0;
    if (!native_pack_ram_total(ramDirectory, &total)) return 0; /* a named boot stop, nothing read */
    const uint32_t count = *(const uint32_t *)ramDirectory;
    /* native_pack_ram_total read the word at index count, so the table's (count + 2) words are inside the arena. */
    return native_scene_section_bind(key, (const uint32_t *)ramDirectory, ((size_t)count + 2u) * 4u, section, pi_reader, NULL,
                                   sizeOut);
}

bool native_scene_node_release_word(uint32_t dataWord)
{
    if (!n64c_asset_handle_is_word(dataWord)) return false;
    pthread_mutex_lock(&g_lock);
    n64c_asset_handle_unbind(n64c_assets_global(), dataWord); /* false for a stale or foreign word: nothing released */
    pthread_mutex_unlock(&g_lock);
    return true;
}

uint32_t native_scene_assets_reset(void)
{
    pthread_mutex_lock(&g_lock);
    const uint32_t live = native_asset_table_flush(n64c_assets_global());
    for (uint32_t i = 0; i < SCENE_BLOBS; i++) {
        if (g_blobs[i]) blob_unref(g_blobs[i]);
        g_blobs[i] = NULL;
    }
    pthread_mutex_unlock(&g_lock);
    return live;
}

uint32_t native_scene_assets_blobs(void)
{
    uint32_t n = 0;
    pthread_mutex_lock(&g_lock);
    for (uint32_t i = 0; i < SCENE_BLOBS; i++) n += g_blobs[i] != NULL;
    pthread_mutex_unlock(&g_lock);
    return n;
}
