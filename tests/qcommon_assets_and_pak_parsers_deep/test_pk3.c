/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mutated and hostile .pk3 archives in both read modes, and the layered mount over damaged trees.
 */
#include "assets/pack_pk3.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"

#include <ftw.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../test_text.h"
#include "deep_check.h"
#include "motech/status.h"

enum { ENTRIES = 5, ARCHIVE_MAX = 2048 };

typedef struct {
    uint8_t bytes[ARCHIVE_MAX];
    size_t size;
} Archive;

static void set16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

static void set32(uint8_t *p, uint32_t v) {
    set16(p, v);
    set16(p + 2, v >> 16u);
}

static uint32_t crc(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = (c & 1u) ? 0xEDB88320u ^ (c >> 1u) : c >> 1u;
    }
    return ~c;
}

/* A STORE archive whose entry i holds its own name as data. */
static void build(Archive *a, const char *const *names, size_t count) {
    memset(a, 0, sizeof *a);
    size_t at = 0, local[ENTRIES + 1] = {0};
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        uint8_t *h = a->bytes + at;
        local[i] = at;
        set32(h, 0x04034b50u);
        set16(h + 26, (uint32_t)length);
        memcpy(h + 30, names[i], length);
        memcpy(h + 30 + length, names[i], length);
        at += 30u + 2u * length;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        uint8_t *h = a->bytes + at;
        set32(h, 0x02014b50u);
        set32(h + 16, crc((const uint8_t *)names[i], length));
        set32(h + 20, (uint32_t)length);
        set32(h + 24, (uint32_t)length);
        set16(h + 28, (uint32_t)length);
        set32(h + 42, (uint32_t)local[i]);
        memcpy(h + 46, names[i], length);
        at += 46u + length;
    }
    set32(a->bytes + at, 0x06054b50u);
    set16(a->bytes + at + 10, (uint32_t)count);
    set32(a->bytes + at + 12, (uint32_t)(at - directory));
    set32(a->bytes + at + 16, (uint32_t)directory);
    a->size = at + 22u;
}

static void save(const char *path, const uint8_t *bytes, size_t size) {
    Test_Remove(path);
    FILE *f = fopen(path, "wb");
    if (!f || (size && fwrite(bytes, 1, size, f) != size) || fclose(f) != 0)
        exit(2);
}

typedef struct {
    int count;
    int stop_after;
    char names[16][64];
} Listing;

static int collect(void *user, const char *name) {
    Listing *l = user;
    if (l->count < 16)
        Test_Text(l->names[l->count], sizeof l->names[0], "%s", name);
    return ++l->count == l->stop_after ? 7 : 0;
}

/* Every query on whatever the reader accepted stays inside the archive. */
static void exercise(Pack_Pk3 *pk3) {
    char err[32];
    (void)Pack_Pk3Verify(pk3, err, sizeof err);
    for (size_t i = 0; i < Pack_Pk3Count(pk3); ++i) {
        const char *name = Pack_Pk3Name(pk3, i);
        EXPECT(name != NULL && Pack_Pk3Exists(pk3, name));
        void *data = NULL;
        size_t size = 0;
        if (Pack_Pk3Read(pk3, name, ARCHIVE_MAX, &data, &size) == MOTECH_OK)
            EXPECT(size <= ARCHIVE_MAX && ((uint8_t *)data)[size] == 0);
        free(data);
    }
    Listing l = {0};
    (void)Pack_Pk3ListDir(pk3, "", collect, &l);
    (void)Pack_Pk3ListDir(pk3, "d", collect, &l);
}

static const char *const k_names[] = {"a.txt", "d/e/f.bin", "d/g", "h", "maps/x.y"};

static void mutation(const char *path) {
    Archive good;
    build(&good, k_names, ENTRIES);
    static const uint8_t values[] = {0x00, 0x01, 0x2E, 0x2F, 0x5C, 0x7F, 0x80, 0xFF};
    for (size_t at = 0; at < good.size; ++at) {
        for (size_t v = 0; v < sizeof values; ++v) {
            Archive bad = good;
            bad.bytes[at] = values[v];
            save(path, bad.bytes, bad.size);
            char err[64];
            Pack_Pk3 *pk3 = (at + v) % 2u ? Pack_Pk3Open(path, err, sizeof err)
                                          : Pack_Pk3OpenPread(path, err, sizeof err);
            if (pk3)
                exercise(pk3);
            Pack_Pk3Close(pk3);
        }
    }
}

static void queries(const char *path) {
    Archive a;
    build(&a, k_names, ENTRIES);
    save(path, a.bytes, a.size);
    for (int mode = 0; mode < 2; ++mode) {
        char err[64] = "";
        Pack_Pk3 *pk3 =
            mode ? Pack_Pk3OpenPread(path, err, sizeof err) : Pack_Pk3Open(path, NULL, 0);
        EXPECT(pk3 != NULL);
        if (!pk3)
            continue;
        EXPECT(Pack_Pk3IsMapped(pk3) == (mode == 0));
        EXPECT(Pack_Pk3Count(pk3) == ENTRIES && Pack_Pk3Verify(pk3, NULL, 0) == MOTECH_OK);
        EXPECT(Pack_Pk3Name(pk3, ENTRIES) == NULL && Pack_Pk3Name(pk3, SIZE_MAX) == NULL);
        static const char *const absent[] = {"",  "A.TXT", "a.txt/",   "/a.txt",
                                             "d", "d/e",   "../a.txt", "a.tx"};
        for (size_t i = 0; i < sizeof absent / sizeof *absent; ++i)
            EXPECT(!Pack_Pk3Exists(pk3, absent[i]));
        EXPECT(Pack_Pk3HasDir(pk3, "d") && Pack_Pk3HasDir(pk3, "d/e") && !Pack_Pk3HasDir(pk3, "h"));
        char huge[2048];
        memset(huge, 'q', sizeof huge - 1u);
        huge[sizeof huge - 1u] = '\0';
        EXPECT(!Pack_Pk3HasDir(pk3, huge) && !Pack_Pk3Exists(pk3, huge));
        Listing l = {0};
        EXPECT(Pack_Pk3ListDir(pk3, huge, collect, &l) == MOTECH_ERR_INVALID);
        EXPECT(Pack_Pk3ListDir(pk3, "nothing", collect, &l) == MOTECH_OK && l.count == 0);
        EXPECT(Pack_Pk3ListDir(pk3, "d", collect, &l) == MOTECH_OK && l.count == 2);
        l = (Listing){.stop_after = 1};
        EXPECT(Pack_Pk3ListDir(pk3, NULL, collect, &l) == 7 && l.count == 1);
        void *data = (void *)&l;
        size_t size = 9;
        EXPECT(Pack_Pk3Read(pk3, "h", 0, &data, &size) == MOTECH_ERR_FORMAT && data == NULL &&
               size == 0);
        EXPECT(Pack_Pk3Read(pk3, "gone", 9, &data, &size) == MOTECH_ERR_NOT_FOUND);
        EXPECT(Pack_Pk3Read(pk3, NULL, 9, &data, &size) == MOTECH_ERR_INVALID);
        EXPECT(Pack_Pk3Read(pk3, "h", 9, NULL, &size) == MOTECH_ERR_INVALID);
        Pack_Pk3Close(pk3);
    }
    EXPECT(Pack_Pk3Open(NULL, NULL, 0) == NULL && Pack_Pk3Open("", NULL, 0) == NULL);
    EXPECT(Pack_Pk3Open(".", NULL, 0) == NULL);
    char tiny[2] = "x";
    EXPECT(Pack_Pk3Open("deep_no_such.pk3", tiny, 1) == NULL && tiny[0] == '\0');
    Pack_Pk3Close(NULL);
    EXPECT(!Pack_Pk3IsMapped(NULL) && Pack_Pk3Count(NULL) == 0 && Pack_Pk3Name(NULL, 0) == NULL);
    EXPECT(!Pack_Pk3Exists(NULL, "h") && !Pack_Pk3HasDir(NULL, ""));
    EXPECT(Pack_Pk3ListDir(NULL, "", collect, NULL) == MOTECH_ERR_INVALID);
    EXPECT(Pack_Pk3Verify(NULL, NULL, 0) == MOTECH_ERR_INVALID);
}

static void hostile_names(const char *path) {
    static const char *const bad[] = {"/a", "../a", "a/../b", "a//b", "./a", "a/.", "a\\b", "a/.."};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        Archive a;
        build(&a, &bad[i], 1);
        save(path, a.bytes, a.size);
        EXPECT(Pack_Pk3Open(path, NULL, 0) == NULL);
    }
    static const char *const twice[] = {"a", "b", "a"};
    Archive a;
    build(&a, twice, 3);
    save(path, a.bytes, a.size);
    EXPECT(Pack_Pk3Open(path, NULL, 0) == NULL);
    build(&a, NULL, 0);
    save(path, a.bytes, a.size);
    Pack_Pk3 *empty = Pack_Pk3Open(path, NULL, 0);
    EXPECT(empty != NULL && Pack_Pk3Count(empty) == 0 && !Pack_Pk3Exists(empty, "a"));
    Pack_Pk3Close(empty);
}

static int remove_entry(const char *path, const struct stat *info, int flag, struct FTW *walk) {
    return remove(path);
}

static void make_dir(const char *root, const char *below) {
    char path[512];
    Test_Text(path, sizeof path, "%s/%s", root, below);
    if (mkdir(path, 0700) != 0)
        exit(2);
}

static void mounts(const char *root) {
    char user[64], path[512];
    Test_Text(user, sizeof user, "%s/user", root);
    if (mkdir(user, 0700) != 0)
        exit(2);
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        exit(2);
    static const char *const bad_ids[] = {"", "..", "a/b", "a.b", "A B"};
    for (size_t i = 0; i < sizeof bad_ids / sizeof *bad_ids; ++i) {
        EXPECT(Pack_MountGame(vfs, user, bad_ids[i], NULL) == MOTECH_ERR_INVALID);
        if (bad_ids[i][0])
            EXPECT(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, bad_ids[i]) == MOTECH_ERR_INVALID);
    }
    char huge[8192];
    memset(huge, 'u', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    EXPECT(Pack_MountGame(vfs, huge, COM_GAME_RAGEWARS, NULL) == MOTECH_ERR_INVALID);
    EXPECT(Pack_MountGame(NULL, user, COM_GAME_RAGEWARS, NULL) == MOTECH_ERR_INVALID &&
           Pack_MountGame(vfs, NULL, COM_GAME_RAGEWARS, NULL) == MOTECH_ERR_INVALID);
    EXPECT(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, NULL) == MOTECH_ERR_NOT_FOUND);
    make_dir(user, "games");
    make_dir(user, "games/ragewars");
    EXPECT(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, NULL) == MOTECH_ERR_NOT_FOUND);

    static const char *const served[] = {"data/a.txt", "data/b.txt", "maps/x.y"};
    Archive a;
    build(&a, served, 3);
    Test_Text(path, sizeof path, "%s/games/ragewars/us.pk3", user);
    save(path, a.bytes, a.size);
    EXPECT(Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, NULL) == MOTECH_OK);
    void *data = NULL;
    size_t size = 0;
    EXPECT(motech_vfs_read(vfs, "data/a.txt", &data, &size) == MOTECH_OK && size == 10);
    motech_vfs_free(data);
    data = NULL;
    /* The engine serves no path outside the pack layout, though the archive holds it. */
    EXPECT(motech_vfs_read(vfs, "maps/x.y", &data, &size) == MOTECH_ERR_FORMAT);
    char editions[1][64];
    EXPECT(Pack_MountedEditions(vfs, editions, 1) == 1 && strcmp(editions[0], "us") == 0);
    EXPECT(Pack_MountedEditions(vfs, NULL, 0) == 1);

    /* A damaged pack that arrives later is refused and the mounted stack stays. */
    Test_Text(path, sizeof path, "%s/games/ragewars/zz.pk3", user);
    save(path, a.bytes, a.size / 2u);
    EXPECT(Pack_Reload(vfs, user, "ragewars", NULL) == MOTECH_ERR_FORMAT);
    EXPECT(Pack_MountedEditions(vfs, NULL, 0) == 1);
    save(path, a.bytes, 0);
    EXPECT(Pack_Reload(vfs, user, "ragewars", NULL) == MOTECH_ERR_FORMAT);
    if (remove(path) != 0)
        exit(2);
    EXPECT(Pack_Reload(vfs, user, "ragewars", "nomod") == MOTECH_ERR_NOT_FOUND);
    data = NULL;
    EXPECT(motech_vfs_read(vfs, "data/b.txt", &data, &size) == MOTECH_OK && size == 10);
    motech_vfs_free(data);

    EXPECT(Pack_OverrideFileCount(user, "ragewars") == 0);
    EXPECT(Pack_OverrideFileCount(NULL, "ragewars") == 0 &&
           Pack_OverrideFileCount(user, NULL) == 0);
    EXPECT(Pack_OverrideFileCount(huge, "ragewars") == 0);
    Pack_Unmount(vfs);
    Pack_Unmount(vfs);
    Pack_Unmount(NULL);
    EXPECT(Pack_MountedEditions(vfs, NULL, 0) == 0);
    motech_vfs_destroy(vfs);
}

int main(void) {
    char root[] = "deep_pk3_XXXXXX";
    if (!mkdtemp(root))
        return 2;
    char path[64];
    Test_Text(path, sizeof path, "%s/a.pk3", root);
    queries(path);
    hostile_names(path);
    mutation(path);
    mounts(root);
    (void)nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
    return deep_failures ? 1 : 0;
}
