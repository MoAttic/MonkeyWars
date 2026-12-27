/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module ROM byte order and overwrite install tests over synthetic cartridges.
 *
 * Verifies all three N64 byte-order formats (.z64, .v64, .n64), and that installing one edition over another leaves
 * both packs valid.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "../test_text.h"
#include "motech/fs.h"
#include "packaging/native/inst.h"
#include "qcommon/com_sha256.h"

/**
 * Verifies .z64, .v64, and .n64 byte-order variants normalize to identical big-endian bytes.
 * @param canonical Big-endian .z64 reference bytes.
 * @param size Byte length (multiple of 4).
 */
static void check_byte_order_permutations(const uint8_t *canonical, size_t size)
{
    Test_Check(size >= 64 && (size & 3u) == 0, "rom size aligns to 4 bytes");
    uint8_t *buf = malloc(size);
    Test_Check(buf != nullptr, "byte order scratch allocates");

    memcpy(buf, canonical, size);
    InstOrder order = INST_ORDER_N64;
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_Z64, "z64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "z64 matches canonical");

    for (size_t i = 0; i < size; i += 2) {
        buf[i] = canonical[i + 1];
        buf[i + 1] = canonical[i];
    }
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_V64, "v64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "v64 matches canonical");

    for (size_t i = 0; i < size; i += 4) {
        buf[i] = canonical[i + 3];
        buf[i + 1] = canonical[i + 2];
        buf[i + 2] = canonical[i + 1];
        buf[i + 3] = canonical[i];
    }
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_N64, "n64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "n64 matches canonical");

    free(buf);
}

/* A cartridge header and a counting body, enough to tell every byte order apart. */
static void check_orders(void)
{
    uint8_t image[256];
    for (size_t i = 0; i < sizeof image; ++i) image[i] = (uint8_t)i;
    image[0] = 0x80;
    image[1] = 0x37;
    image[2] = 0x12;
    image[3] = 0x40;
    check_byte_order_permutations(image, sizeof image);
}

/**
 * Installs two editions into one user folder, in both orders, and requires both packs to stay valid.
 * @param work Writable scratch directory.
 */
static void check_overwrite(const char *work)
{
    enum { IMAGE = 4096 };
    static uint8_t images[2][IMAGE];
    static char hashes[2][65];
    InstDump dumps[2];
    InstRom roms[2];
    for (size_t i = 0; i < 2; ++i) {
        memset(images[i], (int)i + 1, IMAGE);
        Com_SHA256(images[i], IMAGE, hashes[i]);
        dumps[i] = (InstDump){.id = i ? "synth-b" : "synth-a", .label = "synthetic", .cart = "NRWE",
                              .sha256 = hashes[i], .size = IMAGE, .supported = true};
        roms[i] = (InstRom){.kind = INST_ROM_SUPPORTED, .dump = &dumps[i], .bytes = images[i], .size = IMAGE};
        Test_Text(roms[i].sha256, sizeof roms[i].sha256, "%s", hashes[i]);
    }
    const InstGame game = {.game = "monkeywars", .game_id = "ragewars", .title = "Synthetic Game",
                           .product = "MonkeyWars", .version = "monkeywars 0.0.0 test", .dumps = dumps,
                           .dump_count = 2};
    for (size_t first = 0; first < 2; ++first) {
        char user[INST_PATH], err[512] = "";
        Test_Text(user, sizeof user, "%s/overwrite-%zu", work, first);
        Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "clean pair");
        for (size_t step = 0; step < 2; ++step) {
            const size_t edition = step ? 1 - first : first;
            Test_Check(!inst_assets_extract_pk3(&game, user, &roms[edition], nullptr, nullptr, nullptr, nullptr, 0, err,
                                                sizeof err),
                       err);
        }
        InstAssets assets;
        Test_Check(inst_assets_check(&assets, &game, user, nullptr) == INST_ASSETS_OK, assets.message);
        for (size_t i = 0; i < 2; ++i) {
            char path[INST_PATH];
            Test_Text(path, sizeof path, "%s/games/ragewars/%s.pk3", user, dumps[i].id);
            const InstDump *found = nullptr;
            Test_Check(inst_assets_verify_pk3(&game, path, &found, err, sizeof err) == INST_ASSETS_OK &&
                           found == &dumps[i],
                       "both installed packs stay valid");
        }
    }
}

/**
 * Test entry point.
 * @param argc Argument count.
 * @param argv Program name and the scratch directory.
 * @return 0 on success.
 */
int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_rom_permutations WORK");
    check_orders();
    check_overwrite(argv[1]);
    puts("rom_permutations_unit: ok (3 byte orders, overwrite both ways)");
    return 0;
}
