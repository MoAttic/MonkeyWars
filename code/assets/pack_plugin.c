/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * MoTech Layered VFS implementation: mounts uncompressed STORE-mode .pk3 archives via mmap/pread
 * underneath loose overrides and active mod layers behind a single virtual root in MoTechVfs,
 * enabling O(1) archive lookups and thread-safe atomic live hot-swap (Pack_Reload).
 */
#include "assets/pack_plugin.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
typedef CRITICAL_SECTION PackMutex;
static bool pack_mutex_init(PackMutex *m) { InitializeCriticalSection(m); return true; }
static void pack_mutex_destroy(PackMutex *m) { DeleteCriticalSection(m); }
static void pack_mutex_lock(PackMutex *m) { EnterCriticalSection(m); }
static void pack_mutex_unlock(PackMutex *m) { LeaveCriticalSection(m); }
#else
#include <pthread.h>
typedef pthread_mutex_t PackMutex;
static bool pack_mutex_init(PackMutex *m) { return pthread_mutex_init(m, nullptr) == 0; }
static void pack_mutex_destroy(PackMutex *m) { (void)pthread_mutex_destroy(m); }
static void pack_mutex_lock(PackMutex *m) { (void)pthread_mutex_lock(m); }
static void pack_mutex_unlock(PackMutex *m) { (void)pthread_mutex_unlock(m); }
#endif

#include "assets/pack_additive.h"
#include "motech/pack_archive.h"
#include "motech/fs.h"
#include "qcommon/com_game.h"

enum { PACK_PATH_MAX = 4096, PACK_VIRTUAL_ROOT_LEN = 4 };
static const char PACK_VIRTUAL_ROOT[] = "@vfs";

typedef enum {
    PACK_LAYER_PK3 = 0,
    PACK_LAYER_DIR = 1,
} PackLayerKind;

typedef struct {
    PackLayerKind kind;
    Pack_Role role; /* the archive of PACK_ROLE_ADDITIVE belongs to the additive packs and outlives a reload */
    char id[PACK_ID_BYTES];
    char edition[64];
    char *dir;
    MoTechArchive *pk3;
} PackLayer;

typedef struct {
    PackLayer *layers;
    size_t count;
    size_t cap;
} PackStack;

typedef struct PackContext {
    MoTechVfs *vfs;
    MoTechFs fs;
    PackMutex mutex;
    PackStack stack;
    struct PackContext *next;
} PackContext;

/** Global plugin table handed to MoTech engine. */
static MoTechPackApi pack_api;
/** Small linked list of live mounted contexts keyed by MoTechVfs*. */
static PackContext *g_contexts;

static bool ends_with_pk3(const char *name)
{
    const size_t n = strlen(name);
    if (n < 5u) return false;
    const bool numbered = name[n - 4] == '.' && name[n - 1] == '3';
    return numbered && tolower((unsigned char)name[n - 3]) == 'p' && tolower((unsigned char)name[n - 2]) == 'k';
}

/* Tells whether the caller gave a text that is not empty. */
static bool given(const char *text)
{
    return text && *text;
}

/* Copies the name of an edition. One that does not fit is cut. */
static void copy_edition(char out[64], const char *edition)
{
    if (snprintf(out, 64, "%s", edition) < 0) out[0] = '\0';
}

static bool is_dir_path(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool is_file_path(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static void stack_free(PackStack *stack)
{
    if (!stack) return;
    for (size_t i = 0; i < stack->count; ++i) {
        free(stack->layers[i].dir);
        if (stack->layers[i].role != PACK_ROLE_ADDITIVE) motech_archive_close(stack->layers[i].pk3);
    }
    free(stack->layers);
    *stack = (PackStack){0};
}

/* Puts a layer on top under the id of the game, pack or mod that it belongs to. */
static int stack_push(PackStack *stack, const PackLayer *layer, const char *id)
{
    const size_t id_size = strlen(id) + 1u;
    if (id_size > sizeof layer->id) return MOTECH_ERR_INVALID;
    if (stack->count == stack->cap) {
        const size_t next = stack->cap ? stack->cap * 2u : 8u;
        PackLayer *grown = realloc(stack->layers, next * sizeof *grown);
        if (!grown) return MOTECH_ERR_NOMEM;
        stack->layers = grown;
        stack->cap = next;
    }
    PackLayer *top = &stack->layers[stack->count++];
    *top = *layer;
    memcpy(top->id, id, id_size);
    return MOTECH_OK;
}

/* A heap copy of the string, nullptr when there is no memory. */
static char *copy_string(const char *s)
{
    const size_t size = strlen(s) + 1u;
    char *copy = malloc(size);
    if (copy) memcpy(copy, s, size);
    return copy;
}

static int stack_add_dir(PackStack *stack, const char *dir, Pack_Role role, const char *id)
{
    char *copy = copy_string(dir);
    if (!copy) return MOTECH_ERR_NOMEM;
    const PackLayer layer = {.kind = PACK_LAYER_DIR, .role = role, .dir = copy};
    const int rc = stack_push(stack, &layer, id);
    if (rc != MOTECH_OK) free(copy);
    return rc;
}

static int stack_add_pk3(PackStack *stack, const char *path, Pack_Role role, const char *id, const char *edition_stem)
{
    MoTechArchive *pk3 = nullptr;
    const int opened = motech_archive_open_file(path, true, &pk3);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "pack: cannot open %s: %s\n", path, motech_status_name(opened));
        return MOTECH_ERR_FORMAT;
    }
    PackLayer layer = {.kind = PACK_LAYER_PK3, .role = role, .pk3 = pk3};
    if (given(edition_stem)) copy_edition(layer.edition, edition_stem);
    const int rc = stack_push(stack, &layer, id);
    if (rc != MOTECH_OK) motech_archive_close(pk3);
    return rc;
}

typedef struct {
    char **items;
    size_t count;
    size_t cap;
} NameVec;

static void namevec_free(NameVec *v)
{
    for (size_t i = 0; i < v->count; ++i) free(v->items[i]);
    free((void *)v->items);
    *v = (NameVec){0};
}

static int cmp_str_ptr(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int collect_pk3_names(const char *dir, NameVec *out)
{
    *out = (NameVec){0};
    DIR *d = opendir(dir);
    if (!d) return MOTECH_ERR_NOT_FOUND;
    for (const struct dirent *e; (e = readdir(d)) != nullptr;) {
        if (e->d_name[0] == '.' || !ends_with_pk3(e->d_name)) continue;
        char full[PACK_PATH_MAX];
        if (snprintf(full, sizeof full, "%s/%s", dir, e->d_name) >= (int)sizeof full) continue;
        if (!is_file_path(full)) continue;
        if (out->count == out->cap) {
            const size_t next = out->cap ? out->cap * 2u : 8u;
            char **grown = (char **)realloc((void *)out->items, next * sizeof *grown);
            if (!grown) {
                closedir(d);
                namevec_free(out);
                return MOTECH_ERR_NOMEM;
            }
            out->items = grown;
            out->cap = next;
        }
        char *copy = copy_string(e->d_name);
        if (!copy) {
            closedir(d);
            namevec_free(out);
            return MOTECH_ERR_NOMEM;
        }
        out->items[out->count++] = copy;
    }
    closedir(d);
    if (out->count > 1u) qsort((void *)out->items, out->count, sizeof *out->items, cmp_str_ptr);
    return MOTECH_OK;
}

/* Catalog order for Rage Wars editions (highest priority first: us-rev1 > us > eu > eu-x > de). */
static int edition_rank(const char *filename)
{
    static const char *const k_catalog[] = {"us-rev1.pk3", "us.pk3", "eu.pk3", "eu-x.pk3", "de.pk3"};
    for (size_t i = 0; i < sizeof k_catalog / sizeof k_catalog[0]; ++i) {
        if (strcmp(filename, k_catalog[i]) == 0) return (int)i;
    }
    return 100;
}

/* Sorts game .pk3 files from lowest priority (index 0) to highest priority (last):
 * non-catalog packs alphabetically first, then catalog packs in reverse order (de, eu-x, eu, us, us-rev1). */
static int cmp_game_pk3_bottom_up(const void *a, const void *b)
{
    const char *x = *(const char *const *)a;
    const char *y = *(const char *const *)b;
    const int rx = edition_rank(x);
    const int ry = edition_rank(y);
    if (rx != ry) return rx > ry ? -1 : 1; /* higher rank number goes lower in stack */
    return strcmp(x, y);
}

static void stem_of(const char *filename, char out[64])
{
    const size_t n = strlen(filename);
    const size_t stem = n > 4u ? n - 4u : n;
    const size_t copy = stem < 63u ? stem : 63u;
    memcpy(out, filename, copy);
    out[copy] = '\0';
}

/* Puts every additive pack over the game editions, which are all the layers so far. Each mount reads the new ones. */
static int add_additive(const char *user_dir, PackStack *stack)
{
    const MoTechArchive **editions = (const MoTechArchive **)malloc(stack->count * sizeof *editions);
    if (!editions) return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < stack->count; ++i) editions[i] = stack->layers[i].pk3;
    int rc = Pack_AdditiveOpen(user_dir, editions, stack->count);
    free((void *)editions);
    for (size_t i = 0; rc == MOTECH_OK && i < Pack_AdditiveCount(); ++i) {
        const PackLayer layer = {.kind = PACK_LAYER_PK3, .role = PACK_ROLE_ADDITIVE, .pk3 = Pack_AdditiveArchive(i)};
        rc = stack_push(stack, &layer, Pack_AdditiveAt(i)->id);
    }
    return rc;
}

/* Names the folder of a mod. False when the path is too long. */
static bool name_mod_dir(char out[PACK_PATH_MAX], const char *user_dir, const char *fs_game)
{
    return snprintf(out, PACK_PATH_MAX, "%s/" MOTECH_PACK_MODS_DIR "/%s", user_dir, fs_game) < PACK_PATH_MAX;
}

/* Checks the names of the game and of the active mod, which may be absent. */
static int check_names(const char *user_dir, const char *game_id, const char *fs_game)
{
    if (!given(user_dir) || !given(game_id) || !motech_pack_name_valid(game_id)) return MOTECH_ERR_INVALID;
    if (!given(fs_game)) return MOTECH_OK;
    char mod_dir[PACK_PATH_MAX];
    if (!motech_pack_name_valid(fs_game) || !name_mod_dir(mod_dir, user_dir, fs_game)) return MOTECH_ERR_INVALID;
    if (Pack_AdditiveFolder(mod_dir, fs_game)) {
        (void)fprintf(stderr, "pack: mods/%s holds an additive pack, which belongs in " PACK_ADDITIVE_DIR "/\n", fs_game);
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_OK;
}

/* Puts the named archives of a folder on top, the first name first. An archive of a game is an edition. */
static int add_archives(PackStack *stack, const char *dir, const NameVec *names, Pack_Role role, const char *id)
{
    for (size_t i = 0; i < names->count; ++i) {
        char path[PACK_PATH_MAX];
        char stem[64];
        if (snprintf(path, sizeof path, "%s/%s", dir, names->items[i]) >= (int)sizeof path) return MOTECH_ERR_INVALID;
        stem_of(names->items[i], stem);
        const int rc = stack_add_pk3(stack, path, role, id, role == PACK_ROLE_GAME ? stem : nullptr);
        if (rc != MOTECH_OK) return rc;
    }
    return MOTECH_OK;
}

/* Tier 4 (lowest): <USER_DIR>/games/<game_id>/ .pk3 packs in deterministic catalog order. */
static int add_editions(PackStack *stack, const char *user_dir, const char *game_id)
{
    char dir[PACK_PATH_MAX];
    if (snprintf(dir, sizeof dir, "%s/games/%s", user_dir, game_id) >= (int)sizeof dir) return MOTECH_ERR_INVALID;
    NameVec names = {0};
    int rc = collect_pk3_names(dir, &names);
    if (rc != MOTECH_OK) return rc;
    if (names.count > 1u) qsort((void *)names.items, names.count, sizeof *names.items, cmp_game_pk3_bottom_up);
    rc = names.count ? add_archives(stack, dir, &names, PACK_ROLE_GAME, game_id) : MOTECH_ERR_NOT_FOUND;
    namevec_free(&names);
    return rc;
}

/* Tier 3: loose files in <USER_DIR>/overrides/<game_id>/ (optional). */
static int add_overrides(PackStack *stack, const char *user_dir, const char *game_id)
{
    char dir[PACK_PATH_MAX];
    if (snprintf(dir, sizeof dir, "%s/overrides/%s", user_dir, game_id) >= (int)sizeof dir) return MOTECH_ERR_INVALID;
    return is_dir_path(dir) ? stack_add_dir(stack, dir, PACK_ROLE_OVERRIDES, game_id) : MOTECH_OK;
}

/* Tiers 2 & 1 (highest): active mod <USER_DIR>/mods/<fs_game>/ .pk3 packs then loose files. */
static int add_mod(PackStack *stack, const char *user_dir, const char *fs_game)
{
    if (!given(fs_game)) return MOTECH_OK;
    char dir[PACK_PATH_MAX];
    if (!name_mod_dir(dir, user_dir, fs_game)) return MOTECH_ERR_INVALID;
    if (!is_dir_path(dir)) return MOTECH_ERR_NOT_FOUND;
    NameVec names = {0};
    int rc = collect_pk3_names(dir, &names);
    if (rc == MOTECH_OK) rc = add_archives(stack, dir, &names, PACK_ROLE_MOD, fs_game);
    namevec_free(&names);
    return rc == MOTECH_OK ? stack_add_dir(stack, dir, PACK_ROLE_MOD, fs_game) : rc;
}

/* Builds the complete layered stack from lowest to highest priority. A failed build may leave new additive packs held,
 * which the caller drops. */
static int build_stack(const char *user_dir, const char *game_id, const char *fs_game, PackStack *out)
{
    *out = (PackStack){0};
    int rc = check_names(user_dir, game_id, fs_game);
    if (rc == MOTECH_OK) rc = add_editions(out, user_dir, game_id);
    if (rc == MOTECH_OK) rc = add_additive(user_dir, out);
    if (rc == MOTECH_OK) rc = add_overrides(out, user_dir, game_id);
    if (rc == MOTECH_OK) rc = add_mod(out, user_dir, fs_game);
    if (rc != MOTECH_OK) stack_free(out);
    return rc;
}

/* ---- MoTechFs bridge over PackContext ---- */

/* Strips "@vfs" or "@vfs/" prefix; returns nullptr if path is not under virtual root. */
static const char *strip_virtual(const char *path)
{
    if (!path || strncmp(path, PACK_VIRTUAL_ROOT, PACK_VIRTUAL_ROOT_LEN) != 0) return nullptr;
    const char c = path[PACK_VIRTUAL_ROOT_LEN];
    if (c == '\0') return "";
    if (c == '/') return path + PACK_VIRTUAL_ROOT_LEN + 1;
    return nullptr;
}

static MoTechFsKind vfs_fs_kind(void *self, const char *path)
{
    PackContext *ctx = (PackContext *)self;
    const char *rel = strip_virtual(path);
    if (!rel) return motech_fs_host()->kind(motech_fs_host()->self, path);
    if (!*rel) return MOTECH_FS_DIR;

    pack_mutex_lock(&ctx->mutex);
    MoTechFsKind found = MOTECH_FS_MISSING;
    const MoTechFs *posix = motech_fs_host();
    for (size_t i = ctx->stack.count; i-- > 0;) {
        const PackLayer *l = &ctx->stack.layers[i];
        if (l->kind == PACK_LAYER_PK3) {
            if (motech_archive_holds(l->pk3, rel)) {
                found = MOTECH_FS_FILE;
                break;
            }
            if (motech_archive_holds_dir(l->pk3, rel)) found = MOTECH_FS_DIR;
        } else {
            if (l->role == PACK_ROLE_MOD && !strchr(rel, '/') && ends_with_pk3(rel)) continue; /* it is a layer itself */
            char full[PACK_PATH_MAX];
            if (snprintf(full, sizeof full, "%s/%s", l->dir, rel) >= (int)sizeof full) continue;
            const MoTechFsKind k = posix->kind(posix->self, full);
            if (k == MOTECH_FS_FILE) {
                found = MOTECH_FS_FILE;
                break;
            }
            if (k == MOTECH_FS_DIR) found = MOTECH_FS_DIR;
        }
    }
    pack_mutex_unlock(&ctx->mutex);
    return found;
}

static int vfs_fs_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    PackContext *ctx = (PackContext *)self;
    const char *rel = strip_virtual(path);
    if (!rel) return motech_fs_host()->read(motech_fs_host()->self, path, max, data, size);
    if (!*rel) return MOTECH_ERR_INVALID;

    pack_mutex_lock(&ctx->mutex);
    int rc = MOTECH_ERR_NOT_FOUND;
    const MoTechFs *posix = motech_fs_host();
    for (size_t i = ctx->stack.count; i-- > 0;) {
        const PackLayer *l = &ctx->stack.layers[i];
        if (l->kind == PACK_LAYER_PK3) {
            rc = Pack_ArchiveRead(l->pk3, rel, max, data, size);
            if (rc != MOTECH_ERR_NOT_FOUND) break;
        } else {
            if (l->role == PACK_ROLE_MOD && !strchr(rel, '/') && ends_with_pk3(rel)) continue; /* it is a layer itself */
            char full[PACK_PATH_MAX];
            if (snprintf(full, sizeof full, "%s/%s", l->dir, rel) >= (int)sizeof full) continue;
            if (posix->kind(posix->self, full) == MOTECH_FS_FILE) {
                rc = posix->read(posix->self, full, max, data, size);
                break;
            }
        }
    }
    pack_mutex_unlock(&ctx->mutex);
    return rc;
}

typedef struct {
    NameVec names;
    bool skip_pk3;
    int err;
} ListCollector;

static int collect_name_cb(void *user, const char *name)
{
    ListCollector *c = (ListCollector *)user;
    if (!name || name[0] == '.') return MOTECH_OK;
    if (c->skip_pk3 && ends_with_pk3(name)) return MOTECH_OK;
    if (c->names.count == c->names.cap) {
        const size_t next = c->names.cap ? c->names.cap * 2u : 32u;
        char **grown = (char **)realloc((void *)c->names.items, next * sizeof *grown);
        if (!grown) {
            c->err = MOTECH_ERR_NOMEM;
            return MOTECH_ERR_NOMEM;
        }
        c->names.items = grown;
        c->names.cap = next;
    }
    char *copy = copy_string(name);
    if (!copy) {
        c->err = MOTECH_ERR_NOMEM;
        return MOTECH_ERR_NOMEM;
    }
    c->names.items[c->names.count++] = copy;
    return MOTECH_OK;
}

/* Collects the names that a loose folder holds in a virtual folder. */
static void list_dir_layer(const PackLayer *l, const char *rel, ListCollector *col)
{
    const MoTechFs *posix = motech_fs_host();
    char full[PACK_PATH_MAX];
    const int n = *rel ? snprintf(full, sizeof full, "%s/%s", l->dir, rel) : snprintf(full, sizeof full, "%s", l->dir);
    if (n <= 0 || (size_t)n >= sizeof full || posix->kind(posix->self, full) != MOTECH_FS_DIR) return;
    col->skip_pk3 = l->role == PACK_ROLE_MOD && !*rel;
    (void)posix->list(posix->self, full, collect_name_cb, col);
}

/* Hands the names to the caller in order, each one once. */
static int emit_names(const NameVec *names, MoTechFsNameFn fn, void *user)
{
    if (names->count > 1u) qsort((void *)names->items, names->count, sizeof *names->items, cmp_str_ptr);
    int rc = MOTECH_OK;
    for (size_t i = 0; rc == MOTECH_OK && i < names->count; ++i) {
        if (i > 0 && strcmp(names->items[i - 1], names->items[i]) == 0) continue;
        rc = fn(user, names->items[i]);
    }
    return rc;
}

static int vfs_fs_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    PackContext *ctx = (PackContext *)self;
    const char *rel = strip_virtual(dir);
    if (!rel) return motech_fs_host()->list(motech_fs_host()->self, dir, fn, user);

    ListCollector col = {0};
    pack_mutex_lock(&ctx->mutex);
    for (size_t i = 0; i < ctx->stack.count && col.err == MOTECH_OK; ++i) {
        const PackLayer *l = &ctx->stack.layers[i];
        if (l->kind == PACK_LAYER_PK3) {
            col.skip_pk3 = false;
            (void)motech_archive_list(l->pk3, rel, collect_name_cb, &col);
        } else {
            list_dir_layer(l, rel, &col);
        }
    }
    pack_mutex_unlock(&ctx->mutex);

    const int rc = col.err == MOTECH_OK ? emit_names(&col.names, fn, user) : col.err;
    namevec_free(&col.names);
    return rc;
}

static int vfs_fs_write(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    return motech_fs_host()->write(motech_fs_host()->self, path, data, size);
}

static int vfs_fs_mkdir(void *self, const char *path)
{
    (void)self;
    /* Parentheses keep the two argument mkdir macro of the Windows compat layer off this member. */
    return (motech_fs_host()->mkdir)(motech_fs_host()->self, path);
}

static int vfs_fs_remove_all(void *self, const char *path)
{
    (void)self;
    return motech_fs_host()->remove_all(motech_fs_host()->self, path);
}

static int vfs_fs_write_private(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    return motech_fs_host()->write_private(motech_fs_host()->self, path, data, size);
}

/* A file moves on the disk alone: the mounted layers keep what they have open until the next reload. */
static int vfs_fs_move(void *self, const char *from, const char *to)
{
    (void)self;
    if (strip_virtual(from) || strip_virtual(to)) return MOTECH_ERR_INVALID;
    return motech_fs_host()->move(motech_fs_host()->self, from, to);
}

static PackContext *find_context(const MoTechVfs *vfs)
{
    for (PackContext *c = g_contexts; c; c = c->next)
        if (c->vfs == vfs) return c;
    return nullptr;
}

int Pack_MountGame(MoTechVfs *vfs, const char *user_dir, const char *game_id, const char *fs_game)
{
    if (!vfs || !given(user_dir) || !given(game_id)) return MOTECH_ERR_INVALID;
    PackContext *existing = find_context(vfs);
    if (existing) return Pack_Reload(vfs, user_dir, game_id, fs_game);
    /* The additive packs belong to one mount, whose release frees them. */
    if (g_contexts) return MOTECH_ERR_EXISTS;

    PackStack stack = {0};
    int rc = build_stack(user_dir, game_id, fs_game, &stack);
    if (rc != MOTECH_OK) {
        Pack_AdditiveClose();
        return rc;
    }

    PackContext *ctx = calloc(1, sizeof *ctx);
    if (!ctx || !pack_mutex_init(&ctx->mutex)) {
        free(ctx);
        stack_free(&stack);
        Pack_AdditiveClose();
        return MOTECH_ERR_NOMEM;
    }
    ctx->vfs = vfs;
    ctx->stack = stack;
    ctx->fs = (MoTechFs){
        .self = ctx,
        .kind = vfs_fs_kind,
        .read = vfs_fs_read,
        .write = vfs_fs_write,
        .mkdir = vfs_fs_mkdir,
        .list = vfs_fs_list,
        .remove_all = vfs_fs_remove_all,
        .write_private = vfs_fs_write_private,
        .move = vfs_fs_move,
    };

    motech_vfs_set_fs(vfs, &ctx->fs);
    rc = motech_vfs_add_layer(vfs, game_id, PACK_VIRTUAL_ROOT);
    if (rc != MOTECH_OK) {
        motech_vfs_set_fs(vfs, nullptr);
        pack_mutex_destroy(&ctx->mutex);
        stack_free(&ctx->stack);
        free(ctx);
        Pack_AdditiveClose();
        return rc;
    }

    ctx->next = g_contexts;
    g_contexts = ctx;
    return MOTECH_OK;
}

int Pack_Reload(MoTechVfs *vfs, const char *user_dir, const char *game_id, const char *fs_game)
{
    if (!vfs || !given(user_dir) || !given(game_id)) return MOTECH_ERR_INVALID;
    PackContext *ctx = find_context(vfs);
    if (!ctx) return Pack_MountGame(vfs, user_dir, game_id, fs_game);

    PackStack fresh = {0};
    const size_t held = Pack_AdditiveCount();
    const int rc = build_stack(user_dir, game_id, fs_game, &fresh);
    if (rc != MOTECH_OK) {
        Pack_AdditiveDrop(held);
        return rc;
    }

    pack_mutex_lock(&ctx->mutex);
    PackStack old = ctx->stack;
    ctx->stack = fresh;
    pack_mutex_unlock(&ctx->mutex);

    stack_free(&old);
    return MOTECH_OK;
}

void Pack_Unmount(MoTechVfs *vfs)
{
    if (!vfs) return;
    PackContext **link = &g_contexts;
    while (*link && (*link)->vfs != vfs) link = &(*link)->next;
    PackContext *ctx = *link;
    if (!ctx) return;
    *link = ctx->next;
    motech_vfs_set_fs(vfs, nullptr);
    pack_mutex_lock(&ctx->mutex);
    stack_free(&ctx->stack);
    pack_mutex_unlock(&ctx->mutex);
    pack_mutex_destroy(&ctx->mutex);
    free(ctx);
    Pack_AdditiveClose();
}

bool Pack_MountedLayerAt(size_t index, Pack_MountedLayer *out)
{
    /* The additive packs belong to one mount, so there is never a second one. */
    if (!g_contexts || index >= g_contexts->stack.count) return false;
    const PackLayer *layer = &g_contexts->stack.layers[index];
    *out = (Pack_MountedLayer){.role = layer->role, .id = layer->id, .dir = layer->dir, .pk3 = layer->pk3};
    return true;
}

size_t Pack_MountedEditions(const MoTechVfs *vfs, char out[][64], size_t cap)
{
    PackContext *ctx = find_context(vfs);
    if (!ctx) return 0;
    pack_mutex_lock(&ctx->mutex);
    size_t total = 0;
    /* Report in priority order (highest edition first). */
    for (size_t i = ctx->stack.count; i-- > 0;) {
        const PackLayer *l = &ctx->stack.layers[i];
        if (l->role != PACK_ROLE_GAME || !l->edition[0]) continue;
        if (out && total < cap) copy_edition(out[total], l->edition);
        ++total;
    }
    pack_mutex_unlock(&ctx->mutex);
    return total;
}

static size_t count_files_recursive(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    size_t total = 0;
    for (const struct dirent *e; (e = readdir(d)) != nullptr;) {
        if (e->d_name[0] == '.') continue;
        char full[PACK_PATH_MAX];
        if (snprintf(full, sizeof full, "%s/%s", dir, e->d_name) >= (int)sizeof full) continue;
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
            total += count_files_recursive(full);
        else if (S_ISREG(st.st_mode))
            ++total;
    }
    closedir(d);
    return total;
}

size_t Pack_OverrideFileCount(const char *user_dir, const char *game_id)
{
    if (!given(user_dir) || !given(game_id)) return 0;
    char dir[PACK_PATH_MAX];
    if (snprintf(dir, sizeof dir, "%s/overrides/%s", user_dir, game_id) >= (int)sizeof dir) return 0;
    return count_files_recursive(dir);
}

MoTechPluginInfo Pack_Plugin(MoTechVfs *vfs)
{
    if (vfs) {
        memset(&pack_api, 0, sizeof pack_api);
        motech_vfs_pack_api(vfs, &pack_api);
    }
    return (MoTechPluginInfo){
        /* MOTECH_TABLE_HEADER spelled with unsigned operands only: MOTECH_ABI_VERSION shifts by a signed count. */
        .table = {(uint32_t)sizeof(MoTechPluginInfo), MOTECH_ABI_MAJOR * 65536u | MOTECH_ABI_MINOR},
        .kind = MOTECH_PLUGIN_PACK,
        .api_size = sizeof pack_api,
        .name = "monkeywars-pack",
        .api = vfs ? &pack_api : nullptr,
    };
}
