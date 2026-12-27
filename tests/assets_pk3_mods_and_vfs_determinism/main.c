/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Entry point and fixtures of the PK3, mod and VFS determinism tests. The first argument names the
 * suite. */
#include "fixture.h"

#include <sys/types.h>
#include <unistd.h>

int fx_failures;

void fx_put_le16(uint8_t *at, uint32_t value) {
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8u);
}

void fx_put_le32(uint8_t *at, uint32_t value) {
    fx_put_le16(at, value);
    fx_put_le16(at + 2, value >> 16u);
}

static uint32_t crc32_of(const char *data, size_t size) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= (unsigned char)data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1u) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static void append(FxZip *zip, const void *data, size_t size) {
    if (size > sizeof zip->bytes - zip->size)
        exit(2);
    memcpy(zip->bytes + zip->size, data, size);
    zip->size += size;
}

void fx_zip_build(FxZip *zip, const FxEntry *entries, size_t count) {
    if (count > FX_ZIP_ENTRIES)
        exit(2);
    memset(zip, 0, sizeof *zip);
    for (size_t i = 0; i < count; ++i) {
        const size_t name_len = strlen(entries[i].name);
        const size_t size = strlen(entries[i].body);
        uint8_t head[30] = {'P', 'K', 3, 4};
        fx_put_le16(head + 6, entries[i].flags);
        fx_put_le16(head + 8, entries[i].method);
        fx_put_le32(head + 14, crc32_of(entries[i].body, size));
        fx_put_le32(head + 18, (uint32_t)size);
        fx_put_le32(head + 22, (uint32_t)size);
        fx_put_le16(head + 26, (uint32_t)name_len);
        zip->local_at[i] = zip->size;
        append(zip, head, sizeof head);
        append(zip, entries[i].name, name_len);
        append(zip, entries[i].body, size);
    }
    zip->cd_at = zip->size;
    for (size_t i = 0; i < count; ++i) {
        const size_t name_len = strlen(entries[i].name);
        const size_t size = strlen(entries[i].body);
        uint8_t record[46] = {'P', 'K', 1, 2};
        fx_put_le16(record + 8, entries[i].flags);
        fx_put_le16(record + 10, entries[i].method);
        fx_put_le32(record + 16, crc32_of(entries[i].body, size));
        fx_put_le32(record + 20, (uint32_t)size);
        fx_put_le32(record + 24, (uint32_t)size);
        fx_put_le16(record + 28, (uint32_t)name_len);
        fx_put_le32(record + 42, (uint32_t)zip->local_at[i]);
        zip->record_at[i] = zip->size;
        append(zip, record, sizeof record);
        append(zip, entries[i].name, name_len);
    }
    uint8_t end[22] = {'P', 'K', 5, 6};
    fx_put_le16(end + 8, (uint32_t)count);
    fx_put_le16(end + 10, (uint32_t)count);
    fx_put_le32(end + 12, (uint32_t)(zip->size - zip->cd_at));
    fx_put_le32(end + 16, (uint32_t)zip->cd_at);
    zip->eocd_at = zip->size;
    append(zip, end, sizeof end);
}

void fx_join(char out[FX_PATH], const char *root, const char *rel) {
    if (snprintf(out, FX_PATH, "%s/%s", root, rel) >= FX_PATH)
        exit(2);
}

void fx_tree(char root[FX_PATH]) {
    const char *tmp = getenv("TMPDIR");
    fx_join(root, tmp && *tmp ? tmp : "/tmp", "mw-vfs-det-XXXXXX");
    if (!mkdtemp(root)) {
        perror("mkdtemp");
        exit(2);
    }
}

void fx_drop(const char *root) {
    const MoTechFs *fs = motech_fs_host();
    CHECK(fs->remove_all(fs->self, root) == MOTECH_OK);
}

void fx_put(const char *root, const char *rel, const void *data, size_t size) {
    if (motech_fs_write_file(motech_fs_host(), root, rel, data, size) != MOTECH_OK) {
        (void)fprintf(stderr, "cannot write %s\n", rel);
        exit(2);
    }
}

void fx_text(const char *root, const char *rel, const char *text) {
    fx_put(root, rel, text, strlen(text));
}

void fx_pk3(const char *root, const char *rel, const FxEntry *entries, size_t count) {
    FxZip zip;
    fx_zip_build(&zip, entries, count);
    fx_put(root, rel, zip.bytes, zip.size);
}

void fx_mkdir(const char *root, const char *rel) {
    char path[FX_PATH];
    fx_join(path, root, rel);
    if (motech_fs_mkdirs(motech_fs_host(), path) != MOTECH_OK)
        exit(2);
}

int main(int argc, char **argv) {
    const char *suite = argc > 1 ? argv[1] : "";
    if (strcmp(suite, "pk3") == 0) {
        pk3_suite();
    } else if (strcmp(suite, "mods") == 0) {
        mods_suite();
    } else if (strcmp(suite, "vfs") == 0) {
        vfs_suite();
    } else if (strcmp(suite, "matrix") == 0) {
        if (argc != 3)
            return 2;
        matrix_suite(argv[2]);
    } else if (strcmp(suite, "child") == 0 && argc == 5) {
        matrix_child(argv[2], argv[3], argv[4]);
    } else {
        (void)fprintf(stderr, "usage: %s pk3|mods|vfs|matrix <folder>\n", argv[0]);
        return 2;
    }
    return fx_failures ? 1 : 0;
}
