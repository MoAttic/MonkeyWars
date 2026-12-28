// SPDX-License-Identifier: GPL-3.0-or-later
/* The pack checks of inst_assets.c against hostile .pk3 archives. */
#include <errno.h>

#include "packaging/native/inst.h"
#include "qcommon/com_sha256.h"

#include "../test_text.h"
#include "fixtures.h"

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
#define GOOD PACK("3", "edges", "edge", HEX)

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
    CHECK(INDEX(PACK("4", "edges", "edge", HEX)) == INST_ASSETS_NEWER);
    CHECK(INDEX(PACK("1", "edges", "edge", HEX)) == INST_ASSETS_OLDER);
    CHECK(INDEX(PACK("3", "other", "edge", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("3", "edges", "gone", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("3", "edges", "held", HEX)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("3", "edges", "edge", OTHER)) == INST_ASSETS_DAMAGED);
    CHECK(INDEX(PACK("3", "edges", "us-rev1", HEX)) == INST_ASSETS_OLDER); /* no pack version */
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
    const ZipMember newer = {INST_PACK_FILE, PACK("4", "edges", "edge", HEX),
                             sizeof PACK("4", "edges", "edge", HEX) - 1, 0, 0};
    zip_make(&z, &newer, 1);
    write_file(path, z.bytes, z.size);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_NEWER);
    const ZipMember good = {INST_PACK_FILE, GOOD, sizeof GOOD - 1, 0, 0};
    zip_make(&z, &good, 1);
    write_file(path, z.bytes, z.size);
    CHECK(inst_assets_check(&a, &g_game, user, nullptr) == INST_ASSETS_OK);
    CHECK(a.dump == &g_dumps[0] && !strcmp(a.cart, path));

    static char longest[INST_PATH];
    memset(longest, 'p', sizeof longest - 1);
    CHECK(inst_assets_check(&a, &g_game, longest, nullptr) == INST_ASSETS_IO);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    remove_work(argv[1]);
    CHECK(mkdir(argv[1], 0755) == 0);
    Test_Text(g_work, sizeof g_work, "%s", argv[1]);
    pack_index();
    hostile_archives();
    startup_check();
    remove_work(g_work);
    puts("packaging edges assets: PASS");
    return 0;
}
