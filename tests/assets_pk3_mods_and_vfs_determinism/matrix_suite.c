/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The determinism matrix. Each cell is a fresh process whose heap blocks and stack hold one poison
 * byte, over a fresh tree written forwards or backwards. Its transcript of statuses, listings and
 * content hashes must match every other.
 */
#include "fixture.h"

#include <malloc.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "assets/pack_pk3.h"
#include "assets/pack_plugin.h"
#include "motech/pack.h"
#include "qcommon/pack_mods.h"
#include "../test_text.h"

/* The link option --wrap sends each malloc and realloc of the linked units to the symbol in the
 * quotes. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *block, size_t size) __asm__("__real_realloc");
void *poisoned_malloc(size_t size) __asm__("__wrap_malloc");
void *poisoned_realloc(void *block, size_t size) __asm__("__wrap_realloc");

static int poison_byte = -1;
static size_t poisoned_blocks;

void *poisoned_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block && poison_byte >= 0) {
        memset(block, poison_byte, size);
        ++poisoned_blocks;
    }
    return block;
}

void *poisoned_realloc(void *block, size_t size) {
    const size_t kept = block ? malloc_usable_size(block) : 0;
    unsigned char *grown = real_realloc(block, size);
    if (grown && poison_byte >= 0 && size > kept)
        memset(grown + kept, poison_byte, size - kept);
    return grown;
}

[[gnu::noinline]] static void poison_stack(void) {
    volatile unsigned char frame[256u * 1024u];
    for (size_t i = 0; i < sizeof frame; ++i)
        frame[i] = (unsigned char)poison_byte;
}

typedef struct {
    char text[32768];
    size_t used;
} Transcript;

static void note(Transcript *t, const char *what, const char *detail, long value) {
    const int n =
        snprintf(t->text + t->used, sizeof t->text - t->used, "%s %s %ld\n", what, detail, value);
    if (n < 0 || (size_t)n >= sizeof t->text - t->used)
        exit(2);
    t->used += (size_t)n;
}

static void note_bytes(Transcript *t, const char *what, const void *data, size_t size) {
    MoTechDigest digest;
    char hex[65];
    motech_pack_sha256(data, size, &digest);
    motech_pack_digest_hex(&digest, hex);
    note(t, what, hex, (long)size);
}

typedef struct {
    Transcript *transcript;
    const MoTechVfs *vfs;
} Walk;

static void note_path(void *user, const char *path, size_t layer) {
    const Walk *walk = user;
    note(walk->transcript, "list", path, (long)layer);
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(walk->vfs, path, &data, &size);
    note(walk->transcript, "read", path, status);
    if (status == MOTECH_OK)
        note_bytes(walk->transcript, "body", data, size);
    motech_vfs_free(data);
}

static void note_vfs(Transcript *t, const MoTechVfs *vfs, const char *label) {
    note(t, "stack", label, (long)motech_vfs_layer_count(vfs));
    Walk walk = {t, vfs};
    note(t, "walk", label, motech_vfs_list(vfs, "", note_path, &walk));
    MoTechDigest digest;
    char hex[65] = "-";
    const int status = motech_vfs_manifest(vfs, &digest);
    if (status == MOTECH_OK)
        motech_pack_digest_hex(&digest, hex);
    note(t, "manifest", hex, status);
    char editions[8][64];
    const size_t count = Pack_MountedEditions(vfs, editions, 8);
    for (size_t i = 0; i < count && i < 8; ++i)
        note(t, "edition", editions[i], (long)i);
}

static int note_child(void *user, const char *name) {
    note(user, "child", name, 0);
    return MOTECH_OK;
}

static void note_archive(Transcript *t, const char *root, const char *rel) {
    char path[FX_PATH];
    fx_join(path, root, rel);
    for (int mapped = 0; mapped < 2; ++mapped) {
        char error[96] = "";
        Pack_Pk3 *pk3 = mapped ? Pack_Pk3Open(path, error, sizeof error)
                               : Pack_Pk3OpenPread(path, error, sizeof error);
        note(t, "open", rel, pk3 != nullptr);
        note(t, "error", error, mapped);
        if (!pk3)
            continue;
        for (size_t i = 0; i < Pack_Pk3Count(pk3); ++i) {
            void *data = nullptr;
            size_t size = 0;
            const char *name = Pack_Pk3Name(pk3, i);
            const int status = Pack_Pk3Read(pk3, name, 4096, &data, &size);
            note(t, "entry", name, status);
            if (status == MOTECH_OK)
                note_bytes(t, "body", data, size + 1u); /* with the closing NUL */
            free(data);
        }
        note(t, "dir", rel, Pack_Pk3ListDir(pk3, "", note_child, t));
        note(t, "verify", error, Pack_Pk3Verify(pk3, error, sizeof error));
        Pack_Pk3Close(pk3);
    }
}

typedef struct {
    const char *rel;
    const char *body; /* nullptr for an archive */
    const char *entry;
    const char *entry_body;
} Item;

static const Item k_items[] = {
    {"games/ragewars/us.pk3", nullptr, "data/shared.json", "{\"from\":\"us\"}"},
    {"games/ragewars/eu.pk3", nullptr, "data/shared.json", "{\"from\":\"eu\"}"},
    {"games/ragewars/zz.pk3", nullptr, "data/zz.json", "{}"},
    {"games/ragewars/aa.pk3", nullptr, "data/zz.json", "[]"},
    {"overrides/ragewars/data/over.json", "{\"from\":\"override\"}", nullptr, nullptr},
    {"overrides/ragewars/data/deep/z.json", "[1]", nullptr, nullptr},
    {"overrides/ragewars/data/deep/a.json", "[2]", nullptr, nullptr},
    {"mods/beta/b.pk3", nullptr, "data/shared.json", "{\"from\":\"beta-b\"}"},
    {"mods/beta/a.pk3", nullptr, "data/shared.json", "{\"from\":\"beta-a\"}"},
    {"mods/beta/data/loose.json", "{\"from\":\"beta\"}", nullptr, nullptr},
    {"mods/alpha/data/shared.json", "{\"from\":\"alpha\"}", nullptr, nullptr},
    {"mods/gamma/data/broken.json", "{", nullptr, nullptr},
    {"damaged/short.pk3", "not an archive, but long enough to be searched for one", nullptr,
     nullptr},
};
enum { ITEMS = sizeof k_items / sizeof k_items[0] };

static void write_items(const char *root, bool backwards) {
    for (size_t i = 0; i < ITEMS; ++i) {
        const Item *item = &k_items[backwards ? ITEMS - 1 - i : i];
        if (item->body) {
            fx_text(root, item->rel, item->body);
        } else {
            const FxEntry entry = {.name = item->entry, .body = item->entry_body};
            fx_pk3(root, item->rel, &entry, 1);
        }
    }
}

static void scenario(Transcript *t, const char *root) {
    note_archive(t, root, "games/ragewars/us.pk3");
    note_archive(t, root, "damaged/short.pk3");

    note(t, "mods", "open", Mods_Open(root, "beta", nullptr));
    for (int i = 0; i < Mods_Count(); ++i)
        note(t, "mod", Mods_Id(i), Mods_Current());
    Mods_Close();

    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        exit(2);
    note(t, "mount", "missing", Pack_Mount(vfs, root, "absent"));
    note(t, "mount", "vanilla", Pack_Mount(vfs, root, nullptr));
    note_vfs(t, vfs, "vanilla");
    static const char *const mods[] = {"alpha", "beta", "gamma", "Bad", "absent", ""};
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; ++i) {
        note(t, "reload", mods[i], Pack_Reload(vfs, root, "ragewars", mods[i]));
        note_vfs(t, vfs, mods[i]);
    }
    Pack_Unmount(vfs);
    note_vfs(t, vfs, "unmounted");
    motech_vfs_destroy(vfs);
}

void matrix_child(const char *poison, const char *order, const char *transcript_path) {
    poison_byte = (int)strtol(poison, nullptr, 16);
    /* A link without the wrap options would leave every block unpoisoned and the matrix vacuous. */
    void *volatile probe = malloc(64);
    CHECK(probe && poisoned_blocks == 1);
    free(probe);

    char root[FX_PATH];
    fx_tree(root);
    write_items(root, strcmp(order, "backwards") == 0);
    static Transcript transcript;
    const size_t before = poisoned_blocks;
    poison_stack();
    scenario(&transcript, root);
    CHECK(poisoned_blocks > before + 50u);
    fx_drop(root);

    FILE *out = fopen(transcript_path, "wb");
    if (!out || fwrite(transcript.text, 1, transcript.used, out) != transcript.used ||
        fclose(out) != 0)
        exit(2);
}

static pid_t start_cell(const char *self, const char *poison, const char *order, const char *path) {
    Test_Flush(nullptr);
    const pid_t pid = fork();
    if (pid == 0) {
        (void)execl(self, self, "child", poison, order, path, (char *)nullptr);
        _exit(127);
    }
    return pid;
}

void matrix_suite(const char *self) {
    char root[FX_PATH];
    fx_tree(root);
    static const char *const cells[][2] = {
        {"a5", "forwards"}, {"5a", "forwards"}, {"a5", "backwards"}, {"5a", "backwards"}};
    enum { CELLS = sizeof cells / sizeof cells[0] };
    void *first = nullptr;
    size_t first_size = 0;
    char paths[CELLS][FX_PATH];
    pid_t pids[CELLS];
    for (int i = 0; i < CELLS; ++i) {
        char name[32];
        Test_Text(name, sizeof name, "cell%d.txt", i);
        fx_join(paths[i], root, name);
        pids[i] = start_cell(self, cells[i][0], cells[i][1], paths[i]);
    }
    for (int i = 0; i < CELLS; ++i) {
        int status = -1;
        CHECK(pids[i] > 0 && waitpid(pids[i], &status, 0) == pids[i]);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
        void *data = nullptr;
        size_t size = 0;
        const MoTechFs *fs = motech_fs_host();
        CHECK(fs->read(fs->self, paths[i], 1u << 20u, &data, &size) == MOTECH_OK && size > 1000);
        if (i == 0) {
            first = data;
            first_size = size;
            continue;
        }
        CHECK(data && first && size == first_size && memcmp(data, first, size) == 0);
        free(data);
    }
    if (first) {
        MoTechDigest digest;
        char hex[65];
        motech_pack_sha256(first, first_size, &digest);
        motech_pack_digest_hex(&digest, hex);
        (void)printf("transcript %zu bytes, sha256 %s\n", first_size, hex);
    }
    free(first);
    fx_drop(root);
}
