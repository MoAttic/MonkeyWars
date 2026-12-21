/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Pack_Mount, Pack_Plugin and the plain cartridge reader on a generated user tree: the base pack holds
 * base/rom.z64, a mod layer above it wins a path, a missing mod fails the mount and a range past the end of the
 * image fails the read.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets/pack_cart.h"
#include "assets/pack_plugin.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

#define ROOT "pack_cart_test_root"

/**
 * Writes a file.
 * @param path File path.
 * @param data The bytes.
 * @param size Their count.
 */
static void put_file(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    CHECK(file);
    CHECK(fwrite(data, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

static uint8_t rnc[512];
static int pos, slot, bit_count;

/**
 * Appends flag bits to the method 2 fixture, most significant bit first.
 * @param v The value.
 * @param n How many low bits of the value.
 */
static void bits2(unsigned v, int n)
{
    for (int i = n - 1; i >= 0; i--) {
        if (!bit_count) { slot = pos++; rnc[slot] = 0; }
        if ((v >> i) & 1) rnc[slot] |= (uint8_t)(0x80u >> bit_count);
        bit_count = (bit_count + 1) % 8;
    }
}

/**
 * Builds a method 2 stream of literals in rnc.
 * @param bytes What it unpacks to.
 * @param size Their count.
 * @return The stream length.
 */
static int stream2(const uint8_t *bytes, int size)
{
    memset(rnc, 0, sizeof rnc);
    pos = 18;
    bit_count = 0;
    bits2(0, 2);
    for (int i = 0; i < size; i++) { bits2(0, 1); rnc[pos++] = bytes[i]; }
    bits2(15, 4); rnc[pos++] = 0; bits2(0, 1);
    memcpy(rnc, "RNC\2", 4);
    const uint32_t packed = (uint32_t)pos - 18;
    rnc[4] = 0; rnc[5] = 0; rnc[6] = 0; rnc[7] = (uint8_t)size;
    rnc[8] = 0; rnc[9] = 0; rnc[10] = (uint8_t)(packed >> 8); rnc[11] = (uint8_t)packed;
    const uint16_t crc_out = Pack_RncCrc16(bytes, (size_t)size), crc_in = Pack_RncCrc16(rnc + 18, packed);
    rnc[12] = (uint8_t)(crc_out >> 8); rnc[13] = (uint8_t)crc_out;
    rnc[14] = (uint8_t)(crc_in >> 8); rnc[15] = (uint8_t)crc_in;
    rnc[16] = 0; rnc[17] = 1;
    return pos;
}

/**
 * Removes the files and folders of the generated tree. Absent entries are ignored.
 */
static void clean_tree(void)
{
    remove(ROOT "/base/rom.z64");
    remove(ROOT "/mods/over/rom.z64");
    rmdir(ROOT "/mods/over/data");
    rmdir(ROOT "/mods/over");
    rmdir(ROOT "/mods");
    rmdir(ROOT "/base");
    rmdir(ROOT);
}

/**
 * Runs the cartridge, mount and plugin checks.
 * @return 0 when every check passed.
 */
int main(void)
{
    clean_tree();
    CHECK(mkdir(ROOT, 0755) == 0);
    mkdir(ROOT "/base", 0755);
    mkdir(ROOT "/mods", 0755);
    mkdir(ROOT "/mods/over", 0755);
    uint8_t text[40];
    for (size_t i = 0; i < sizeof text; i++) text[i] = (uint8_t)(i * 5 + 1);
    const int length = stream2(text, (int)sizeof text);
    uint8_t image[256];
    memset(image, 0xAB, sizeof image);
    memcpy(image + 64, rnc, (size_t)length);
    put_file(ROOT "/base/rom.z64", image, sizeof image);

    MoTechVfs *vfs = motech_vfs_create();
    CHECK(vfs);
    CHECK(Pack_Mount(nullptr, ROOT, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_Mount(vfs, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_Mount(vfs, ROOT, "Bad Name") == MOTECH_ERR_INVALID);
    CHECK(Pack_Mount(vfs, ROOT, "missing") == MOTECH_ERR_NOT_FOUND);
    CHECK(motech_vfs_layer_count(vfs) == 0);
    CHECK(Pack_Mount(vfs, ROOT, "over") == MOTECH_OK);
    CHECK(motech_vfs_layer_count(vfs) == 2);
    CHECK(strcmp(motech_vfs_layer_name(vfs, 1), "over") == 0);

    const MoTechPluginInfo info = Pack_Plugin(vfs);
    CHECK(info.kind == MOTECH_PLUGIN_PACK && info.api && info.name);
    CHECK(Pack_Plugin(nullptr).api == nullptr);
    const MoTechPackApi *api = info.api;
    CHECK(api->exists(api->self, PACK_CART_FILE) == 1);
    CHECK(api->exists(api->self, "missing.bin") == 0);

    CHECK(Pack_CartRead(0, image, 1) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_CartOpen(nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_CartOpen(vfs) == MOTECH_OK);
    CHECK(Pack_CartSize() == sizeof image);
    uint8_t back[16];
    CHECK(Pack_CartRead(0, back, sizeof back) == MOTECH_OK && back[0] == 0xAB && back[15] == 0xAB);
    CHECK(Pack_CartRead((uint32_t)sizeof image - 4, back, 4) == MOTECH_OK);
    CHECK(Pack_CartRead((uint32_t)sizeof image - 3, back, 4) == MOTECH_ERR_FORMAT);
    CHECK(Pack_CartRead(0xFFFFFFFFu, back, 1) == MOTECH_ERR_FORMAT);
    CHECK(Pack_CartRead(0, nullptr, 1) == MOTECH_ERR_INVALID);

    uint8_t *out = nullptr;
    size_t size = 0;
    CHECK(Pack_CartReadStream(64, &out, &size) == MOTECH_OK);
    CHECK(size == sizeof text && memcmp(out, text, size) == 0);
    free(out);
    out = nullptr;
    CHECK(Pack_CartReadStream(0, &out, &size) == MOTECH_ERR_FORMAT && !out && size == 0);
    CHECK(Pack_CartReadStream(0x1000, &out, &size) == MOTECH_ERR_FORMAT && !out);

    /* The mod layer wins a path the base also holds. */
    mkdir(ROOT "/mods/over/data", 0755);
    put_file(ROOT "/mods/over/rom.z64", image, 32);
    CHECK(Pack_CartOpen(vfs) == MOTECH_OK);
    CHECK(Pack_CartSize() == 32);
    Pack_CartClose();
    CHECK(Pack_CartSize() == 0);

    motech_vfs_destroy(vfs);
    clean_tree();
    puts("pack_cart: ok");
    return 0;
}
