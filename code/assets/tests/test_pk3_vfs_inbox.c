/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests for uncompressed STORE .pk3 archives, layered VFS overrides, additive editions,
 * live hot-swap, and the launch-time roms/ inbox scanner. */
#include "assets/pack_pk3.h"
#include "assets/pack_plugin.h"
#include "moa_example_mods.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_zip.h"

#include <errno.h>
#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_checks = 0;
static int g_failures = 0;

static void expect(int cond, const char *msg) {
    g_checks++;
    if (!cond) {
        g_failures++;
        (void)fprintf(stderr, "FAIL: %s\n", msg);
    }
}

/* dir/leaf, checked to fit. */
static void join_path(char *out, size_t cap, const char *dir, const char *leaf) {
    const int wrote = snprintf(out, cap, "%s/%s", dir, leaf);
    expect(wrote > 0 && (size_t)wrote < cap, "a fixture path fits");
}

static int rm_cb(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st;
    (void)flag;
    (void)ftw;
    return remove(path);
}

static void rm_tree(const char *path) {
    if (access(path, F_OK) == 0)
        (void)nftw(path, rm_cb, 16, FTW_DEPTH | FTW_PHYS);
}

static int mkdir_p(const char *path) {
    char buf[1024];
    if (snprintf(buf, sizeof buf, "%s", path) >= (int)sizeof buf)
        return -1;
    for (char *p = buf + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(buf, 0755) && errno != EEXIST)
                return -1;
            *p = '/';
        }
    }
    return (mkdir(buf, 0755) && errno != EEXIST) ? -1 : 0;
}

static int write_bytes(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    const size_t wrote = size ? fwrite(data, 1, size, f) : 0;
    const int rc = fclose(f);
    return (wrote == size && rc == 0) ? 0 : -1;
}

#define PNG_HEADER_LEN 33
#define FIXTURE_CAP 256
#define READ_LIMIT ((size_t)1024 * 1024)

/* A valid 1x1 RGBA PNG signature plus IHDR block, 33 bytes, that MoTech accepts as an image. */
static const uint8_t k_png_header[PNG_HEADER_LEN] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0,
                                                     13,   'I', 'H', 'D', 'R',  0,    0,    0,    1, 0, 0,
                                                     0,    1,   8,   6,   0,    0,    0,    0,    0, 0, 0};

static int has_png_ext(const char *name) {
    const size_t n = strlen(name);
    return n > 4 && strcmp(name + n - 4, ".png") == 0;
}

/* Bytes of a fixture file: .png names carry the 33 byte PNG header then the tag, others are the tag alone. */
static size_t fixture_bytes(const char *name, const char *tag, uint8_t *out, size_t cap) {
    const size_t head = has_png_ext(name) ? PNG_HEADER_LEN : 0;
    const size_t tag_len = strlen(tag);
    if (head + tag_len > cap) {
        (void)fprintf(stderr, "fixture too large for %s\n", name);
        abort();
    }
    if (head)
        memcpy(out, k_png_header, head);
    /* The file holds the tag without its terminator. */
    for (size_t i = 0; i < tag_len; ++i)
        out[head + i] = (uint8_t)tag[i];
    return head + tag_len;
}

static int write_text(const char *path, const char *text) {
    uint8_t buf[FIXTURE_CAP];
    const size_t n = fixture_bytes(path, text, buf, sizeof buf);
    return write_bytes(path, buf, n);
}

static int build_archive(const char *path, const char *const *names, const char *const *bodies, size_t count) {
    char err[256] = "";
    InstZipWriter *w = inst_zip_writer_create(path, err, sizeof err);
    if (!w) {
        (void)fprintf(stderr, "writer create failed: %s\n", err);
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        uint8_t buf[FIXTURE_CAP];
        const size_t n = fixture_bytes(names[i], bodies[i], buf, sizeof buf);
        if (inst_zip_writer_add(w, names[i], buf, n) != 0) {
            (void)fprintf(stderr, "writer add failed for %s\n", names[i]);
            inst_zip_writer_abort(w);
            return -1;
        }
    }
    if (inst_zip_writer_finish(w, err, sizeof err) != 0) {
        (void)fprintf(stderr, "writer finish failed: %s\n", err);
        return -1;
    }
    return 0;
}

static void check_vfs_text(MoTechVfs *vfs, const char *path, const char *want, const char *label) {
    void *buf = NULL;
    size_t len = 0;
    const int rc = motech_vfs_read(vfs, path, &buf, &len);
    expect(rc == MOTECH_OK && buf != NULL, label);
    if (rc == MOTECH_OK && buf) {
        uint8_t expected[FIXTURE_CAP];
        const size_t expected_len = fixture_bytes(path, want, expected, sizeof expected);
        expect(len == expected_len && memcmp(buf, expected, len) == 0, label);
    }
    motech_vfs_free(buf);
}

static int count_child_cb(void *user, const char *name) {
    (void)name;
    ++*(size_t *)user;
    return MOTECH_OK;
}

/* Flips one payload byte of the archive in place, so that its CRC no longer matches. */
static void corrupt_rock(const char *pk3_path) {
    FILE *f = fopen(pk3_path, "r+b");
    expect(f != NULL, "open pk3 for corruption test");
    if (!f)
        return;
    expect(fseek(f, 0, SEEK_END) == 0, "seek to the end of the pk3");
    const long sz = ftell(f);
    expect(sz > 0 && fseek(f, 0, SEEK_SET) == 0, "size the pk3");
    uint8_t *raw = sz > 0 ? malloc((size_t)sz) : NULL;
    expect(raw != NULL, "allocate the pk3 copy");
    if (raw) {
        expect(fread(raw, 1, (size_t)sz, f) == (size_t)sz, "read raw pk3");
        const char *needle = "PNG_ROCK_BYTES";
        for (long i = 0; i + 14 < sz; ++i) {
            if (memcmp(raw + i, needle, 14) == 0) {
                raw[i] ^= 0x55u;
                break;
            }
        }
        expect(fseek(f, 0, SEEK_SET) == 0, "rewind the pk3");
        expect(fwrite(raw, 1, (size_t)sz, f) == (size_t)sz, "write corrupted byte");
        free(raw);
    }
    expect(fclose(f) == 0, "close the corrupted pk3");
}

/* 1. STORE .pk3 roundtrip via both mmap and pread, plus CRC-32 corruption detection. */
static void test_store_archive(const char *root) {
    char pk3_path[1024];
    join_path(pk3_path, sizeof pk3_path, root, "sample.pk3");

    const char *names[] = {
        "pack.json",
        "fonts/font.png",
        "textures/ui/title.png",
        "textures/world/rock.png",
        "data/audio/cues.json",
    };
    const char *bodies[] = {
        "{\"format\":5}",
        "PNG_FONT_BYTES",
        "PNG_TITLE_BYTES",
        "PNG_ROCK_BYTES",
        "{\"cues\":[]}",
    };
    expect(build_archive(pk3_path, names, bodies, 5) == 0, "create STORE pk3 archive");

    char err[256] = "";
    Pack_Pk3 *mapped = Pack_Pk3Open(pk3_path, err, sizeof err);
    expect(mapped != NULL, "open pk3 with mmap");
    expect(Pack_Pk3IsMapped(mapped), "archive is memory-mapped on POSIX");
    expect(Pack_Pk3Count(mapped) == 5, "entry count matches");
    expect(Pack_Pk3Verify(mapped, err, sizeof err) == MOTECH_OK, "CRC-32 verification succeeds");
    expect(Pack_Pk3HasDir(mapped, "textures/ui"), "directory check textures/ui");
    expect(Pack_Pk3HasDir(mapped, "fonts"), "directory check fonts");
    expect(!Pack_Pk3HasDir(mapped, "missing_dir"), "missing directory returns false");

    void *got = NULL;
    size_t got_len = 0;
    expect(Pack_Pk3Read(mapped, "fonts/font.png", READ_LIMIT, &got, &got_len) == MOTECH_OK, "read font via mmap");
    uint8_t want[FIXTURE_CAP];
    size_t want_len = fixture_bytes(names[1], bodies[1], want, sizeof want);
    expect(got_len == want_len && memcmp(got, want, got_len) == 0, "mmap payload matches");
    free(got);

    size_t child_count = 0;
    expect(Pack_Pk3ListDir(mapped, "textures", count_child_cb, &child_count) == MOTECH_OK, "list textures dir");
    expect(child_count == 2, "textures has ui and world");
    Pack_Pk3Close(mapped);

    Pack_Pk3 *pread_pk3 = Pack_Pk3OpenPread(pk3_path, err, sizeof err);
    expect(pread_pk3 != NULL, "open pk3 with pread fallback");
    expect(!Pack_Pk3IsMapped(pread_pk3), "pread handle is not mmap'd");
    got = NULL;
    got_len = 0;
    expect(Pack_Pk3Read(pread_pk3, "textures/world/rock.png", READ_LIMIT, &got, &got_len) == MOTECH_OK,
           "read rock via pread");
    want_len = fixture_bytes(names[3], bodies[3], want, sizeof want);
    expect(got_len == want_len && memcmp(got, want, got_len) == 0, "pread payload matches");
    free(got);
    Pack_Pk3Close(pread_pk3);

    /* Corrupt one payload byte and verify Pack_Pk3Verify catches the CRC mismatch. */
    corrupt_rock(pk3_path);
    Pack_Pk3 *bad = Pack_Pk3Open(pk3_path, err, sizeof err);
    expect(bad != NULL, "corrupt payload still parses central directory");
    expect(Pack_Pk3Verify(bad, err, sizeof err) != MOTECH_OK, "CRC-32 verifier rejects corrupted payload");
    Pack_Pk3Close(bad);
}

/* 2. Layered VFS priority, additive multi-edition stack, and live zero-restart hot-swap. */
static void test_layered_vfs_and_hotswap(const char *root) {
    char user[1024];
    join_path(user, sizeof user, root, "user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare unified user directories");

    /* Verify every standard user directory was created. */
    const char *dirs[] = {"roms", "games", "games/ragewars", "overrides", "overrides/ragewars",
                          "mods", "packs", "downloads", "config", "saves", "saves/ragewars", "cache", "logs",
                          "crashes"};
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) {
        char d[1024];
        struct stat st;
        join_path(d, sizeof d, user, dirs[i]);
        expect(stat(d, &st) == 0 && S_ISDIR(st.st_mode), "standard directory exists");
    }

    /* Additive edition packs: us-rev1 + eu. */
    char us_pk3[1024], eu_pk3[1024];
    join_path(us_pk3, sizeof us_pk3, user, "games/ragewars/us-rev1.pk3");
    join_path(eu_pk3, sizeof eu_pk3, user, "games/ragewars/eu.pk3");

    const char *us_names[] = {"pack.json", "fonts/font.png", "textures/ui/banner.png", "data/us_only.txt"};
    const char *us_bodies[] = {"{\"id\":\"us-rev1\"}", "FONT_CART_US", "BANNER_US", "AMERICA"};
    expect(build_archive(us_pk3, us_names, us_bodies, 4) == 0, "write us-rev1.pk3");

    const char *eu_names[] = {"pack.json", "textures/ui/banner.png", "data/eu_only.txt"};
    const char *eu_bodies[] = {"{\"id\":\"eu\"}", "BANNER_EU", "EUROPE"};
    expect(build_archive(eu_pk3, eu_names, eu_bodies, 3) == 0, "write eu.pk3");

    MoTechVfs *vfs = motech_vfs_create();
    expect(vfs != NULL, "create MoTechVfs");
    expect(Pack_MountGame(vfs, user, "ragewars", NULL) == MOTECH_OK, "mount additive editions");

    char editions[8][64];
    size_t ed_count = Pack_MountedEditions(vfs, editions, 8);
    expect(ed_count == 2, "two editions mounted");
    expect(strcmp(editions[0], "us-rev1") == 0 && strcmp(editions[1], "eu") == 0,
           "deterministic catalog order: us-rev1 then eu");

    /* Additive access: both us_only and eu_only are readable; catalog priority keeps us-rev1 banner. */
    check_vfs_text(vfs, "data/us_only.txt", "AMERICA", "read us-rev1 unique asset");
    check_vfs_text(vfs, "data/eu_only.txt", "EUROPE", "read eu additive asset");
    check_vfs_text(vfs, "textures/ui/banner.png", "BANNER_US", "us-rev1 takes deterministic priority over eu");
    check_vfs_text(vfs, "fonts/font.png", "FONT_CART_US", "font from base pk3");

    /* Drop a loose override into overrides/ragewars/fonts/font.png and hot-reload live. */
    char ovr_dir[1024], ovr_font[1100];
    join_path(ovr_dir, sizeof ovr_dir, user, "overrides/ragewars/fonts");
    expect(mkdir_p(ovr_dir) == 0, "mkdir overrides/ragewars/fonts");
    join_path(ovr_font, sizeof ovr_font, ovr_dir, "font.png");
    expect(write_text(ovr_font, "FONT_HD_LOOSE") == 0, "write loose font override");
    expect(Pack_OverrideFileCount(user, "ragewars") == 1, "override counter sees 1 loose file");

    expect(Pack_Reload(vfs, user, "ragewars", NULL) == MOTECH_OK, "hot-reload picks up loose override");
    check_vfs_text(vfs, "fonts/font.png", "FONT_HD_LOOSE", "loose override beats pk3");

    /* Create a mod with both a .pk3 and a loose file; verify mod loose > mod pk3 > overrides > games. */
    char mod_dir[1024], mod_pk3[1100], mod_fonts[1100], mod_font_file[1200];
    join_path(mod_dir, sizeof mod_dir, user, "mods/arena_hd");
    join_path(mod_fonts, sizeof mod_fonts, mod_dir, "fonts");
    expect(mkdir_p(mod_fonts) == 0, "mkdir mods/arena_hd/fonts");
    join_path(mod_pk3, sizeof mod_pk3, mod_dir, "z_pack.pk3");
    const char *mod_names[] = {"fonts/font.png", "textures/ui/banner.png"};
    const char *mod_bodies[] = {"FONT_MOD_ARCHIVE", "BANNER_MOD_ARCHIVE"};
    expect(build_archive(mod_pk3, mod_names, mod_bodies, 2) == 0, "write mod pk3");

    /* Hot-swap directly into the mod without recreating VFS or restarting. */
    expect(Pack_Reload(vfs, user, "ragewars", "arena_hd") == MOTECH_OK, "hot-swap to arena_hd mod");
    check_vfs_text(vfs, "fonts/font.png", "FONT_MOD_ARCHIVE", "mod pk3 beats loose override");
    check_vfs_text(vfs, "textures/ui/banner.png", "BANNER_MOD_ARCHIVE", "mod pk3 beats base games pk3");

    /* Add loose file inside the mod and hot-reload again. */
    join_path(mod_font_file, sizeof mod_font_file, mod_fonts, "font.png");
    expect(write_text(mod_font_file, "FONT_MOD_LOOSE") == 0, "write loose mod font");
    expect(Pack_Reload(vfs, user, "ragewars", "arena_hd") == MOTECH_OK, "hot-reload mod loose file");
    check_vfs_text(vfs, "fonts/font.png", "FONT_MOD_LOOSE", "mod loose file beats mod pk3");

    /* Hot-swap back to vanilla live. */
    expect(Pack_Reload(vfs, user, "ragewars", NULL) == MOTECH_OK, "hot-swap back to vanilla");
    check_vfs_text(vfs, "fonts/font.png", "FONT_HD_LOOSE", "back to loose override");
    check_vfs_text(vfs, "textures/ui/banner.png", "BANNER_US", "back to base banner");

    /* Verify Pack_Unmount cleans up cleanly. */
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

static void put_name(char *out, size_t cap, const char *text) {
    const size_t size = strlen(text) + 1;
    expect(size <= cap, "a name of the test fits");
    if (size <= cap)
        memcpy(out, text, size);
}

/* 3. Launch-time roms/ inbox scanner with a mocked InstPackImporter:
 *    - Recognized ROM -> builds atomic .pk3 -> the ROM stays in roms/ and is not extracted again while its pack is kept.
 *    - Refuses an unrecognized or corrupt file once and leaves it where it is.
 *    - Auto-imports valid 32 KiB and DexDrive Controller Paks into saves/ and deletes consumed inbox file,
 *      refuses invalid pak files, which stay, and stays silent with zero error when absent. */
typedef struct {
    int calls;
    int identified;
    int loaded;      /* ROMs held in memory now */
    int finished;    /* ends of a run */
    int finish_code; /* what the end of a run returns */
    bool stale;      /* the installed pack is of an older version */
    char order[128]; /* the editions in the order of their extraction, each with a blank after it */
} FakePluginCtx;

/* The editions of the mocked game in their order, and the first 8 bytes of their ROMs. */
static const struct {
    const char *id, *mark;
} k_fake_editions[] = {
    {"us-rev1", "RWUSREV1"}, {"us", "RWUSREV0"}, {"eu", "RWEUROPE"}, {"eu-x", "RWEUROPX"}, {"de", "RWGERMAN"},
};
enum { FAKE_EDITIONS = sizeof k_fake_editions / sizeof k_fake_editions[0] };

/* The pack of an edition below a user folder, checked to fit. */
static void pack_path(char *out, size_t cap, const char *user_dir, const char *edition_id) {
    char leaf[128];
    const int wrote = snprintf(leaf, sizeof leaf, "games/ragewars/%s.pk3", edition_id);
    expect(wrote > 0 && (size_t)wrote < sizeof leaf, "a pack name fits");
    join_path(out, cap, user_dir, leaf);
}

static bool fake_identify(const char *path, void **media, char *edition_id, size_t edition_cap, char *edition_label,
                          size_t label_cap, char *err, size_t err_cap, void *ctx) {
    FakePluginCtx *p = (FakePluginCtx *)ctx;
    p->identified++;
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (err && err_cap) put_name(err, err_cap, "cannot open file");
        return false;
    }
    char hdr[16] = {0};
    const size_t n = fread(hdr, 1, 8, f);
    const bool read = fclose(f) == 0 && n == 8;
    for (size_t i = 0; read && i < FAKE_EDITIONS; ++i) {
        if (memcmp(hdr, k_fake_editions[i].mark, 8) != 0)
            continue;
        put_name(edition_id, edition_cap, k_fake_editions[i].id);
        put_name(edition_label, label_cap, "Rage Wars");
        const char **rom = (const char **)malloc(sizeof *rom);
        if (!rom)
            return false;
        *rom = k_fake_editions[i].id;
        *media = (void *)rom;
        p->loaded++;
        return true;
    }
    if (err && err_cap) put_name(err, err_cap, "unrecognized header");
    return false;
}

static void fake_release(void *media, void *ctx) {
    ((FakePluginCtx *)ctx)->loaded--;
    free(media);
}

static int fake_extract(const void *media, const char *user_dir, InstImportProgressFn progress, void *progress_ctx,
                        char *out_pk3, size_t out_pk3_cap, char *err, size_t err_cap, void *ctx) {
    const char *edition = *(const char *const *)media;
    FakePluginCtx *p = (FakePluginCtx *)ctx;
    p->calls++;
    const size_t used = strlen(p->order);
    put_name(p->order + used, sizeof p->order - used, edition);
    put_name(p->order + strlen(p->order), sizeof p->order - strlen(p->order), " ");
    if (progress)
        progress(0.5f, "writing fake pk3", progress_ctx);
    pack_path(out_pk3, out_pk3_cap, user_dir, edition);
    const char *names[] = {"pack.json", "fonts/font.png"};
    const char *bodies[] = {"{\"format\":5}", "FONT_EXTRACTED"};
    if (build_archive(out_pk3, names, bodies, 2) != 0) {
        put_name(err, err_cap, "archive write failed");
        return -1;
    }
    if (progress)
        progress(1.0f, "done", progress_ctx);
    return 0;
}

static size_t fake_rank(const char *edition_id, void *ctx) {
    (void)ctx;
    size_t rank = 0;
    while (rank < FAKE_EDITIONS && strcmp(k_fake_editions[rank].id, edition_id) != 0)
        ++rank;
    return rank;
}

static int fake_finish(const char *user_dir, InstImportProgressFn progress, void *progress_ctx, char *err,
                       size_t err_cap, void *ctx) {
    (void)user_dir;
    FakePluginCtx *p = (FakePluginCtx *)ctx;
    p->finished++;
    if (progress)
        progress(1.0f, "lit", progress_ctx);
    if (p->finish_code)
        put_name(err, err_cap, "no light");
    return p->finish_code;
}

static bool fake_installed(const char *user_dir, const char *edition_id) {
    char pk3[1100];
    pack_path(pk3, sizeof pk3, user_dir, edition_id);
    return access(pk3, F_OK) == 0;
}

/* The pack of us-rev1 leaves us nothing to add. */
static bool fake_keeps(const char *user_dir, const char *edition_id, void *ctx) {
    if (((const FakePluginCtx *)ctx)->stale)
        return false;
    return fake_installed(user_dir, edition_id) || (!strcmp(edition_id, "us") && fake_installed(user_dir, "us-rev1"));
}

static InstPackImporter fake_importer(FakePluginCtx *ctx) {
    return (InstPackImporter){
        .game_id = "ragewars",
        .display_name = "Turok: Rage Wars",
        .identify = fake_identify,
        .extract_pk3 = fake_extract,
        .release = fake_release,
        .rank = fake_rank,
        .keeps_pack = fake_keeps,
        .finish = fake_finish,
        .version = "1.0.0",
        .ctx = ctx,
    };
}

static bool holds(const char *path, const char *want) {
    char got[64] = {0};
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    return fclose(f) == 0 && n == strlen(want) && memcmp(got, want, n) == 0;
}

/* A file that starts with MODROM is the ROM of an example mod. The library answers for every other file. */
static int g_mod_questions;
MoaModsStatus real_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__real_moa_mods_identify");
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__wrap_moa_mods_identify");
MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) {
    char head[6] = {0};
    ++g_mod_questions;
    FILE *f = fopen(path, "rb");
    if (!f)
        return MOA_MODS_FAILED;
    const size_t n = fread(head, 1, sizeof head, f);
    if (fclose(f) != 0)
        return MOA_MODS_FAILED;
    if (n < sizeof head || memcmp(head, "MODROM", sizeof head) != 0)
        return real_moa_mods_identify(path, out);
    *out = (MoaModsRom){.id = "turok1", .title = "Turok", .serial = "NUS-NTUP-EUR"};
    return MOA_MODS_OK;
}

/* The ROM of an example mod stays in roms/, asks for no place among the ROMs of the game and is asked about once. */
static void test_mod_rom_stays(const char *root) {
    char user[1024], mod[1100], junk[1100], rejected[1100];
    join_path(user, sizeof user, root, "mod_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare the user root of a mod ROM");
    join_path(mod, sizeof mod, user, "roms/turok.z64");
    join_path(junk, sizeof junk, user, "roms/junk.z64");
    join_path(rejected, sizeof rejected, user, "roms/rejected");
    expect(write_text(mod, "MODROM_OF_ANOTHER_GAME") == 0 && write_text(junk, "SOME_JUNK") == 0, "seed both files");

    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    InstInboxResult res = {0};
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "a new file is pending");
    expect(inst_inbox_pending_roms(user, NULL, &plugin, 1) == 1, "only the unknown file may be a ROM of the game");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "a run over a mod ROM");
    expect(holds(mod, "MODROM_OF_ANOTHER_GAME"), "the mod ROM stays in roms/");
    expect(holds(junk, "SOME_JUNK") && access(rejected, F_OK) != 0, "a file that nobody knows is refused and stays");
    expect(res.rejected_count == 1 && res.installed_count == 0 && ctx.loaded == 0, "one rejection and no pack");

    const int asked = g_mod_questions, read = ctx.identified;
    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "the kept mod ROM leaves nothing pending");
    expect(inst_inbox_pending_roms(user, NULL, &plugin, 1) == 0, "nor a place on the screen");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "the next start");
    expect(res.rejected_count == 0 && holds(mod, "MODROM_OF_ANOTHER_GAME"), "it stays at the next start too");
    expect(g_mod_questions == asked && ctx.identified == read, "a seen mod ROM is not read again");
    InstPackImporter next = plugin;
    next.version = "2.0.0";
    expect(inst_inbox_has_pending(user, NULL, &next, 1), "another build asks again");
}

/* A retained ROM is read once, skipped while its pack is kept and extracted again, unasked, once it is not. */
static void test_retained_rom(const char *root) {
    char user[1024], rom[1100], pk3[1100];
    join_path(user, sizeof user, root, "retain_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare retention user root");
    join_path(rom, sizeof rom, user, "roms/turok_rw.z64");
    join_path(pk3, sizeof pk3, user, "games/ragewars/us-rev1.pk3");
    expect(write_text(rom, "RWUSREV1_PAYLOAD_DATA") == 0, "seed the retained ROM");

    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    InstInboxResult res = {0};
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "a new ROM is pending");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "first extraction");
    expect(res.installed_count == 1 && holds(rom, "RWUSREV1_PAYLOAD_DATA"), "the ROM stays after extraction");

    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "a current pack leaves nothing pending");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "launch with a current pack");
    expect(res.installed_count == 0 && res.current_count == 1, "the current pack is kept");
    expect(ctx.calls == 1 && ctx.identified == 1, "a seen ROM is neither read nor extracted again");

    ctx.stale = true;
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "a version bump makes the retained ROM pending");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "launch after a version bump");
    expect(res.installed_count == 1 && ctx.calls == 2, "the pack is extracted again from the retained ROM");
    expect(holds(rom, "RWUSREV1_PAYLOAD_DATA"), "the ROM stays after the second extraction");

    ctx.stale = false;
    expect(remove(pk3) == 0 && inst_inbox_has_pending(user, NULL, &plugin, 1), "a missing pack is pending");
}

/* What the loading bar was told: the last fraction, which never falls, and the last text. */
typedef struct {
    float fraction;
    bool fell;
    char stage[64];
} FakeBar;

static void fake_bar(float fraction, const char *stage, void *ctx) {
    FakeBar *bar = (FakeBar *)ctx;
    bar->fell = bar->fell || fraction < bar->fraction;
    bar->fraction = fraction;
    put_name(bar->stage, sizeof bar->stage, stage);
}

/* Five editions and a second copy of one. The files are named so that their names sort against the editions. */
static void seed_editions(const char *user) {
    static const char *const files[][2] = {
        {"roms/a.z64", "RWGERMAN"}, {"roms/b.z64", "RWEUROPX"}, {"roms/c.z64", "RWEUROPE"},
        {"roms/d.z64", "RWUSREV0"}, {"roms/e.z64", "RWUSREV1"}, {"roms/f.z64", "RWEUROPE"},
    };
    for (size_t i = 0; i < sizeof files / sizeof files[0]; ++i) {
        char rom[1100];
        join_path(rom, sizeof rom, user, files[i][0]);
        expect(write_text(rom, files[i][1]) == 0, "seed a ROM of an edition");
    }
}

/* Many ROMs in one run: the first edition is extracted first, no edition twice, and the run ends once. */
static void test_many_editions(const char *root) {
    char user[1024], path[1100];
    join_path(user, sizeof user, root, "many_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare the user root of many editions");
    seed_editions(user);
    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    InstInboxResult res = {0};
    FakeBar bar = {0};
    expect(inst_inbox_process(user, NULL, &plugin, 1, fake_bar, &bar, &res) == 0, "a run over many editions");
    expect(strcmp(ctx.order, "us-rev1 eu eu-x de ") == 0, "the editions are extracted in their order, each one once");
    expect(res.installed_count == 4 && res.current_count == 2, "the superseded edition and the second copy need no pack");
    expect(ctx.identified == 6 && ctx.loaded == 0, "each ROM is loaded once and freed");
    expect(ctx.finished == 1, "the levels are lit once, after the last pack");
    expect(strcmp(res.working, "us-rev1") == 0, "the run ends on the edition that plays");
    expect(!bar.fell && bar.fraction == 1.0f && strcmp(bar.stage, "lit") == 0, "the bar only grows and ends full");

    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "no edition is pending at the next start");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "the next start");
    expect(res.installed_count == 0 && res.current_count == 6, "every ROM is current");
    expect(ctx.calls == 4 && ctx.identified == 6 && ctx.finished == 1, "nothing is read, extracted or lit again");

    join_path(path, sizeof path, user, "games/ragewars/us-rev1.pk3");
    expect(remove(path) == 0, "remove the first pack");
    join_path(path, sizeof path, user, "roms/e.z64");
    expect(remove(path) == 0, "remove its ROM");
    ctx.order[0] = '\0';
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "the superseded edition is pending without the later one");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "a start without the first edition");
    expect(strcmp(ctx.order, "us ") == 0 && ctx.finished == 2 && ctx.loaded == 0, "the edition that was superseded is extracted");
}

/* A run that installs nothing has no end step, and one whose end step fails keeps its packs. */
static void test_finish(const char *root) {
    char user[1024], rom[1100];
    join_path(user, sizeof user, root, "finish_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare the user root of the end step");
    FakePluginCtx ctx = {.finish_code = -1};
    const InstPackImporter plugin = fake_importer(&ctx);
    InstInboxResult res = {0};
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0 && ctx.finished == 0, "an empty run ends at once");
    join_path(rom, sizeof rom, user, "roms/rage.z64");
    expect(write_text(rom, "RWGERMAN") == 0, "seed one ROM");
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0 && ctx.finished == 1, "a failed end is no failed run");
    expect(res.installed_count == 1 && !res.io_error, "the pack stays installed");
    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "and is not extracted again");
}

/* The extra folder feeds the inbox and is never written: no file in it moves, changes or goes. */
static void test_extra_rom_dir(const char *root) {
    char user[1024], extra[1024], rom[1100], junk[1100], pak[1100], pk3[1100], rejected[1100];
    join_path(user, sizeof user, root, "extra_user");
    join_path(extra, sizeof extra, root, "library");
    expect(inst_user_prepare_game(user, "ragewars") == 0 && mkdir_p(extra) == 0, "prepare the extra folder");
    join_path(rom, sizeof rom, extra, "rage.z64");
    join_path(junk, sizeof junk, extra, "other.z64");
    join_path(pak, sizeof pak, extra, "save.mpk");
    join_path(pk3, sizeof pk3, user, "games/ragewars/us-rev1.pk3");
    join_path(rejected, sizeof rejected, user, "roms/rejected");
    uint8_t raw_pak[32768] = {0};
    expect(write_text(rom, "RWUSREV1_LIBRARY") == 0 && write_text(junk, "SOME_OTHER_GAME") == 0 &&
               write_bytes(pak, raw_pak, sizeof raw_pak) == 0,
           "seed the extra folder");
    expect(chmod(extra, 0555) == 0, "make the extra folder read only");

    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    InstInboxResult res = {0};
    expect(inst_inbox_has_pending(user, extra, &plugin, 1), "a ROM of the extra folder is pending");
    expect(inst_inbox_process(user, extra, &plugin, 1, NULL, NULL, &res) == 0, "scan with an extra folder");
    expect(res.installed_count == 1 && access(pk3, F_OK) == 0, "the extra folder's ROM is extracted");
    expect(res.rejected_count == 0 && res.cpak_installed_count == 0, "nothing else of the extra folder is taken");
    expect(holds(rom, "RWUSREV1_LIBRARY") && holds(junk, "SOME_OTHER_GAME") && access(pak, F_OK) == 0,
           "the extra folder is unchanged");
    expect(access(rejected, F_OK) != 0, "no file of the extra folder is rejected into roms/");
    const int identified = ctx.identified;
    expect(!inst_inbox_has_pending(user, extra, &plugin, 1), "the seen library leaves nothing pending");
    expect(inst_inbox_process(user, extra, &plugin, 1, NULL, NULL, &res) == 0 && ctx.identified == identified &&
               ctx.calls == 1,
           "the seen library is not read again");
    InstPackImporter next = plugin;
    next.version = "2.0.0";
    expect(inst_inbox_has_pending(user, extra, &next, 1), "another build identifies the files again");
    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "without the setting the folder is not scanned");
    expect(chmod(extra, 0755) == 0, "restore the folder mode");
}

/* Staging never writes over another file of the same name. */
static void test_stage_keeps_other_rom(const char *root) {
    char user[1024], one[1100], two[1100], source_one[1100], source_two[1100], staged[1100], err[256];
    join_path(user, sizeof user, root, "stage_user");
    join_path(source_one, sizeof source_one, root, "from_one");
    join_path(source_two, sizeof source_two, root, "from_two");
    expect(mkdir_p(source_one) == 0 && mkdir_p(source_two) == 0, "prepare two sources");
    join_path(one, sizeof one, root, "from_one/rom.z64");
    join_path(two, sizeof two, root, "from_two/rom.z64");
    expect(write_text(one, "FIRST") == 0 && write_text(two, "SECOND") == 0, "seed two ROMs of one name");

    char first[1100], second[1100];
    join_path(first, sizeof first, user, "roms/rom.z64");
    join_path(second, sizeof second, user, "roms/rom-1.z64");
    expect(inst_inbox_stage_rom(user, one, staged, sizeof staged, err, sizeof err) == 0 && !strcmp(staged, first),
           "the first ROM keeps its name");
    expect(inst_inbox_stage_rom(user, two, staged, sizeof staged, err, sizeof err) == 0 && !strcmp(staged, second),
           "the second ROM takes a numbered name");
    expect(holds(first, "FIRST") && holds(second, "SECOND"), "neither ROM is written over");
    expect(inst_inbox_stage_rom(user, one, staged, sizeof staged, err, sizeof err) == 0 && !strcmp(staged, first),
           "the same ROM is not copied twice");
}

static void test_roms_inbox_scanner(const char *root) {
    char user[1024];
    join_path(user, sizeof user, root, "inbox_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare inbox user root");

    char valid_rom[1100], junk_rom[1100], ignored_txt[1100];
    join_path(valid_rom, sizeof valid_rom, user, "roms/turok_rw.z64");
    join_path(junk_rom, sizeof junk_rom, user, "roms/corrupt_dump.bin");
    join_path(ignored_txt, sizeof ignored_txt, user, "roms/readme.txt");

    expect(write_text(valid_rom, "RWUSREV1_PAYLOAD_DATA") == 0, "seed valid ROM in inbox");
    expect(write_text(junk_rom, "NOT_A_VALID_CARTRIDGE") == 0, "seed corrupt bin in inbox");
    expect(write_text(ignored_txt, "keep me") == 0, "seed non-ROM text file");

    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "inbox detects candidate ROMs");

    InstInboxResult res = {0};
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "inbox scan completes");
    expect(res.installed_count == 1, "one ROM extracted");
    expect(res.cpak_installed_count == 0 && res.last_cpak_path[0] == '\0', "absent Controller Pak causes zero error");
    expect(res.rejected_count == 1, "one corrupt file rejected");
    expect(ctx.calls == 1, "importer invoked once");

    /* The ROM stays; .pk3 was committed; zero rom.z64 inside. */
    expect(access(valid_rom, F_OK) == 0, "the extracted ROM stays in roms/");
    char pk3_out[1100];
    join_path(pk3_out, sizeof pk3_out, user, "games/ragewars/us-rev1.pk3");
    expect(access(pk3_out, F_OK) == 0, "atomic us-rev1.pk3 exists");

    /* The corrupt file was neither deleted nor moved. */
    expect(holds(junk_rom, "NOT_A_VALID_CARTRIDGE"), "the corrupt file stays as it was");
    char rejected_dir[1100];
    join_path(rejected_dir, sizeof rejected_dir, user, "roms/rejected");
    expect(access(rejected_dir, F_OK) != 0, "no file is set aside");

    /* Non-candidate readme.txt stays untouched. */
    expect(access(ignored_txt, F_OK) == 0, "non-ROM readme untouched");
    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "nothing is pending after the scan");

    /* Another file under the name of a refused one is looked at again. */
    expect(write_text(junk_rom, "SECOND_CORRUPT") == 0, "seed duplicate corrupt filename");
    memset(&res, 0, sizeof res);
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "second inbox scan completes");
    expect(res.rejected_count == 1, "second corrupt file rejected");
    expect(holds(junk_rom, "SECOND_CORRUPT"), "the second corrupt file stays too");

    /* Controller Pak boot inbox intake: valid 32 KiB .mpk, valid DexDrive .dex, and invalid .mpk. */
    uint8_t raw_pak[32768];
    memset(raw_pak, 0x42, sizeof raw_pak);
    uint8_t dex_pak[4160 + 32768];
    memset(dex_pak, 0x11, sizeof dex_pak);
    memcpy(dex_pak, "123-456-STD", 11);

    char raw_inbox[1100], dex_inbox[1100], bad_inbox[1100];
    join_path(raw_inbox, sizeof raw_inbox, user, "roms/my_save.mpk");
    join_path(dex_inbox, sizeof dex_inbox, user, "roms/dex_card.dex");
    join_path(bad_inbox, sizeof bad_inbox, user, "roms/broken.mpk");
    expect(write_bytes(raw_inbox, raw_pak, sizeof raw_pak) == 0, "seed valid 32 KiB Controller Pak");
    expect(write_bytes(dex_inbox, dex_pak, sizeof dex_pak) == 0, "seed valid DexDrive Controller Pak");
    expect(write_text(bad_inbox, "TOO_SHORT_PAK") == 0, "seed invalid Controller Pak");
    expect(inst_inbox_has_pending(user, NULL, &plugin, 1), "inbox detects Controller Pak drop-ins");

    memset(&res, 0, sizeof res);
    expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "cpak inbox scan completes");
    expect(res.cpak_installed_count == 2, "both valid Controller Paks imported");
    expect(res.rejected_count == 1, "invalid Controller Pak rejected");
    expect(access(raw_inbox, F_OK) != 0 && access(dex_inbox, F_OK) != 0, "consumed Controller Paks deleted from roms/");

    char saved_raw[1100], saved_dex[1100];
    join_path(saved_raw, sizeof saved_raw, user, "saves/my_save.mpk");
    join_path(saved_dex, sizeof saved_dex, user, "saves/dex_card.mpk");
    expect(access(saved_raw, F_OK) == 0, "32 KiB Controller Pak copied into saves/");
    expect(access(saved_dex, F_OK) == 0, "DexDrive Controller Pak copied into saves/");
    expect(holds(bad_inbox, "TOO_SHORT_PAK"), "the invalid Controller Pak stays");
    expect(!inst_inbox_has_pending(user, NULL, &plugin, 1), "and no later start asks for it again");
    expect(strcmp(res.last_cpak_path, saved_raw) == 0 || strcmp(res.last_cpak_path, saved_dex) == 0,
           "last_cpak_path names imported save");
}

/* Dumps that give no game say why on every start, also once the inbox remembers that it refused them. */
static void test_refusal_reason(const char *root) {
    char user[1024], junk[1100], other[1100], pak[1100], valid[1100];
    join_path(user, sizeof user, root, "refusal_user");
    expect(inst_user_prepare_game(user, "ragewars") == 0, "prepare refusal user root");
    join_path(junk, sizeof junk, user, "roms/a_garbage.z64");
    join_path(other, sizeof other, user, "roms/b_other_game.z64");
    join_path(pak, sizeof pak, user, "roms/broken.mpk");
    join_path(valid, sizeof valid, user, "roms/turok_rw.z64");

    FakePluginCtx ctx = {0};
    const InstPackImporter plugin = fake_importer(&ctx);
    char reason[512] = "";
    expect(write_text(pak, "TOO_SHORT_PAK") == 0, "seed an invalid Controller Pak");
    expect(!inst_inbox_refusal(user, NULL, &plugin, 1, reason, sizeof reason) && !reason[0], "no ROM file, no reason");

    expect(write_text(junk, "NOT_A_VALID_CARTRIDGE") == 0 && write_text(other, "SOME_OTHER_GAME") == 0, "seed bad dumps");
    InstInboxResult res = {0};
    for (int start = 0; start < 2; ++start) {
        expect(inst_inbox_process(user, NULL, &plugin, 1, NULL, NULL, &res) == 0, "the inbox runs");
        reason[0] = '\0';
        expect(inst_inbox_refusal(user, NULL, &plugin, 1, reason, sizeof reason) &&
                   strcmp(reason, "unrecognized header") == 0,
               "the start says why");
    }
    expect(res.rejected_count == 0, "a later run does not report a remembered file, the refusal still does");

    char extra[1100], empty_user[1100];
    join_path(extra, sizeof extra, user, "roms");
    join_path(empty_user, sizeof empty_user, root, "refusal_empty_user");
    reason[0] = '\0';
    expect(inst_inbox_refusal(empty_user, extra, &plugin, 1, reason, sizeof reason) && reason[0],
           "a bad dump of the read-only folder says why too");

    expect(write_text(valid, "RWUSREV1_PAYLOAD_DATA") == 0, "seed a ROM of the game");
    expect(!inst_inbox_refusal(user, NULL, &plugin, 1, reason, sizeof reason), "a ROM of the game leaves nothing to tell");
    expect(ctx.loaded == 0, "the query frees what it loaded");
}

int main(void) {
    char root[256];
    const int named = snprintf(root, sizeof root, "/tmp/mw-pk3-vfs-test-%ld", (long)getpid());
    if (named < 0 || (size_t)named >= sizeof root)
        return 2;
    rm_tree(root);
    if (mkdir_p(root) != 0) {
        (void)fprintf(stderr, "cannot create scratch dir %s\n", root);
        return 2;
    }
    test_store_archive(root);
    test_layered_vfs_and_hotswap(root);
    test_roms_inbox_scanner(root);
    test_retained_rom(root);
    test_many_editions(root);
    test_finish(root);
    test_extra_rom_dir(root);
    test_mod_rom_stays(root);
    test_stage_keeps_other_rom(root);
    test_refusal_reason(root);
    rm_tree(root);
    (void)printf("test_pk3_vfs_inbox: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
