/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layout of unpacked assets (packaging/native/inst_layout.h) against the real ROMs: us, then de alone, a second install that
 * changes nothing, the title picture of every version, and the Shimmy setup callbacks (packaging/native/inst_shimmy.h)
 * laying a set and taking its game icon. usage: test_layout ROM_DIR WORK_DIR
 * ROM_DIR holds baserom.<id>.z64 for each id of the catalogue. An empty ROM_DIR skips the test (exit 77). */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_layout.h"
#include "packaging/native/inst_title.h"
#include "packaging/native/inst_shimmy.h"
#include "shimmy/uninstall.h"
#include <dirent.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[INST_PATH];
static const char *const kept[] = {"settings.json", "bindings.json", "paks/controller-pak.mpk", "saves/slot1.sav"};
static const char *const body[] = {"{\"game\":{\"base_version\":\"de\"}}", "{\"jump\":\"space\"}", "controller data",
                                   "save data"};

static const char *path(const char *dir, const char *name) {
    static char buf[8][INST_PATH];
    static int slot;
    char *out = buf[slot++ % 8];
    Test_Check(snprintf(out, INST_PATH, "%s/%s", dir, name) < INST_PATH, "test path fits");
    return out;
}

static int unlink_one(const char *file, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(file);
}

static void spit(const char *file, const char *text) {
    FILE *f = fopen(file, "wb");
    Test_Check(f && fputs(text, f) >= 0 && !fclose(f), file);
}

static char *slurp(const char *file, size_t *size) {
    FILE *f = fopen(file, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    char *bytes = malloc(*size + 1);
    Test_Check(bytes && fread(bytes, 1, *size, f) == *size, "read");
    fclose(f);
    bytes[*size] = 0;
    return bytes;
}

/* One line per entry: relative path, size, modification time in nanoseconds, a hash of the content. */
static int by_name(const struct dirent **a, const struct dirent **b) {
    return strcmp((*a)->d_name, (*b)->d_name);
}

static void snapshot(const char *dir, const char *rel, char *out, size_t capacity) {
    struct dirent **list;
    int count = scandir(dir, &list, NULL, (int (*)(const struct dirent **, const struct dirent **))by_name);
    Test_Check(count >= 0, "scandir");
    for (int i = 0; i < count; ++i) {
        const char *name = list[i]->d_name;
        if (strcmp(name, ".") && strcmp(name, "..")) {
            char full[INST_PATH], relative[INST_PATH];
            snprintf(full, sizeof full, "%s/%s", dir, name);
            snprintf(relative, sizeof relative, "%s%s%s", rel, *rel ? "/" : "", name);
            struct stat st;
            Test_Check(!lstat(full, &st), full);
            size_t used = strlen(out);
            Test_Check(capacity - used > strlen(relative) + 96, "complete file snapshot fits");
            if (S_ISDIR(st.st_mode)) {
                snprintf(out + used, capacity - used, "%s/ %lld\n", relative, (long long)st.st_mtim.tv_nsec);
                snapshot(full, relative, out, capacity);
            } else {
                size_t size = 0;
                char *bytes = slurp(full, &size);
                unsigned long long hash = 1469598103934665603ull;
                for (size_t k = 0; bytes && k < size; ++k)
                    hash = (hash ^ (unsigned char)bytes[k]) * 1099511628211ull;
                free(bytes);
                snprintf(out + used, capacity - used, "%s %lld %lld.%09ld %016llx\n", relative, (long long)st.st_size,
                         (long long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec, hash);
            }
        }
        free(list[i]);
    }
    free(list);
}

static void user_files_kept(const char *what) {
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; ++i) {
        size_t size = 0;
        char *held = slurp(path(root, kept[i]), &size);
        Test_Check(held && size == strlen(body[i]) && !memcmp(held, body[i], size), what);
        free(held);
    }
}

/* The names inside F/packs, sorted, joined by a space. */
static void packs_listing(char *out, size_t capacity) {
    struct dirent **list;
    int count = scandir(path(root, "packs"), &list, NULL,
                        (int (*)(const struct dirent **, const struct dirent **))by_name);
    Test_Check(count >= 0, "packs folder");
    out[0] = '\0';
    for (int i = 0; i < count; ++i) {
        if (strcmp(list[i]->d_name, ".") && strcmp(list[i]->d_name, ".."))
            snprintf(out + strlen(out), capacity - strlen(out), "%s%s", *out ? " " : "", list[i]->d_name);
        free(list[i]);
    }
    free(list);
}

static void record_is(const char *text) {
    size_t size = 0;
    char *held = slurp(path(root, "packs/ROMS"), &size);
    Test_Check(held && !strcmp(held, text), "the record lists the ids laid, one per line");
    free(held);
}

static void install(const InstDump *const *want, size_t count, const InstRom *roms, size_t rom_count,
                    InstLayoutResult *result) {
    char error[512];
    Test_Check(!inst_layout_apply(&inst_game, root, want, count, roms, rom_count, NULL, NULL, result, error,
                                  sizeof error),
               error);
}

static int protect(const char *file, const struct stat *st, int flag, struct FTW *ftw) {
    (void)flag, (void)ftw;
    return chmod(file, S_ISDIR(st->st_mode) ? 0555 : 0444);
}

static int writable(const char *file, const struct stat *st, int flag, struct FTW *ftw) {
    (void)flag, (void)ftw;
    return chmod(file, S_ISDIR(st->st_mode) ? 0755 : 0644);
}

static void desktop_install(const char *work, const InstRom *rom, const InstDump *const *dump) {
    char base[INST_PATH], error[512], install_dir[INST_PATH], home[INST_PATH];
    snprintf(install_dir, sizeof install_dir, "%s/Program Files/MonkeyWars", work);
    Test_Check(!inst_program_base(base, sizeof base, install_dir, true), "program base");
    spit(path(install_dir, inst_game.game), "game binary"); /* Shimmy's uninstaller takes a folder holding the game */
    InstLayoutResult result;
    Test_Check(!inst_layout_apply(&inst_game, base, dump, 5, rom, 5, NULL, NULL, &result, error, sizeof error),
               error);
    Test_Check(result.count == 5 && inst_layout_recorded(base), "all versions under base");
    Test_Check(!nftw(install_dir, protect, 16, FTW_DEPTH | FTW_PHYS), "protect program");
    const InstDump *laid[INST_LAYOUT_LIMIT];
    size_t laid_count = 0;
    Test_Check(!inst_layout_read(&inst_game, base, laid, INST_LAYOUT_LIMIT, &laid_count) && laid_count == 5,
               "read-only setup detection");
    for (size_t i = 0; i < 5; ++i) {
        InstPack *pack = inst_layout_open(&inst_game, base, dump[i]);
        Test_Check(pack && inst_pack_current(pack), dump[i]->id);
        size_t start, bytes;
        Test_Check(inst_pack_range(pack, 4, &start, &bytes), "world range");
        uint8_t *world = malloc(bytes);
        Test_Check(world && !inst_pack_read(pack, start, world, bytes) &&
                       !memcmp(world, rom[i].bytes + start, bytes), "world textures and resource bytes match");
        free(world);
        Test_Check(inst_pack_range(pack, 3, &start, &bytes), "audio range");
        uint8_t *data = malloc(bytes);
        Test_Check(data && !inst_pack_read(pack, start, data, bytes) &&
                       !memcmp(data, rom[i].bytes + start, bytes), "all wave and bank bytes match");
        free(data);
        /* The regional menu fixups affect widgets, never the image section. */
        Test_Check(inst_pack_range(pack, 2, &start, &bytes), "graphics range");
        const uint8_t *p = rom[i].bytes + start + 64;
        size_t offset = (size_t)p[0] << 24 | (size_t)p[1] << 16 | (size_t)p[2] << 8 | p[3];
        Test_Check(offset < bytes, "texture start");
        data = malloc(bytes - offset);
        Test_Check(data && !inst_pack_read(pack, start + offset, data, bytes - offset) &&
                       !memcmp(data, rom[i].bytes + start + offset, bytes - offset), "all image bytes match");
        free(data);
        inst_pack_close(pack);
    }
    Test_Check(!nftw(install_dir, writable, 16, FTW_PHYS), "enable setup writes");
    Test_Check(!inst_layout_apply(&inst_game, base, dump, 5, NULL, 0, NULL, NULL, &result, error, sizeof error),
               error);
    for (size_t i = 0; i < 5; ++i)
        Test_Check(!result.laid[i], "upgrade reuses verified individual files");
    /* Shimmy's silent Keep User Data uninstall, with the profile folders in the work folder so no real shortcut is
     * touched. The player files live in the user folder, outside the install folder. */
    snprintf(home, sizeof home, "%s/home", work);
    Test_Check(!mkdir(home, 0755) || access(home, F_OK) == 0, "home folder");
    setenv("HOME", home, 1);
    setenv("XDG_DATA_HOME", path(home, "share"), 1);
    setenv("XDG_STATE_HOME", path(home, "state"), 1);
    char *argv[] = {"monkeywars", "--uninstall", "--silent", "--keep-user-data", "--install-dir", install_dir, NULL};
    Test_Check(shimmy_uninstall_main(inst_shimmy_game(), 6, argv) == 0, "Shimmy's uninstaller succeeds");
    Test_Check(access(base, F_OK) && access(install_dir, F_OK), "uninstall removes media and the program folder");
    user_files_kept("uninstall preserves player files");
}

/* Shimmy's wizard runs these: validation names the cartridge, the set lays its packs into the stage, and the game icon
 * is the Frag Tag monkey face. */
static void shimmy_setup(const char *rom_dir, const char *work) {
    char us[INST_PATH], de[INST_PATH], stage[INST_PATH], base[INST_PATH], key[64], label[128], err[1024];
    snprintf(us, sizeof us, "%s", path(rom_dir, "baserom.us.z64"));
    snprintf(de, sizeof de, "%s", path(rom_dir, "baserom.de.z64"));
    Test_Check(inst_shimmy_validate_media(us, key, sizeof key, label, sizeof label, err, sizeof err, NULL) &&
                   !strcmp(key, "us") && label[0],
               "a supported ROM is named by its cartridge");
    snprintf(stage, sizeof stage, "%s/shimmy-stage", work);
    const char *const set[] = {de, us, de};
    Test_Check(inst_shimmy_extract_media_set(set, 3, stage, NULL, NULL, err, sizeof err, NULL), err);
    Test_Check(snprintf(base, sizeof base, "%s/base", stage) < (int)sizeof base, "stage base path fits");
    const InstDump *laid[INST_LAYOUT_LIMIT];
    size_t laid_count = 0;
    Test_Check(!inst_layout_read(&inst_game, base, laid, INST_LAYOUT_LIMIT, &laid_count) && laid_count == 2 &&
                   !strcmp(laid[0]->id, "us") && !strcmp(laid[1]->id, "de"),
               "the set lays one pack per cartridge under base, in catalogue order");
    uint8_t *rgba = NULL;
    int w = 0, h = 0;
    Test_Check(inst_shimmy_extract_icon(us, &rgba, &w, &h, NULL) && rgba && w == INST_SHIMMY_GAME_ICON_SIZE &&
                   h == INST_SHIMMY_GAME_ICON_SIZE,
               "the game icon is the monkey face of the ROM");
    size_t opaque = 0;
    for (size_t i = 0; rgba && i < (size_t)w * (size_t)h; i++)
        opaque += rgba[i * 4 + 3] != 0;
    Test_Check(opaque > 0, "the game icon has pixels");
    free(rgba);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_layout ROM_DIR WORK_DIR");
    if (!argv[1][0])
        return 77;
    snprintf(root, sizeof root, "%s/user", argv[2]);
    nftw(root, unlink_one, 16, FTW_DEPTH | FTW_PHYS);
    Test_Check(!mkdir(argv[2], 0755) || access(argv[2], F_OK) == 0, "work folder");
    Test_Check(!mkdir(root, 0755), "install folder");
    Test_Check(!mkdir(path(root, "paks"), 0755) && !mkdir(path(root, "saves"), 0755), "user folders");
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; ++i)
        spit(path(root, kept[i]), body[i]);
    Test_Check(!inst_layout_exists(root), "a folder with no packs holds no install");

    InstRom rom[5];
    const InstDump *dump[5];
    static const char *const id[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    for (size_t i = 0; i < 5; ++i) {
        char file[INST_PATH], name[64];
        snprintf(name, sizeof name, "baserom.%s.z64", id[i]);
        snprintf(file, sizeof file, "%s", path(argv[1], name));
        Test_Check(inst_rom_load(&rom[i], &inst_game, file) == INST_ROM_SUPPORTED, file);
        dump[i] = rom[i].dump;
        Test_Check(!strcmp(dump[i]->id, id[i]), "the ROM file is the version its name says");
        /* the title picture is in every version */
        int w = 0, h = 0;
        uint8_t *pixels = inst_title_decode(rom[i].bytes, rom[i].size, &w, &h);
        Test_Check(pixels && w == 284 && h == 222, "the title picture of this version decodes at 284x222");
        free(pixels);
    }
    const InstRom *us = &rom[1], *de = &rom[4];
    InstLayoutResult result;
    char listing[512];
    static char before[262144], after[262144];

    /* us */
    install(&dump[1], 1, us, 1, &result);
    Test_Check(result.count == 1 && result.laid[0] && result.record_written, "us is laid");
    packs_listing(listing, sizeof listing);
    Test_Check(!strcmp(listing, "ROMS us"), "packs holds the record and the us pack");
    record_is("us\n");
    Test_Check(inst_layout_exists(root), "a laid install is seen as an existing install");
    InstPack *pack = inst_layout_open(&inst_game, root, dump[1]);
    Test_Check(pack != NULL, "the us pack verifies");
    inst_pack_close(pack);
    user_files_kept("installing us leaves settings, bindings and saves byte equal");

    /* de alone */
    install(&dump[4], 1, de, 1, &result);
    Test_Check(result.count == 1 && result.laid[0] && result.record_written && result.removed > 0,
               "de is laid and the us pack is removed");
    packs_listing(listing, sizeof listing);
    Test_Check(!strcmp(listing, "ROMS de"), "only the de assets remain");
    record_is("de\n");
    Test_Check(!inst_layout_open(&inst_game, root, dump[1]), "the us pack is gone");
    pack = inst_layout_open(&inst_game, root, dump[4]);
    Test_Check(pack != NULL, "the de pack verifies");
    inst_pack_close(pack);
    user_files_kept("reinstalling with de alone leaves settings, bindings and saves byte equal");

    /* a second install of the same ROMs changes nothing */
    before[0] = after[0] = '\0';
    snapshot(root, "", before, sizeof before);
    install(&dump[4], 1, de, 1, &result);
    Test_Check(result.count == 1 && !result.laid[0] && !result.record_written && result.removed == 0,
               "a second install lays nothing, writes nothing and removes nothing");
    snapshot(root, "", after, sizeof after);
    Test_Check(!strcmp(before, after), "a second install leaves every file, size and time as it was");
    install(&dump[4], 1, NULL, 0, &result);
    after[0] = '\0';
    snapshot(root, "", after, sizeof after);
    Test_Check(!strcmp(before, after), "a verified pack needs no ROM to stay");

    /* both, in catalogue order, then idempotent */
    const InstDump *both[2] = {dump[4], dump[1]};
    InstRom roms[2];
    memcpy(&roms[0], de, sizeof roms[0]);
    memcpy(&roms[1], us, sizeof roms[1]);
    install(both, 2, roms, 2, &result);
    packs_listing(listing, sizeof listing);
    Test_Check(!strcmp(listing, "ROMS de us"), "both packs are laid");
    record_is("us\nde\n");
    before[0] = after[0] = '\0';
    snapshot(root, "", before, sizeof before);
    install(both, 2, roms, 2, &result);
    snapshot(root, "", after, sizeof after);
    Test_Check(!strcmp(before, after) && !result.record_written && result.removed == 0,
               "a second install of two ROMs changes no file");
    user_files_kept("installing two ROMs leaves settings, bindings and saves byte equal");

    /* legacy 1.0.2 single-ROM packs.current + packs/<gen> migrates automatically on read */
    {
        Test_Check(!remove(path(root, "packs/ROMS")), "remove packs/ROMS for legacy single-ROM test");
        Test_Check(!rename(path(root, "packs/de"), path(root, "packs/cart-14651-0")), "move de into legacy gen");
        Test_Check(!nftw(path(root, "packs/us"), unlink_one, 16, FTW_DEPTH | FTW_PHYS), "drop us for single-ROM test");
        spit(path(root, "packs.current"), "cart-14651-0\n");
        const InstDump *laid[INST_LAYOUT_LIMIT];
        size_t laid_count = 0;
        Test_Check(!inst_layout_read(&inst_game, root, laid, INST_LAYOUT_LIMIT, &laid_count) &&
                       laid_count == 1 && laid[0] == dump[4],
                   "legacy single-ROM packs.current migrates into packs/de and packs/ROMS");
        Test_Check(access(path(root, "packs.current"), F_OK) != 0, "packs.current is removed after migration");
        packs_listing(listing, sizeof listing);
        Test_Check(!strcmp(listing, "ROMS de"), "packs holds ROMS and de after single-ROM migration");
        record_is("de\n");
        pack = inst_layout_open(&inst_game, root, dump[4]);
        Test_Check(pack != NULL, "migrated single-ROM de pack verifies");
        inst_pack_close(pack);
        user_files_kept("legacy single-ROM migration leaves settings, bindings and saves byte equal");
    }

    /* legacy 1.0.2 multi-ROM packs.current + packs/<gen>/<id> migrates automatically on read */
    {
        install(both, 2, roms, 2, &result);
        Test_Check(!remove(path(root, "packs/ROMS")), "remove packs/ROMS for legacy multi-ROM test");
        Test_Check(!mkdir(path(root, "packs/cart-14651-1"), 0755), "create legacy multi-ROM gen");
        Test_Check(!rename(path(root, "packs/us"), path(root, "packs/cart-14651-1/us")), "move us into multi gen");
        Test_Check(!rename(path(root, "packs/de"), path(root, "packs/cart-14651-1/de")), "move de into multi gen");
        spit(path(root, "packs.current"), "cart-14651-1\n");
        const InstDump *laid[INST_LAYOUT_LIMIT];
        size_t laid_count = 0;
        Test_Check(!inst_layout_read(&inst_game, root, laid, INST_LAYOUT_LIMIT, &laid_count) &&
                       laid_count == 2 && laid[0] == dump[1] && laid[1] == dump[4],
                   "legacy multi-ROM packs.current migrates into packs/us, packs/de and packs/ROMS");
        Test_Check(access(path(root, "packs.current"), F_OK) != 0, "packs.current is removed after multi migration");
        packs_listing(listing, sizeof listing);
        Test_Check(!strcmp(listing, "ROMS de us"), "packs holds ROMS, de and us after multi-ROM migration");
        record_is("us\nde\n");
        user_files_kept("legacy multi-ROM migration leaves settings, bindings and saves byte equal");
    }

    desktop_install(argv[2], rom, dump);
    shimmy_setup(argv[1], argv[2]);
    for (size_t i = 0; i < 5; ++i)
        inst_rom_free(&rom[i]);
    puts("install layout: ok");
    return 0;
}
