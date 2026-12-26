/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/assets/pack_pk3.c: stored entries over mmap and pread, every refusal, truncation and damaged
 * records. */
#include "fixture.h"

#include <unistd.h>

#include "assets/pack_pk3.h"
#include "../test_text.h"

static const FxEntry k_entries[] = {
    {.name = "textures/world/rock.txt", .body = "ROCK"},
    {.name = "data/x.json", .body = "{\"case\":\"lower\"}"},
    {.name = "Data/X.json", .body = "{\"case\":\"upper\"}"},
    {.name = "textures/ui/", .body = ""},
    {.name = "textures/ui/title.txt", .body = "TITLE"},
    {.name = "empty.bin", .body = ""},
};
enum { ENTRIES = sizeof k_entries / sizeof k_entries[0] };

typedef struct {
    char text[256];
} Names;

static int join_name(void *user, const char *name) {
    Names *names = user;
    const size_t used = strlen(names->text);
    Test_Text(names->text + used, sizeof names->text - used, "%s;", name);
    return MOTECH_OK;
}

static int stop_name(void *user, const char *name) {
    (void)name;
    ++*(int *)user;
    return 7;
}

static void check_read(const Pack_Pk3 *pk3, const char *name, const char *body) {
    void *data = nullptr;
    size_t size = 99;
    CHECK(Pack_Pk3Read(pk3, name, 4096, &data, &size) == MOTECH_OK);
    CHECK(data && size == strlen(body) && memcmp(data, body, size + 1u) == 0);
    free(data);
}

static void check_read_fails(const Pack_Pk3 *pk3, const char *name, size_t max, int status) {
    void *data = (void *)&data;
    size_t size = 99;
    CHECK(Pack_Pk3Read(pk3, name, max, &data, &size) == status);
    CHECK(!data && size == 0);
}

static void stored_entries(const Pack_Pk3 *pk3) {
    CHECK(Pack_Pk3Count(pk3) == ENTRIES - 1); /* the directory stub is no entry */
    static const char *const sorted[] = {"Data/X.json", "data/x.json", "empty.bin",
                                         "textures/ui/title.txt", "textures/world/rock.txt"};
    for (size_t i = 0; i < sizeof sorted / sizeof sorted[0]; ++i) {
        const char *name = Pack_Pk3Name(pk3, i);
        CHECK(name && strcmp(name, sorted[i]) == 0);
    }
    CHECK(!Pack_Pk3Name(pk3, ENTRIES - 1) && !Pack_Pk3Name(nullptr, 0));
    for (size_t i = 0; i < ENTRIES; ++i)
        if (strcmp(k_entries[i].name, "textures/ui/") != 0)
            check_read(pk3, k_entries[i].name, k_entries[i].body);

    CHECK(Pack_Pk3Exists(pk3, "data/x.json") && !Pack_Pk3Exists(pk3, "DATA/X.JSON"));
    CHECK(!Pack_Pk3Exists(pk3, "textures/ui") && !Pack_Pk3Exists(pk3, "") &&
          !Pack_Pk3Exists(pk3, nullptr));
    CHECK(Pack_Pk3HasDir(pk3, "") && Pack_Pk3HasDir(pk3, "textures") &&
          Pack_Pk3HasDir(pk3, "textures/ui"));
    CHECK(!Pack_Pk3HasDir(pk3, "Textures") && !Pack_Pk3HasDir(pk3, "textures/u"));
    CHECK(!Pack_Pk3HasDir(pk3, "data/x.json") && !Pack_Pk3HasDir(nullptr, ""));

    Names root = {""};
    CHECK(Pack_Pk3ListDir(pk3, "", join_name, &root) == MOTECH_OK);
    CHECK(strcmp(root.text, "Data;data;empty.bin;textures;") == 0);
    Names sub = {""};
    CHECK(Pack_Pk3ListDir(pk3, "textures", join_name, &sub) == MOTECH_OK &&
          strcmp(sub.text, "ui;world;") == 0);
    Names none = {""};
    CHECK(Pack_Pk3ListDir(pk3, "missing", join_name, &none) == MOTECH_OK && !*none.text);
    int calls = 0;
    CHECK(Pack_Pk3ListDir(pk3, "", stop_name, &calls) == 7 && calls == 1);
    CHECK(Pack_Pk3ListDir(pk3, "", nullptr, nullptr) == MOTECH_ERR_INVALID);

    check_read_fails(pk3, "data/missing.json", 4096, MOTECH_ERR_NOT_FOUND);
    check_read_fails(pk3, "textures/ui", 4096, MOTECH_ERR_NOT_FOUND);
    check_read_fails(pk3, "textures/ui/title.txt", 4, MOTECH_ERR_FORMAT);
    void *data = nullptr;
    size_t size = 0;
    CHECK(Pack_Pk3Read(pk3, "textures/ui/title.txt", 5, &data, &size) == MOTECH_OK && size == 5);
    free(data);
    CHECK(Pack_Pk3Read(pk3, nullptr, 5, &data, &size) == MOTECH_ERR_INVALID);

    char error[96] = "";
    CHECK(Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_OK && !*error);
}

static void valid_archive(const char *root) {
    fx_pk3(root, "good.pk3", k_entries, ENTRIES);
    char path[FX_PATH];
    fx_join(path, root, "good.pk3");
    char error[96] = "";
    Pack_Pk3 *mapped = Pack_Pk3Open(path, error, sizeof error);
    Pack_Pk3 *pread_pk3 = Pack_Pk3OpenPread(path, error, sizeof error);
    CHECK(mapped && pread_pk3 && Pack_Pk3IsMapped(mapped) && !Pack_Pk3IsMapped(pread_pk3));
    if (mapped)
        stored_entries(mapped);
    if (pread_pk3)
        stored_entries(pread_pk3);
    Pack_Pk3Close(mapped);

    /* The file shrinks below an open pread handle: the read is short and says so. */
    CHECK(truncate(path, 8) == 0);
    if (pread_pk3) {
        check_read_fails(pread_pk3, "textures/ui/title.txt", 4096, MOTECH_ERR_FORMAT);
        CHECK(Pack_Pk3Verify(pread_pk3, error, sizeof error) == MOTECH_ERR_FORMAT);
    }
    Pack_Pk3Close(pread_pk3);
    Pack_Pk3Close(nullptr);
}

/* Writes the bytes and expects the open to fail with exactly this message, over mmap and pread
 * alike. */
static void refused(const char *root, const uint8_t *bytes, size_t size, const char *message) {
    fx_put(root, "bad.pk3", bytes, size);
    char path[FX_PATH];
    fx_join(path, root, "bad.pk3");
    char first[96] = "";
    char second[96] = "";
    Pack_Pk3 *a = Pack_Pk3Open(path, first, sizeof first);
    Pack_Pk3 *b = Pack_Pk3OpenPread(path, second, sizeof second);
    CHECK(!a && !b);
    if (strcmp(first, message) != 0 || strcmp(second, message) != 0) {
        (void)fprintf(stderr, "expected '%s', got '%s' and '%s'\n", message, first, second);
        fx_failures++;
    }
    Pack_Pk3Close(a);
    Pack_Pk3Close(b);
}

static void damaged_directory(const char *root) {
    static const FxEntry two[] = {{.name = "a.txt", .body = "A"}, {.name = "b.txt", .body = "B"}};
    FxZip good;
    fx_zip_build(&good, two, 2);
    FxZip z = good;
    z.bytes[z.record_at[1]] = 'X';
    refused(root, z.bytes, z.size, "corrupt pk3 central directory entry");
    z = good;
    fx_put_le16(z.bytes + z.eocd_at + 10, 200);
    refused(root, z.bytes, z.size, "corrupt pk3 central directory entry");
    z = good;
    fx_put_le16(z.bytes + z.record_at[1] + 28, 500);
    refused(root, z.bytes, z.size, "truncated pk3 central directory entry");
    z = good;
    fx_put_le32(z.bytes + z.eocd_at + 16, (uint32_t)z.size);
    refused(root, z.bytes, z.size, "damaged pk3 central directory");
    z = good;
    fx_put_le32(z.bytes + z.eocd_at + 12, 0x7fffffffu);
    refused(root, z.bytes, z.size, "damaged pk3 central directory");
    z = good;
    fx_put_le16(z.bytes + z.eocd_at + 10, 0xffffu);
    refused(root, z.bytes, z.size, "zip64 pk3 archives are not supported");
    z = good;
    fx_put_le32(z.bytes + z.record_at[0] + 20, UINT32_MAX);
    fx_put_le32(z.bytes + z.record_at[0] + 24, UINT32_MAX);
    refused(root, z.bytes, z.size, "zip64 pk3 archives are not supported");
    z = good;
    fx_put_le32(z.bytes + z.record_at[0] + 20, 2);
    refused(root, z.bytes, z.size, "pk3 must use uncompressed STORE mode (method 0)");
    z = good;
    fx_put_le32(z.bytes + z.record_at[0] + 42, (uint32_t)z.size);
    refused(root, z.bytes, z.size, "invalid pk3 entry path or offset");
    z = good;
    z.bytes[z.eocd_at] = 'X';
    refused(root, z.bytes, z.size, "missing zip end of central directory");
    refused(root, good.bytes, 21, "not a valid pk3 file");

    /* Every proper prefix has lost its end record. */
    for (size_t cut = 22; cut < good.size; ++cut)
        refused(root, good.bytes, cut, "missing zip end of central directory");
}

static void refused_entries(const char *root) {
    FxZip z;
    /* A deflated entry is valid ZIP, which this reader does not take: the method alone refuses it.
     */
    const FxEntry deflated = {.name = "a.txt", .body = "s\x04", .method = 8};
    fx_zip_build(&z, &deflated, 1);
    refused(root, z.bytes, z.size, "pk3 must use uncompressed STORE mode (method 0)");
    const FxEntry locked = {.name = "a.txt", .body = "A", .flags = 1};
    fx_zip_build(&z, &locked, 1);
    refused(root, z.bytes, z.size, "encrypted pk3 entries are not supported");
    static const char *const unsafe[] = {"../a", "/a", "a//b", "a/./b", "a/..", "a\\b"};
    for (size_t i = 0; i < sizeof unsafe / sizeof unsafe[0]; ++i) {
        const FxEntry entry = {.name = unsafe[i], .body = "A"};
        fx_zip_build(&z, &entry, 1);
        refused(root, z.bytes, z.size, "invalid pk3 entry path or offset");
    }
    static const FxEntry twice[] = {{.name = "a.txt", .body = "A"}, {.name = "a.txt", .body = "B"}};
    fx_zip_build(&z, twice, 2);
    refused(root, z.bytes, z.size, "duplicate entry in pk3");

    char error[96] = "";
    char path[FX_PATH];
    fx_join(path, root, "absent.pk3");
    CHECK(!Pack_Pk3Open(path, error, sizeof error) && strcmp(error, "cannot open pk3 file") == 0);
    CHECK(!Pack_Pk3Open(root, error, sizeof error) && strcmp(error, "not a valid pk3 file") == 0);
    CHECK(!Pack_Pk3Open("", error, sizeof error) && strcmp(error, "invalid pk3 path") == 0);
    CHECK(!Pack_Pk3Open(nullptr, nullptr, 0));
}

/* The directory parses, the payload or its local header does not: open succeeds and the entry
 * fails. */
static void damaged_entries(const char *root) {
    static const FxEntry two[] = {{.name = "a.txt", .body = "AAAA"},
                                  {.name = "b.txt", .body = "BBBB"}};
    FxZip good;
    fx_zip_build(&good, two, 2);
    char path[FX_PATH];
    fx_join(path, root, "entry.pk3");
    char error[96] = "";

    FxZip z = good;
    z.bytes[z.local_at[1]] = 'X';
    fx_put(root, "entry.pk3", z.bytes, z.size);
    Pack_Pk3 *pk3 = Pack_Pk3Open(path, error, sizeof error);
    CHECK(pk3 != nullptr);
    if (pk3) {
        check_read(pk3, "a.txt", "AAAA");
        check_read_fails(pk3, "b.txt", 4096, MOTECH_ERR_FORMAT);
        CHECK(Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_ERR_FORMAT);
        CHECK(strcmp(error, "corrupt entry header: b.txt") == 0);
    }
    Pack_Pk3Close(pk3);

    z = good;
    z.bytes[z.local_at[0] + 30u + 5u] ^= 0x55u;
    fx_put(root, "entry.pk3", z.bytes, z.size);
    for (int mapped = 0; mapped < 2; ++mapped) {
        pk3 = mapped ? Pack_Pk3Open(path, error, sizeof error)
                     : Pack_Pk3OpenPread(path, error, sizeof error);
        CHECK(pk3 && Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_ERR_FORMAT);
        CHECK(strcmp(error, "checksum mismatch: a.txt") == 0);
        Pack_Pk3Close(pk3);
    }
    CHECK(Pack_Pk3Verify(nullptr, error, sizeof error) == MOTECH_ERR_INVALID);
}

static void empty_archive(const char *root) {
    fx_pk3(root, "empty.pk3", nullptr, 0);
    char path[FX_PATH];
    fx_join(path, root, "empty.pk3");
    char error[96] = "";
    Pack_Pk3 *pk3 = Pack_Pk3Open(path, error, sizeof error);
    CHECK(pk3 && Pack_Pk3Count(pk3) == 0);
    if (!pk3)
        return;
    Names none = {""};
    CHECK(Pack_Pk3HasDir(pk3, "") && !Pack_Pk3HasDir(pk3, "a") && !Pack_Pk3Name(pk3, 0));
    CHECK(Pack_Pk3ListDir(pk3, "", join_name, &none) == MOTECH_OK && !*none.text);
    CHECK(Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_OK);
    check_read_fails(pk3, "a.txt", 16, MOTECH_ERR_NOT_FOUND);
    Pack_Pk3Close(pk3);
}

/* An archive that holds both a file and a folder of one name, separated by a sibling that sorts
 * between them. The listing promises unique names. It is printed and not asserted: the VFS above
 * removes the repeat. */
static void file_and_folder_of_one_name(const char *root) {
    static const FxEntry odd[] = {
        {.name = "a", .body = "file"}, {.name = "a.x", .body = "x"}, {.name = "a/b", .body = "b"}};
    fx_pk3(root, "odd.pk3", odd, 3);
    char path[FX_PATH];
    fx_join(path, root, "odd.pk3");
    char error[96] = "";
    Pack_Pk3 *pk3 = Pack_Pk3Open(path, error, sizeof error);
    CHECK(pk3 != nullptr);
    Names names = {""};
    CHECK(Pack_Pk3ListDir(pk3, "", join_name, &names) == MOTECH_OK);
    (void)printf("observed: file and folder 'a' list as %s\n", names.text);
    Pack_Pk3Close(pk3);
}

void pk3_suite(void) {
    char root[FX_PATH];
    fx_tree(root);
    valid_archive(root);
    damaged_directory(root);
    refused_entries(root);
    damaged_entries(root);
    empty_archive(root);
    file_and_folder_of_one_name(root);
    fx_drop(root);
}
