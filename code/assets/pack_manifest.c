/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The content header of the mounted packs. The layers that belong to one pack are read as one: for each path the topmost
 * layer counts, as in the game. The digest of a part is the SHA-256 over its files in the order of their paths, each as its
 * path, a NUL and the 64 digits of its own SHA-256.
 */
#include "assets/pack_manifest.h"

#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "motech/pack_archive.h"
#include "assets/pack_plugin.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "qcommon/com_format.h"
#include "qcommon/com_identity.h"
#include "qcommon/com_sha256.h"

enum { FULL_PATH_BYTES = 4096, REL_PATH_BYTES = 256, GROWTH = 64 };

/** One file of a pack and the layer that holds it. */
typedef struct {
    char *path;
    size_t layer;
} PackFile;

/** The files of the layers of one pack. */
typedef struct {
    PackFile *items;
    size_t count, capacity;
} FileList;

/** The walk through one loose folder. */
typedef struct {
    FileList *files;
    size_t layer;
    const char *root;
    const char *below; /* the folder that is listed, relative to root, empty for root itself */
} Walk;

/* ---- which files are cosmetic ---- */

/**
 * Tells whether a text starts with one of the given words.
 * @param text The text.
 * @param words The words.
 * @param count Their count.
 * @return true when one matches.
 */
static bool starts_with(const char *text, const char *const *words, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (!strncmp(text, words[i], strlen(words[i]))) return true;
    return false;
}

/**
 * Tells whether a text is one of the given words.
 * @param text The text.
 * @param words The words.
 * @param count Their count.
 * @return true when one matches.
 */
static bool is_one_of(const char *text, const char *const *words, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(text, words[i])) return true;
    return false;
}

#define COUNT(array) (sizeof(array) / sizeof(array)[0])

/**
 * Tells whether a pack file only changes how the game looks or sounds.
 * @param path The path of the file in its pack.
 * @param pack_id The additive pack that the path belongs to, nullptr for a path of the game.
 * @return true for a cosmetic file.
 */
bool Pack_PathCosmetic(const char *path, const char *pack_id)
{
    static const char *const folders[] = {"textures/", "images/", "fonts/", "audio/", "music/"};
    static const char *const game_data[] = {"data/audio/", "data/music/", "data/text/", "data/ui/", "data/ui_"};
    /* The extraction record holds the digest of every picture and sound, and the game never reads it. */
    static const char *const pack_data[] = {"music.bin", "cues.json", "pickups.json", "extract-manifest.json"};
    static const char *const level_look[] = {"lights.json",        "atmosphere.json", "sky.json",        "light-profile.json",
                                             "baked-light.json",   "baked-light.bin", "light-probes.bin"};
    if (starts_with(path, folders, COUNT(folders))) return true;
    if (!strncmp(path, "levels/", strlen("levels/")))
        return is_one_of(strrchr(path, '/') + 1, level_look, COUNT(level_look));
    if (strncmp(path, "data/", strlen("data/")) != 0) return false;
    if (!pack_id) return starts_with(path, game_data, COUNT(game_data));
    const char *file = strchr(path + strlen("data/"), '/');
    return file && is_one_of(file + 1, pack_data, COUNT(pack_data));
}

/**
 * Finds the additive pack that a path belongs to, which the second part of the path names.
 * @param path A pack path.
 * @return The id of a mounted pack, nullptr for a path of the game.
 */
static const char *owner_of(const char *path)
{
    const char *part = strchr(path, '/');
    if (!part) return nullptr;
    ++part;
    const size_t length = strcspn(part, "/");
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i) {
        const char *id = Pack_AdditiveAt(i)->id;
        if (strlen(id) == length && !memcmp(id, part, length)) return id;
    }
    return nullptr;
}

/* ---- the files of a pack ---- */

/**
 * Releases a list of files.
 * @param files The list.
 */
static void files_free(FileList *files)
{
    for (size_t i = 0; i < files->count; ++i) free(files->items[i].path);
    free(files->items);
    *files = (FileList){0};
}

/**
 * Adds a file that the game can read. Any other path is skipped, as the virtual file system never opens it.
 * @param files The list.
 * @param path The path of the file in its pack.
 * @param layer The layer that holds it.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int files_add(FileList *files, const char *path, size_t layer)
{
    if (motech_pack_validate_path(path) != MOTECH_OK) return MOTECH_OK;
    if (files->count == files->capacity) {
        const size_t grown = files->capacity ? files->capacity * 2 : GROWTH;
        PackFile *bigger = realloc(files->items, grown * sizeof *bigger);
        if (!bigger) return MOTECH_ERR_NOMEM;
        files->items = bigger;
        files->capacity = grown;
    }
    const size_t size = strlen(path) + 1;
    char *copy = malloc(size);
    if (!copy) return MOTECH_ERR_NOMEM;
    memcpy(copy, path, size);
    files->items[files->count++] = (PackFile){copy, layer};
    return MOTECH_OK;
}

/**
 * Takes one entry of a loose folder: adds a file and walks through a folder.
 * @param user The Walk.
 * @param name The name of the entry.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the status of a folder that cannot be listed.
 */
static int walk_entry(void *user, const char *name)
{
    const Walk *walk = user;
    const MoTechFs *fs = motech_fs_host();
    char rel[REL_PATH_BYTES], full[FULL_PATH_BYTES];
    /* A path too long for the buffer is longer than any path the game reads. */
    if (!Com_Format(rel, sizeof rel, "%s%s%s", walk->below, walk->below[0] ? "/" : "", name) ||
        !Com_Format(full, sizeof full, "%s/%s", walk->root, rel))
        return MOTECH_OK;
    const MoTechFsKind kind = fs->kind(fs->self, full);
    if (kind == MOTECH_FS_FILE) return files_add(walk->files, rel, walk->layer);
    if (kind != MOTECH_FS_DIR) return MOTECH_OK;
    Walk deeper = *walk;
    deeper.below = rel;
    return fs->list(fs->self, full, walk_entry, &deeper);
}

/**
 * Adds the files of one mounted layer.
 * @param files The list.
 * @param index The layer.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the status of a folder that cannot be listed.
 */
static int add_layer(FileList *files, size_t index)
{
    Pack_MountedLayer layer;
    if (!Pack_MountedLayerAt(index, &layer)) return MOTECH_ERR_NOT_FOUND;
    if (layer.pk3) {
        int status = MOTECH_OK;
        for (size_t i = 0; status == MOTECH_OK && i < motech_archive_count(layer.pk3); ++i)
            status = files_add(files, motech_archive_name(layer.pk3, i), index);
        return status;
    }
    Walk walk = {.files = files, .layer = index, .root = layer.dir, .below = ""};
    const MoTechFs *fs = motech_fs_host();
    return fs->list(fs->self, layer.dir, walk_entry, &walk);
}

/**
 * Orders two files by path, the higher layer first.
 * @param a First PackFile.
 * @param b Second PackFile.
 * @return Below, at or above 0.
 */
static int by_path(const void *a, const void *b)
{
    const PackFile *x = a, *y = b;
    const int order = strcmp(x->path, y->path);
    if (order) return order;
    return (x->layer < y->layer) - (x->layer > y->layer);
}

/**
 * Reads one file from its layer.
 * @param file The file.
 * @param data Receives the bytes, freed with free.
 * @param size Receives their count.
 * @return MOTECH_OK or the status of the read.
 */
static int read_file(const PackFile *file, void **data, size_t *size)
{
    Pack_MountedLayer layer;
    if (!Pack_MountedLayerAt(file->layer, &layer)) return MOTECH_ERR_NOT_FOUND;
    const size_t most = motech_pack_max_bytes(motech_pack_classify(file->path));
    if (layer.pk3) return Pack_ArchiveRead(layer.pk3, file->path, most, data, size);
    char full[FULL_PATH_BYTES];
    if (!Com_Format(full, sizeof full, "%s/%s", layer.dir, file->path)) return MOTECH_ERR_INVALID;
    const MoTechFs *fs = motech_fs_host();
    return fs->read(fs->self, full, most, data, size);
}

/**
 * Hashes the files of a pack into its two digests.
 * @param files The files of its layers, which are sorted here.
 * @param pack The pack that receives the digests.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of a file that cannot be read.
 */
static int hash_files(FileList *files, Com_ContentPack *pack, char *why, size_t capacity)
{
    if (files->count > 1) qsort(files->items, files->count, sizeof *files->items, by_path);
    ComSHA256 gameplay, cosmetic;
    Com_SHA256Begin(&gameplay);
    Com_SHA256Begin(&cosmetic);
    for (size_t i = 0; i < files->count; ++i) {
        const PackFile *file = &files->items[i];
        if (i && !strcmp(file->path, files->items[i - 1].path)) continue; /* a higher layer holds it */
        void *data = nullptr;
        size_t size = 0;
        const int status = read_file(file, &data, &size);
        if (status != MOTECH_OK) {
            (void)Com_Format(why, capacity, "%s of %s cannot be read: %s", file->path, pack->id, motech_status_name(status));
            return status;
        }
        char digest[COM_CONTENT_DIGEST_BYTES];
        Com_SHA256(data, size, digest);
        free(data);
        ComSHA256 *part = Pack_PathCosmetic(file->path, owner_of(file->path)) ? &cosmetic : &gameplay;
        Com_SHA256Update(part, file->path, strlen(file->path) + 1);
        Com_SHA256Update(part, digest, sizeof digest - 1);
    }
    Com_SHA256End(&gameplay, pack->gameplay);
    Com_SHA256End(&cosmetic, pack->cosmetic);
    return MOTECH_OK;
}

/**
 * Tells whether one of the files changes the rules.
 * @param files The files.
 * @return true for a file that is not cosmetic.
 */
static bool changes_rules(const FileList *files)
{
    for (size_t i = 0; i < files->count; ++i)
        if (!Pack_PathCosmetic(files->items[i].path, owner_of(files->items[i].path))) return true;
    return false;
}

const char *Pack_GameplayMod(void)
{
    Pack_MountedLayer layer;
    for (size_t i = 0; Pack_MountedLayerAt(i, &layer); ++i) {
        if (layer.role != PACK_ROLE_MOD) continue;
        FileList files = {0};
        const bool rules = add_layer(&files, i) != MOTECH_OK || changes_rules(&files);
        files_free(&files);
        if (rules) return layer.id;
    }
    return nullptr;
}

/* ---- the header ---- */

/**
 * Fills the kind, the id and the title of a pack from its first layer.
 * @param layer The layer.
 * @param pack The pack.
 * @return false when the id or the title does not fit.
 */
static bool describe(const Pack_MountedLayer *layer, Com_ContentPack *pack)
{
    static const Com_ContentKind kinds[] = {[PACK_ROLE_GAME] = COM_CONTENT_GAME,
                                            [PACK_ROLE_ADDITIVE] = COM_CONTENT_MODPAK,
                                            [PACK_ROLE_OVERRIDES] = COM_CONTENT_OVERRIDES,
                                            [PACK_ROLE_MOD] = COM_CONTENT_MOD};
    const char *title = layer->id;
    pack->kind = kinds[layer->role];
    for (size_t i = 0; layer->role == PACK_ROLE_ADDITIVE && i < Pack_AdditiveCount(); ++i) {
        const Pack_Additive *info = Pack_AdditiveAt(i);
        if (strcmp(info->id, layer->id) != 0) continue;
        title = info->title;
        if (info->rompack) pack->kind = COM_CONTENT_ROMPACK;
    }
    return Com_Format(pack->id, sizeof pack->id, "%s", layer->id) &&
           Com_Format(pack->title, sizeof pack->title, "%s", title);
}

/**
 * Tells whether the layer at a place belongs to the pack that an earlier layer started.
 * @param index The layer.
 * @param first The first layer of the pack.
 * @return true for a layer of the same role and id.
 */
static bool continues_pack(size_t index, const Pack_MountedLayer *first)
{
    Pack_MountedLayer next;
    if (!Pack_MountedLayerAt(index, &next)) return false;
    return next.role == first->role && !strcmp(next.id, first->id);
}

/**
 * Adds the pack that starts at a layer. Layers of one role and id that follow each other are one pack.
 * @param out The header with room for one more pack.
 * @param index The first layer, moved past the last one of the pack.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of what failed.
 */
static int add_pack(Com_ContentManifest *out, size_t *index, char *why, size_t capacity)
{
    Pack_MountedLayer first;
    if (!Pack_MountedLayerAt(*index, &first)) return MOTECH_ERR_NOT_FOUND;
    Com_ContentPack *pack = &out->packs[out->pack_count];
    if (!describe(&first, pack)) {
        (void)Com_Format(why, capacity, "the name of the pack %s is too long", first.id);
        return MOTECH_ERR_FORMAT;
    }
    FileList files = {0};
    int status;
    do {
        status = add_layer(&files, (*index)++);
    } while (status == MOTECH_OK && continues_pack(*index, &first));
    if (status == MOTECH_OK)
        status = hash_files(&files, pack, why, capacity);
    else
        (void)Com_Format(why, capacity, "the files of %s cannot be listed: %s", first.id, motech_status_name(status));
    files_free(&files);
    if (status != MOTECH_OK) return status;
    if (pack->kind == COM_CONTENT_MOD) memcpy(out->fs_game, pack->id, sizeof out->fs_game);
    ++out->pack_count;
    return MOTECH_OK;
}

/**
 * Tells whether a layer is an additive pack that the player turned off, which no match plays with.
 * @param index The layer.
 * @return true for such a layer.
 */
static bool turned_off(size_t index)
{
    Pack_MountedLayer layer;
    if (!Pack_MountedLayerAt(index, &layer) || layer.role != PACK_ROLE_ADDITIVE) return false;
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i)
        if (!strcmp(Pack_AdditiveAt(i)->id, layer.id)) return Pack_AdditiveAt(i)->off;
    return false;
}

/**
 * Builds the content header of this program and what it has mounted.
 * @param out Receives the header, which Com_ContentFree releases.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or the status of what failed.
 */
int Pack_ContentManifest(Com_ContentManifest *out, char *why, size_t capacity)
{
    *out = (Com_ContentManifest){.net_protocol = COM_NET_PROTOCOL};
    (void)Com_Format(why, capacity, "no packs are mounted");
    size_t layers = 0;
    Pack_MountedLayer layer;
    while (Pack_MountedLayerAt(layers, &layer)) ++layers;
    if (!layers) return MOTECH_ERR_NOT_FOUND;
    int status = MOTECH_OK;
    out->packs = calloc(layers, sizeof *out->packs); /* a pack has at least one layer */
    if (!out->packs) {
        (void)Com_Format(why, capacity, "no memory for the packs");
        status = MOTECH_ERR_NOMEM;
    }
    for (size_t index = 0; status == MOTECH_OK && index < layers;) {
        if (turned_off(index))
            ++index;
        else
            status = add_pack(out, &index, why, capacity);
    }
    if (status == MOTECH_OK) {
        const bool versioned =
            Com_Format(out->engine_version, sizeof out->engine_version, "%s", com_engine_version) &&
            Com_Format(out->sim_abi, sizeof out->sim_abi, "%s", com_sim_abi);
        if (!versioned || !Com_ContentValid(out, why, capacity)) status = MOTECH_ERR_FORMAT;
    }
    if (status != MOTECH_OK) {
        Com_ContentFree(out);
        return status;
    }
    if (capacity) why[0] = '\0';
    return MOTECH_OK;
}
