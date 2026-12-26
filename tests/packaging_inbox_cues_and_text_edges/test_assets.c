// SPDX-License-Identifier: GPL-3.0-or-later
/* The pack checks of inst_assets.c against hostile .pk3 archives and hostile slice layouts. */
#include <errno.h>

#include "packaging/native/inst.h"
#include "qcommon/com_sha256.h"

#include "fixtures.h"
#include "../test_text.h"

#define HEX "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define OTHER "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"

static const InstDump g_dumps[] = {
    {"edge", "Edge", "NEDE", 0, HEX, "0", 64, true},
    {"held", "Held", "NEDE", 1, HEX, "0", 64, false},
    {"us-rev1", "USA", "NEDE", 2, HEX, "0", 64, true},
};
static const InstGame g_game = {.game = "edges",
                                .game_id = "edges",
                                .title = "Edges",
                                .product = "Edges",
                                .version = "edges 1.0.0 g0",
                                .dumps = g_dumps,
                                .dump_count = sizeof g_dumps / sizeof g_dumps[0]};

static char g_work[FIXTURE_PATH];

#define PACK(format, game, dump, sha)                                                              \
    "{\"format\":" format ",\"game\":\"" game "\",\"dump\":{\"id\":\"" dump "\",\"sha256\":\"" sha \
    "\"}}"
#define GOOD PACK("2", "edges", "edge", HEX)

static InstAssetsStatus verify_bytes(const void *bytes, size_t size) {
    char path[FIXTURE_PATH], why[512] = "";
    join_path(path, g_work, "case.pk3");
    write_file(path, bytes, size);
    const InstDump *dump = nullptr;
    const InstAssetsStatus status = inst_assets_verify_pk3(&g_game, path, &dump, why, sizeof why);
    CHECK(why[0] && (status == INST_ASSETS_OK) == (dump != nullptr));
    return status;
}

static InstAssetsStatus verify_members(const ZipMember *members, size_t count) {
    static Zip z;
    zip_make(&z, members, count);
    return verify_bytes(z.bytes, z.size);
}

static InstAssetsStatus verify_index(const char *json, size_t size) {
    const ZipMember m = {INST_PACK_FILE, json, (uint32_t)size, 0, 0};
    return verify_members(&m, 1);
}

#define INDEX(json) verify_index(json, sizeof(json) - 1)

static void pack_index(void) {
    CHECK(INDEX(GOOD) == INST_ASSETS_OK);
    CHECK(INDEX(PACK("3", "edges", "edge", HEX)) == INST_ASSETS_NEWER);
    CHECK(INDEX(PACK("1", "edges", "edge", HEX)) == INST_ASSETS_OLDER);
    CHECK(INDEX(PACK("2", "other", "edge", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("2", "edges", "gone", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("2", "edges", "held", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("2", "edges", "edge", OTHER)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("2", "edges", "us-rev1", HEX)) == INST_ASSETS_OLDER); /* no pack version */
    CHECK(INDEX("") == INST_ASSETS_DAMAGED);
    CHECK(INDEX("{}") == INST_ASSETS_DAMAGED);
    CHECK(INDEX(GOOD "\0") == INST_ASSETS_DAMAGED); /* a NUL hides what follows it */
}

static void hostile_archives(void) {
    const ZipMember index = {INST_PACK_FILE, GOOD, sizeof GOOD - 1, 0, 0};
    CHECK(verify_members(nullptr, 0) == INST_ASSETS_DAMAGED);
    const ZipMember twice[] = {index, index};
    CHECK(verify_members(twice, 2) == INST_ASSETS_DAMAGED);
    static const char *const names[] = {"../evil", "/evil", "a/../../evil", "a\\evil", "rom.z64"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        const ZipMember pair[] = {index, {names[i], "x", 1, 0, 0}};
        CHECK(verify_members(pair, 2) == INST_ASSETS_DAMAGED);
    }
    const ZipMember empty[] = {index, {"data/empty", "", 0, 0, 0}, {"data/", "", 0, 0, 0}};
    CHECK(verify_members(empty, 3) == INST_ASSETS_OK);
    const ZipMember deflated = {INST_PACK_FILE, "\x03\x00", 2, 8, 0};
    CHECK(verify_members(&deflated, 1) == INST_ASSETS_DAMAGED);
    const ZipMember locked = {INST_PACK_FILE, GOOD, sizeof GOOD - 1, 0, 1};
    CHECK(verify_members(&locked, 1) == INST_ASSETS_DAMAGED);

    static Zip good, z;
    zip_make(&good, &index, 1);
    for (size_t size = 0; size < good.size; size += 7)
        CHECK(verify_bytes(good.bytes, size) == INST_ASSETS_DAMAGED);
    z = good;
    z.bytes[30 + strlen(INST_PACK_FILE)] ^= 1u; /* data no longer matches its checksum */
    CHECK(verify_bytes(z.bytes, z.size) == INST_ASSETS_DAMAGED);
    z = good;
    put_le16(z.bytes + z.end + 10, 500); /* more entries than the directory can hold */
    CHECK(verify_bytes(z.bytes, z.size) == INST_ASSETS_DAMAGED);
    z = good;
    put_le32(z.bytes + z.end + 16, UINT32_MAX);
    CHECK(verify_bytes(z.bytes, z.size) == INST_ASSETS_DAMAGED);
    z = good;
    put_le32(z.bytes + z.central + 42, (uint32_t)z.size); /* a member outside the file */
    CHECK(verify_bytes(z.bytes, z.size) == INST_ASSETS_DAMAGED);
}

static void startup_check(void) {
    char user[FIXTURE_PATH], path[FIXTURE_PATH], stale[FIXTURE_PATH];
    static InstAssets a;
    join_path(user, g_work, "user");
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_MISSING);
    CHECK(inst_user_prepare_game(user, "edges") == 0);
    CHECK(inst_assets_check(&a, &g_game, user, "") == INST_ASSETS_MISSING);

    /* an interrupted extraction is cleared away, and a link out of the tree is not followed */
    join_path(stale, user, "games/edges/.edge.pk3.tmp.junk");
    CHECK(mkdir(stale, 0755) == 0);
    join_path(path, stale, "link");
    char outside[FIXTURE_PATH];
    join_path(outside, g_work, "outside");
    CHECK(mkdir(outside, 0755) == 0);
    CHECK(symlink("../../../../outside", path) == 0);
    join_path(path, outside, "kept");
    write_file(path, "k", 1);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_MISSING);
    CHECK(!exists(stale) && exists(path));

    join_path(path, user, "games/edges/edge.pk3");
    write_file(path, "", 0);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_DAMAGED && a.message[0]);
    static Zip z;
    const ZipMember newer = {INST_PACK_FILE, PACK("3", "edges", "edge", HEX),
                             sizeof PACK("3", "edges", "edge", HEX) - 1, 0, 0};
    zip_make(&z, &newer, 1);
    write_file(path, z.bytes, z.size);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_NEWER);
    const ZipMember good = {INST_PACK_FILE, GOOD, sizeof GOOD - 1, 0, 0};
    zip_make(&z, &good, 1);
    write_file(path, z.bytes, z.size);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_OK);
    CHECK(a.dump == &g_dumps[0] && !strcmp(a.cart, path));

    CHECK(inst_set_fs_game("../up") == -1);
    CHECK(inst_set_fs_game("nomod") == 0);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_IO);
    CHECK(inst_set_fs_game(nullptr) == 0);

    static char longest[INST_PATH];
    memset(longest, 'p', sizeof longest - 1);
    CHECK(inst_assets_check(&a, &g_game, longest, nullptr) == INST_ASSETS_IO);
}

static void hostile_slices(void) {
    static uint8_t bytes[64];
    for (size_t i = 0; i < sizeof bytes; ++i)
        bytes[i] = (uint8_t)i;
    InstDump dump = g_dumps[0];
    InstRom rom = {.kind = INST_ROM_SUPPORTED, .bytes = bytes, .size = sizeof bytes, .dump = &dump};
    char stage[FIXTURE_PATH], path[FIXTURE_PATH];
    join_path(stage, g_work, "stage");
    CHECK(mkdir(stage, 0755) == 0);
    static InstFile files[INST_MAX_FILES];
    static const InstPackSlice bad[][2] = {
        {{"../up", 0, 8}, {"b", 8, 8}},    {{"/abs", 0, 8}, {"b", 8, 8}},
        {{"a/b", 0, 8}, {"b", 8, 8}},      {{"", 0, 8}, {"b", 8, 8}},
        {{"a", 0, 0}, {"b", 8, 8}},        {{"a", 0, 64}, {"b", 8, 8}},
        {{"a", 65, 1}, {"b", 8, 8}},       {{"a", 60, 8}, {"b", 8, 8}},
        {{"a", 8, SIZE_MAX}, {"b", 8, 8}}, {{"a", 0, 8}, {"a", 8, 8}},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        errno = 0;
        CHECK(inst_pack_extract_slices(&rom, stage, bad[i], 2, files) == -1 && errno == EINVAL);
    }
    static const InstPackSlice good[] = {{"a", 0, 16}, {"b", 16, 16}};
    CHECK(inst_pack_extract_slices(&rom, stage, good, 0, files) == -1);
    rom.size = 63; /* not the size of the dump */
    CHECK(inst_pack_extract_slices(&rom, stage, good, 2, files) == -1);
    rom.size = sizeof bytes;
    rom.kind = INST_ROM_BAD_DUMP;
    CHECK(inst_pack_extract_slices(&rom, stage, good, 2, files) == -1);
    rom.kind = INST_ROM_SUPPORTED;
    join_path(path, stage, "a");
    CHECK(!exists(path)); /* every refusal came before the first write */
    CHECK(inst_pack_extract_slices(&rom, stage, good, 2, files) == 0);
    CHECK(inst_pack_extract_slices(&rom, stage, good, 2, files) == -1); /* never over a file */

    InstPack *pack = inst_pack_open(stage, good, files, 2);
    CHECK(pack != nullptr);
    uint8_t out[32] = {0};
    size_t offset = 0, size = 0;
    CHECK(inst_pack_read(pack, 0, out, 32) == 0 && !memcmp(out, bytes, 32));
    CHECK(inst_pack_read(pack, 31, out, 2) == -1);
    CHECK(inst_pack_read(pack, SIZE_MAX, out, 2) == -1);
    CHECK(inst_pack_read(pack, 1, out, SIZE_MAX) == -1);
    CHECK(inst_pack_range(pack, 1, &offset, &size) && offset == 16 && size == 16);
    CHECK(!inst_pack_range(pack, 2, &offset, &size));
    inst_pack_close(pack);
    inst_pack_close(nullptr);

    static const InstPackSlice overlap[] = {{"a", 0, 16}, {"b", 15, 16}};
    CHECK(!inst_pack_open(stage, overlap, files, 2));
    static const InstPackSlice sized[] = {{"a", 0, 15}, {"b", 16, 16}};
    CHECK(!inst_pack_open(stage, sized, files, 2));
    static const InstPackSlice far_off[] = {{"a", SIZE_MAX, 16}, {"b", 16, 16}};
    CHECK(!inst_pack_open(stage, far_off, files, 2));
    CHECK(!inst_pack_open(stage, good, files, 0));
    CHECK(!inst_pack_open(stage, good, files, INST_MAX_FILES + 1));
    write_file(path, "0123456789abcdeX", 16); /* right size, wrong bytes */
    CHECK(!inst_pack_open(stage, good, files, 2));
    write_file(path, "", 0);
    CHECK(!inst_pack_open(stage, good, files, 2));
    CHECK(remove(path) == 0);
    CHECK(!inst_pack_open(stage, good, files, 2));
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    remove_work(argv[1]);
    CHECK(mkdir(argv[1], 0755) == 0);
    Test_Text(g_work, sizeof g_work, "%s", argv[1]);
    pack_index();
    hostile_archives();
    startup_check();
    hostile_slices();
    remove_work(g_work);
    puts("packaging edges assets: PASS");
    return 0;
}
