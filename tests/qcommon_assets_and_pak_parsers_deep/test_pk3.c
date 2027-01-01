/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layered mount over damaged trees of .pk3 packs. */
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
    set16(a->bytes + at + 8, (uint32_t)count);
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
    mounts(root);
    (void)nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
    return deep_failures ? 1 : 0;
}
