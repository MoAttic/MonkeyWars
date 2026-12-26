// SPDX-License-Identifier: GPL-3.0-or-later
/* The zip reader and writer and the pack.json parser against hostile names, damaged directories and
 * bad JSON. */
#include <errno.h>

#include "packaging/native/inst.h"

#include "../test_text.h"
#include "fixtures.h"

static char g_work[FIXTURE_PATH], g_zip[FIXTURE_PATH];

static InstZip *open_bytes(const void *bytes, size_t size) {
    write_file(g_zip, bytes, size);
    char why[128] = "";
    InstZip *zip = inst_zip_open(g_zip, why, sizeof why);
    CHECK(zip || why[0]);
    return zip;
}

/* Extracts entry 0 and tells whether it came out. */
static bool extracts(const Zip *z, size_t maximum) {
    InstZip *zip = open_bytes(z->bytes, z->size);
    if (!zip)
        return false;
    size_t size = 1;
    char why[128] = "";
    void *bytes = inst_zip_extract(zip, 0, maximum, &size, why, sizeof why);
    CHECK(bytes ? !why[0] : why[0] && !size);
    free(bytes);
    inst_zip_close(zip);
    return bytes != nullptr;
}

static void hostile_names_and_duplicates(void) {
    static const ZipMember members[] = {{"../../escape", "a", 1, 0, 0},
                                        {"/etc/passwd", "bb", 2, 0, 0},
                                        {"twice", "one", 3, 0, 0},
                                        {"twice", "two!", 4, 0, 0},
                                        {"empty", "", 0, 0, 0},
                                        {"folder/", "", 0, 0, 0},
                                        {"", "x", 1, 0, 0}};
    const size_t count = sizeof members / sizeof members[0];
    static Zip z;
    zip_make(&z, members, count);
    InstZip *zip = open_bytes(z.bytes, z.size);
    CHECK(zip && inst_zip_count(zip) == count);
    /* the reader hands names over as stored and writes no file: the caller decides what a name may
     * be */
    for (size_t i = 0; i < count; ++i) {
        CHECK(!strcmp(inst_zip_name(zip, i), members[i].name));
        size_t size = 0;
        char *bytes = inst_zip_extract(zip, i, 16, &size, nullptr, 0);
        CHECK(bytes && size == members[i].size && !bytes[size]);
        CHECK(!memcmp(bytes, members[i].data, size));
        free(bytes);
    }
    CHECK(inst_zip_is_directory(zip, 5) && !inst_zip_is_directory(zip, 6));
    CHECK(!inst_safe_path(inst_zip_name(zip, 0)) && !inst_safe_path(inst_zip_name(zip, 1)));
    inst_zip_close(zip);
    inst_zip_close(nullptr);
}

static void damaged_directory(void) {
    static const ZipMember member = {"rom", "payload", 7, 0, 0};
    static Zip good, z;
    zip_make(&good, &member, 1);
    CHECK(extracts(&good, 7));
    CHECK(!extracts(&good, 6)); /* larger than allowed */
    for (size_t size = 0; size < good.size; ++size)
        CHECK(open_bytes(good.bytes, size) == nullptr);
    for (size_t at = 0; at < good.size; ++at) { /* every byte damaged in turn: no crash */
        z = good;
        z.bytes[at] ^= 0xffu;
        (void)extracts(&z, 64);
    }
    const size_t end = good.end, central = good.central;
    const struct {
        size_t at;
        uint32_t value;
        int width;
    } damage[] = {
        {end + 10, 2, 2},      /* more entries than records */
        {end + 10, 0xffff, 2}, /* zip64 */
        {end + 12, UINT32_MAX, 4},
        {end + 16, UINT32_MAX, 4},
        {end + 12, 0x7fffffff, 4},
        {end + 16, (uint32_t)good.size, 4},
        {central, 0, 4},
        {central + 28, 0xffff, 2},
        {central + 30, 0xffff, 2},
        {central + 32, 0xffff, 2},
        {central + 8, 1, 2},   /* encrypted */
        {central + 10, 12, 2}, /* bzip2 */
        {central + 16, 0, 4},  /* checksum */
        {central + 20, 6, 4},  /* stored sizes differ */
        {central + 42, UINT32_MAX, 4},
        {central + 42, 1, 4},
    };
    for (size_t i = 0; i < sizeof damage / sizeof damage[0]; ++i) {
        z = good;
        if (damage[i].width == 2)
            put_le16(z.bytes + damage[i].at, damage[i].value);
        else
            put_le32(z.bytes + damage[i].at, damage[i].value);
        CHECK(!extracts(&z, 64));
    }
    z = good; /* data past the end of the file */
    put_le32(z.bytes + central + 20, 4096);
    put_le32(z.bytes + central + 24, 4096);
    CHECK(!extracts(&z, 8192));
    z = good;
    put_le16(z.bytes + 28, 0xffff); /* a local extra field that runs past the file */
    CHECK(!extracts(&z, 64));

    zip_make(&z, nullptr, 0); /* an archive with nothing in it */
    InstZip *zip = open_bytes(z.bytes, z.size);
    CHECK(zip && inst_zip_count(zip) == 0);
    inst_zip_close(zip);
    char why[64] = "";
    CHECK(!inst_zip_open(g_work, why, sizeof why) && why[0]);
}

static void hostile_deflate(void) {
    static const struct {
        const char *bytes;
        uint32_t size;
    } streams[] = {
        {"", 0},
        {"\x07", 1},                     /* reserved block type */
        {"\x01\x01\x00\x00\x00", 5},     /* stored length does not match its complement */
        {"\x01\xff\xff\x00\x00", 5},     /* stored length past the input */
        {"\x01\x00", 2},                 /* stored header cut */
        {"\x03", 1},                     /* fixed block cut */
        {"\x05", 1},                     /* dynamic block cut */
        {"\x05\xff\xff\xff\xff\xff", 6}, /* too many codes */
        {"\x03\x02\x00", 3},             /* a match before any output */
    };
    static Zip z;
    for (size_t i = 0; i < sizeof streams / sizeof streams[0]; ++i) {
        const ZipMember m = {"d", streams[i].bytes, streams[i].size, 8, 0};
        zip_make(&z, &m, 1);
        put_le32(z.bytes + z.central + 24, 16); /* unpacked size */
        CHECK(!extracts(&z, 64));
    }
    /* a valid empty stream of a zero size entry */
    const ZipMember m = {"d", "\x03\x00", 2, 8, 0};
    zip_make(&z, &m, 1);
    put_le32(z.bytes + z.central + 16, 0);
    put_le32(z.bytes + z.central + 24, 0);
    CHECK(extracts(&z, 0));
}

static void writer_refuses_hostile_names(void) {
    char why[64] = "";
    CHECK(!inst_zip_writer_create(nullptr, why, sizeof why) && errno == EINVAL);
    CHECK(!inst_zip_writer_create("", nullptr, 0));
    InstZipWriter *w = inst_zip_writer_create(g_zip, why, sizeof why);
    CHECK(w != nullptr);
    static const char *const bad[] = {"",     "/abs", "a\\b", "..",   "a/../b", "./a",
                                      "a//b", "a/",   "../a", "a/..", "a/."};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(inst_zip_writer_add(w, bad[i], "x", 1) == -1 && errno == EINVAL);
    CHECK(inst_zip_writer_add(w, nullptr, "x", 1) == -1);
    CHECK(inst_zip_writer_add(w, "null", nullptr, 1) == -1);
    static char longest[4098];
    memset(longest, 'n', sizeof longest - 1);
    CHECK(inst_zip_writer_add(w, longest, "x", 1) == -1);
    CHECK(inst_zip_writer_add(w, "same", nullptr, 0) == 0);
    CHECK(inst_zip_writer_add(w, "same", "x", 1) == -1 && errno == EEXIST);
    CHECK(inst_zip_writer_count(w) == 1); /* a refusal leaves the writer usable */
    CHECK(inst_zip_writer_finish(w, why, sizeof why) == 0);
    InstZip *zip = inst_zip_open(g_zip, why, sizeof why);
    CHECK(zip && inst_zip_count(zip) == 1);
    inst_zip_close(zip);

    w = inst_zip_writer_create(g_zip, why, sizeof why);
    CHECK(w != nullptr);
    inst_zip_writer_abort(w);
    CHECK(!exists(g_zip));
    inst_zip_writer_abort(nullptr);
    CHECK(inst_zip_writer_finish(nullptr, why, sizeof why) == -1);
    CHECK(inst_zip_writer_count(nullptr) == 0);
}

#define HEX "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define DUMP "\"dump\":{\"id\":\"d\",\"sha256\":\"" HEX "\"}"
#define HEAD "{\"format\":2,\"game\":\"g\"," DUMP
#define FILE_ROW(path) "{\"path\":\"" path "\",\"size\":0,\"sha256\":\"" HEX "\"}"
#define SPRITE(index, start, size)                                                                 \
    "{\"index\":" index ",\"start\":" start ",\"size\":" size ",\"id\":1,\"tags\":\"01\"}"
#define WORLD(body) HEAD ",\"world\":{\"overlay\":1,\"pristine\":\"" HEX "\"" body "}}"

static bool parses(const char *json) {
    InstManifest m;
    const int rc = inst_manifest_parse(json, &m);
    CHECK(rc == 0 || (rc == -1 && !m.world));
    inst_manifest_release(&m);
    return rc == 0;
}

static void manifest_hostile_files(void) {
    CHECK(parses(HEAD "}"));
    CHECK(parses(HEAD ",\"files\":[" FILE_ROW("a") "," FILE_ROW("b/c") "]}"));
    static const char *const bad[] = {
        HEAD ",\"files\":[" FILE_ROW("../a") "]}",
        HEAD ",\"files\":[" FILE_ROW("/a") "]}",
        HEAD ",\"files\":[" FILE_ROW("a/") "]}",
        HEAD ",\"files\":[" FILE_ROW("a//b") "]}",
        HEAD ",\"files\":[" FILE_ROW("a\\\\b") "]}",
        HEAD ",\"files\":[" FILE_ROW("") "]}",
        HEAD ",\"files\":[" FILE_ROW("a") "," FILE_ROW("a") "]}",
        HEAD ",\"files\":[{\"path\":\"a\",\"size\":01,\"sha256\":\"" HEX "\"}]}",
        HEAD ",\"files\":[{\"path\":\"a\",\"size\":-1,\"sha256\":\"" HEX "\"}]}",
        HEAD ",\"files\":[{\"path\":\"a\",\"size\":9999999999999999999,\"sha256\":\"" HEX "\"}]}",
        HEAD ",\"files\":[{\"path\":\"a\",\"size\":1,\"sha256\":\"ABC\"}]}",
        HEAD ",\"files\":[],\"files\":[]}",
        HEAD ",\"game\":\"g\"}",
        HEAD ",\"unknown\":1}",
        HEAD "} x",
        HEAD ",}",
        "",
        "{",
        "{}",
        "[]",
        "{\"format\":0}",
        "{\"format\":1000001}",
        "{\"game\":\"g\",\"format\":2}",
        "{\"format\":2,\"game\":\"a b\"," DUMP "}",
        "{\"format\":2,\"game\":\"g\\n\"," DUMP "}",
        "{\"format\":2,\"game\":\"g\"}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(!parses(bad[i]));
    CHECK(!parses(nullptr));
    /* another format is named and nothing more is read */
    InstManifest m;
    CHECK(inst_manifest_parse("{\"format\":3,garbage", &m) == 0 && m.format == 3 && !m.game[0]);
    static const char full[] =
        HEAD ",\"files\":[" FILE_ROW("a") "," FILE_ROW("b") "," FILE_ROW("c") "," FILE_ROW(
            "d") "," FILE_ROW("e") "," FILE_ROW("f") "," FILE_ROW("g") "," FILE_ROW("h");
    char text[2048];
    Test_Text(text, sizeof text, "%s]}", full);
    CHECK(parses(text));
    Test_Text(text, sizeof text, "%s,%s]}", full, FILE_ROW("i"));
    CHECK(!parses(text));
    for (size_t n = 0; n < strlen(full); ++n) { /* every truncation */
        memcpy(text, full, n);
        text[n] = 0;
        CHECK(!parses(text));
    }
}

static void manifest_hostile_world(void) {
    CHECK(parses(WORLD("")));
    CHECK(parses(WORLD(",\"sprites\":[],\"merges\":[],\"remaps\":[]")));
    CHECK(parses(WORLD(",\"sprites\":[" SPRITE("0", "0", "8") "," SPRITE("1", "8", "8") "]")));
    static const char *const bad[] = {
        WORLD(",\"sprites\":[" SPRITE("1", "0", "8") "," SPRITE("1", "8", "8") "]"),
        WORLD(",\"sprites\":[" SPRITE("0", "0", "8") "," SPRITE("1", "7", "8") "]"),
        WORLD(",\"sprites\":[" SPRITE("0", "0", "0") "]"),
        WORLD(",\"sprites\":[" SPRITE("4294967296", "0", "8") "]"),
        WORLD(",\"sprites\":[{\"index\":0,\"start\":0,\"size\":8,\"id\":65536,\"tags\":\"0\"}]"),
        WORLD(",\"sprites\":[{\"index\":0,\"start\":0,\"size\":8,\"id\":1,\"tags\":\"\"}]"),
        WORLD(",\"sprites\":[{\"index\":0,\"start\":0,\"size\":8,\"id\":1,\"tags\":\"2\"}]"),
        WORLD(",\"sprites\":[" SPRITE("0", "0", "8") ",{}]"),
        WORLD(",\"merges\":[{\"into\":1,\"from\":[]}]"),
        WORLD(",\"merges\":[{\"into\":1,\"from\":[1,]}]"),
        WORLD(",\"merges\":[{\"into\":1,\"from\":[1,2"),
        WORLD(",\"remaps\":[{\"texture\":1,\"into\":2,\"map\":[1,2,3]}]"),
        WORLD(",\"remaps\":[{\"texture\":1,\"into\":2,\"map\":[1,2,3,4,5]}]"),
        HEAD ",\"world\":{}}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(!parses(bad[i]));
}

static void manifest_round_trip(void) {
    InstManifest m, back;
    CHECK(inst_manifest_parse(WORLD(",\"sprites\":[" SPRITE("0", "0", "8") "]"), &m) == 0);
    Test_Text(m.extracted, sizeof m.extracted, "a \"quoted\\ line");
    size_t length = 0;
    char *text = inst_manifest_text(&m, &length);
    CHECK(text && strlen(text) == length);
    CHECK(inst_manifest_parse(text, &back) == 0 && !strcmp(back.extracted, m.extracted));
    inst_manifest_release(&back);
    char *out = malloc(length + 1);
    CHECK(out != nullptr);
    CHECK(inst_manifest_format(&m, out, length + 1) == length && !strcmp(out, text));
    for (size_t capacity = 0; capacity <= length; ++capacity) /* never a byte past capacity */
        CHECK(inst_manifest_format(&m, out + (length + 1 - capacity), capacity) == 0);
    free(out);
    free(text);
    inst_manifest_release(&m);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    remove_work(argv[1]);
    CHECK(mkdir(argv[1], 0755) == 0);
    join_path(g_work, argv[1], ".");
    join_path(g_zip, argv[1], "case.zip");
    hostile_names_and_duplicates();
    damaged_directory();
    hostile_deflate();
    writer_refuses_hostile_names();
    manifest_hostile_files();
    manifest_hostile_world();
    manifest_round_trip();
    remove_work(argv[1]);
    puts("packaging edges zip and manifest: PASS");
    return 0;
}
