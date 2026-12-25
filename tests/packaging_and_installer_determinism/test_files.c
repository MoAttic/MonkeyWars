/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical files and digests of the installer's writers on disk: pack slices with their
 * manifest, and the inbox copies of a ROM and a Controller Pak. */
#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <sys/stat.h>

#include "determinism.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_inbox.h"

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st;
    (void)flag;
    (void)ftw;
    return remove(path);
}

static void remove_tree(const char *path) {
    Test_Check(!nftw(path, remove_entry, 8, FTW_DEPTH | FTW_PHYS) || errno == ENOENT,
               "empty the work folder");
}

enum { ROM = 4096, CPAK = 32768, DEX = 4160 + CPAK, BIG = 65536 };

static size_t read_file(const char *path, uint8_t *bytes) {
    FILE *f = fopen(path, "rb");
    Test_Check(f != nullptr, "open a written file");
    const size_t size = fread(bytes, 1, BIG, f);
    Test_Check(size < BIG && !ferror(f), "read a written file");
    Test_Check(!fclose(f), "close a written file");
    return size;
}

static void write_file(const char *path, const uint8_t *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size, "write a source file");
    Test_Check(!fclose(f), "close a source file");
}

static void pack_slices(const char *work) {
    static uint8_t rom_bytes[ROM], back[BIG];
    for (size_t i = 0; i < ROM; ++i)
        rom_bytes[i] = (uint8_t)(i * 11 + i / 256);
    const InstDump dump = {.id = "test", .label = "test", .size = ROM, .supported = true};
    const InstPackSlice slices[3] = {
        {"header.bin", 0, 64}, {"code.bin", 64, 1001}, {"tail.bin", ROM - 5, 5}};
    char *text[RUNS];
    size_t length[RUNS];
    for (int run = 0; run < RUNS; ++run) {
        char stage[1024], path[1200];
        Test_Check(snprintf(stage, sizeof stage, "%s/stage%d", work, run) > 0, "path");
        Test_Check(!mkdir(stage, 0755), "stage folder");
        InstRom rom;
        memset(&rom, poisons[run], sizeof rom);
        rom.kind = INST_ROM_SUPPORTED;
        rom.bytes = rom_bytes;
        rom.size = ROM;
        rom.dump = &dump;
        InstManifest m;
        memset(&m, poisons[run], sizeof m);
        poison_heap(poisons[run]);
        Test_Check(!inst_pack_extract_slices(&rom, stage, slices, 3, m.files),
                   "extract the slices");
        for (size_t i = 0; i < 3; ++i) {
            Test_Check(snprintf(path, sizeof path, "%s/%s", stage, slices[i].name) > 0, "path");
            const size_t size = read_file(path, back);
            same_bytes(back, size, rom_bytes + slices[i].offset, slices[i].size,
                       "a slice holds the ROM's bytes");
        }
        m.format = INST_FORMAT;
        strcpy(m.game, "monkeywars");
        strcpy(m.dump, "test");
        memset(m.dump_sha256, '0', 64);
        m.dump_sha256[64] = 0;
        m.source_order[0] = 0;
        m.extracted[0] = 0;
        m.file_count = 3;
        m.world = nullptr;
        text[run] = inst_manifest_text(&m, &length[run]);
        Test_Check(text[run] != nullptr, "manifest of the slices");
    }
    same_bytes(text[0], length[0], text[1], length[1], "names, sizes and digests are stable");
    free(text[0]);
    free(text[1]);
}

static void inbox_copies(const char *work) {
    static uint8_t source[BIG], back[BIG];
    for (size_t i = 0; i < DEX; ++i)
        source[i] = (uint8_t)(i * 3 + i / 512);
    static const uint8_t magic[11] = {'1', '2', '3', '-', '4', '5', '6', '-', 'S', 'T', 'D'};
    memcpy(source, magic, sizeof magic);
    char rom[1024], pak[1024], dex[1024];
    Test_Check(snprintf(rom, sizeof rom, "%s/game.z64", work) > 0, "path");
    Test_Check(snprintf(pak, sizeof pak, "%s/plain.mpk", work) > 0, "path");
    Test_Check(snprintf(dex, sizeof dex, "%s/drive.dex", work) > 0, "path");
    write_file(rom, source, ROM);
    write_file(pak, source, CPAK);
    write_file(dex, source, DEX);
    for (int run = 0; run < RUNS; ++run) {
        char user[1024], saved[INST_PATH], error[256];
        Test_Check(snprintf(user, sizeof user, "%s/user%d", work, run) > 0, "path");
        poison_heap(poisons[run]);
        Test_Check(!inst_inbox_stage_rom(user, rom, saved, sizeof saved, error, sizeof error),
                   "stage a ROM");
        same_bytes(back, read_file(saved, back), source, ROM, "the staged ROM is the source");
        Test_Check(!inst_inbox_import_cpak(user, pak, saved, sizeof saved, error, sizeof error),
                   "import a pak");
        same_bytes(back, read_file(saved, back), source, CPAK, "the saved pak is the source");
        Test_Check(!inst_inbox_import_cpak(user, dex, saved, sizeof saved, error, sizeof error),
                   "import a DexDrive");
        same_bytes(back, read_file(saved, back), source, DEX,
                   "the saved DexDrive file is the source");
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_files <work folder>");
    remove_tree(argv[1]);
    Test_Check(!mkdir(argv[1], 0755), "work folder");
    pack_slices(argv[1]);
    inbox_copies(argv[1]);
    remove_tree(argv[1]);
    return EXIT_SUCCESS;
}
